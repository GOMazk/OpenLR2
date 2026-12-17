#include "arena_lan_client.h"

#include <DxLib.h>

#include <ixwebsocket/IXNetSystem.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

namespace openlr2::arena_lan {

LanClient::~LanClient() {
	Disconnect();
}

void LanClient::DestroyLocked() {
	connected_.store(false);
	remoteId_ = {};
	hostAddr_ = {};
	peers_.clear();
	roundState_ = ReadyState::Interrupted;
	chartHash_.clear();
	chartTitle_.clear();
	chartArtist_.clear();
	randomSeed_ = 0;
	itemMode_ = false;
	chat_.clear();
	pendingItems_.clear();
	itemSettings_ = {};
	itemSettingsUpdated_ = false;
	addresses_.Clear();
}

void LanClient::ParsePacket(std::vector<char> data) {
	if (data.empty()) return;
	const auto id = static_cast<ServerToClient>(static_cast<unsigned char>(data.front()));
	data.erase(data.begin());

	std::lock_guard lock(mu_);
	switch (id) {
	case ServerToClient::STC_PLAYERS_SCORE: {
		auto msg = Unpack<ScoreMessage>(data);
		auto it = peers_.find(msg.player);
		if (it != peers_.end()) it->second.score = msg.score;
		break;
	}
	case ServerToClient::STC_PLAYERS_READY_UPDATE:
	case ServerToClient::STC_USERLIST: {
		auto pl = Unpack<PeerList>(data);
		for (const auto& [addr, previous] : peers_) {
			const auto it = pl.list.find(addr);
			if (it == pl.list.end() || (previous.ready && !it->second.ready && previous.selectedHash == chartHash_ && it->second.selectedHash.empty())) {
				roundState_ = ReadyState::Interrupted;
			}
		}
		peers_ = std::move(pl.list);
		hostAddr_ = pl.host;
		for (const auto& [addr, _] : peers_) addresses_.Remember(addr);
		addresses_.Remember(hostAddr_);
		break;
	}
	case ServerToClient::STC_SELECTED_CHART_RANDOM: {
		auto sel = Unpack<SelectedBmsMessage>(data);
		if (sel.hash != chartHash_) roundState_ = ReadyState::Interrupted;
		chartHash_ = sel.hash;
		chartTitle_ = sel.title;
		chartArtist_ = sel.artist;
		randomSeed_ = sel.randomSeed;
		itemMode_ = sel.itemModeEnabled;
		break;
	}
	case ServerToClient::STC_CLIENT_REMOTE_ID: {
		remoteId_ = Unpack<Address>(data);
		addresses_.Remember(remoteId_);
		break;
	}
	case ServerToClient::STC_MISSING_CHART:
		roundState_ = ReadyState::MissingChart;
		break;
	case ServerToClient::STC_MESSAGE: {
		auto msg = Unpack<Message>(data);
		if (msg.systemMessage) {
			// Some ArenaEx hosts report this only as a system message.
			if (msg.message.ends_with(" is missing the selected chart!")) {
				roundState_ = ReadyState::MissingChart;
			}
			chat_.push_back(msg.message);
		} else {
			std::string name = "?";
			auto it = peers_.find(msg.player);
			if (it != peers_.end()) name = it->second.username;
			chat_.push_back(name + ": " + msg.message);
		}
		break;
	}
	case ServerToClient::STC_ITEM: {
		auto item = Unpack<CurrentItem>(data);
		openlr2::ArenaPendingItem p{};
		p.rolledItemId = item.rolledItemId;
		p.level = item.level;
		pendingItems_.push_back(p);
		break;
	}
	case ServerToClient::STC_ITEM_SETTINGS: {
		auto settings = Unpack<ItemSettings>(data);
		itemSettings_.threshold = settings.threshold;
		itemSettings_.settings.clear();
		for (const auto& row : settings.settings) {
			openlr2::ArenaItemSettingRow r{};
			r.lv1 = row.lv1;
			r.lv2 = row.lv2;
			r.lv3 = row.lv3;
			r.weight = row.weight;
			itemSettings_.settings.push_back(r);
		}
		itemSettings_.updated = true;
		itemSettingsUpdated_ = true;
		break;
	}
	default:
		break;
	}
}

void LanClient::OnMessage(const ix::WebSocketMessagePtr& msg) {
	if (msg->type == ix::WebSocketMessageType::Message) {
		ParsePacket(std::vector<char>(msg->str.begin(), msg->str.end()));
	} else if (msg->type == ix::WebSocketMessageType::Open) {
		connected_.store(true);
		Send(ClientToServer::CTS_USERNAME, username_);
	} else if (msg->type == ix::WebSocketMessageType::Close) {
		ErrorLogFmtAdd(
			"Arena WS Close code=%d reason=%s remote=%d\n",
			static_cast<int>(msg->closeInfo.code),
			msg->closeInfo.reason.c_str(),
			msg->closeInfo.remote ? 1 : 0
		);
		std::lock_guard lock(mu_);
		DestroyLocked();
		connected_.store(false);
	} else if (msg->type == ix::WebSocketMessageType::Error) {
		ErrorLogFmtAdd(
			"Arena WS Error http=%d retries=%d reason=%s\n",
			msg->errorInfo.http_status,
			msg->errorInfo.retries,
			msg->errorInfo.reason.c_str()
		);
		std::lock_guard lock(mu_);
		DestroyLocked();
		connected_.store(false);
	}
}

std::string LanClient::UrlEncode(const char* s) {
	static const char* kHex = "0123456789ABCDEF";
	std::string out;
	if (s == nullptr) return out;
	for (const char* p = s; *p != '\0'; ++p) {
		const unsigned char c = static_cast<unsigned char>(*p);
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
			|| c == '-' || c == '_' || c == '.' || c == '~') {
			out.push_back(static_cast<char>(c));
		} else {
			out.push_back('%');
			out.push_back(kHex[c >> 4]);
			out.push_back(kHex[c & 0x0F]);
		}
	}
	return out;
}

bool LanClient::Connect(
	const char* host,
	unsigned short port,
	const char* username,
	const char* roomId
) {
	Disconnect();
	if (host == nullptr || host[0] == '\0' || username == nullptr || username[0] == '\0') {
		return false;
	}
	if (port == 0) port = 2222;
	if (!netInited_) {
		ix::initNetSystem();
		netInited_ = true;
	}
	const bool hasRoom = roomId != nullptr && roomId[0] != '\0';
	std::string url;
	{
		const std::string h(host);
		const bool isUrl = h.rfind("ws://", 0) == 0 || h.rfind("wss://", 0) == 0;
		if (isUrl) {
			url = h;
			if (url.find('?') != std::string::npos) url.erase(url.find('?'));
			if (url.back() != '/') url.push_back('/');
		} else {
			url = "ws://" + h + ":" + std::to_string(port) + "/";
		}
	}
	{
		std::lock_guard lock(mu_);
		hostUrl_ = url;
		room_ = hasRoom ? roomId : "";
		username_ = username;
		DestroyLocked();
	}
	if (hasRoom) {
		url += "?room=" + UrlEncode(roomId);
	}
	if (url.rfind("wss://", 0) == 0) {
		ix::SocketTLSOptions tls;
		tls.caFile = "SYSTEM";
		ws_.setTLSOptions(tls);
	}
	ws_.setUrl(url);
	ws_.setOnMessageCallback([this](const ix::WebSocketMessagePtr& msg) { OnMessage(msg); });
	ws_.disableAutomaticReconnection();
	ws_.enablePong();
	ws_.setPingInterval(20);
	ws_.start();
	for (int i = 0; i < 50; ++i) {
		if (IsConnected()) return true;
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
	Disconnect();
	return false;
}

void LanClient::Disconnect() {
	ws_.stop();
	std::lock_guard lock(mu_);
	DestroyLocked();
}

bool LanClient::IsConnected() {
	return connected_.load() && ws_.getReadyState() == ix::ReadyState::Open;
}

void LanClient::Send(ClientToServer id, std::vector<char> data) {
	data.insert(data.begin(), static_cast<char>(id));
	if (ws_.getReadyState() == ix::ReadyState::Open && connected_.load()) {
		ws_.sendBinary(data);
	}
}

void LanClient::Send(ClientToServer id, const std::string& msg) {
	Send(id, std::vector<char>(msg.begin(), msg.end()));
}

void LanClient::PollInto(openlr2::ArenaRoomState& out) {
	std::lock_guard lock(mu_);
	out = {};
	out.connected = connected_;
	out.roomId = room_;
	out.selfPlayerId = addresses_.ToPlayerId(remoteId_);
	out.hostId = addresses_.ToPlayerId(hostAddr_);
	out.itemModeEnabled = itemMode_;
	out.randomSeed = randomSeed_;
	out.chartHash = chartHash_;
	out.chartTitle = chartTitle_;
	out.chartArtist = chartArtist_;
	out.chatLog = chat_;
	out.pendingItems = std::move(pendingItems_);
	pendingItems_.clear();
	out.itemSettings = itemSettings_;
	if (itemSettingsUpdated_) {
		out.itemSettings.updated = true;
		itemSettingsUpdated_ = false;
		itemSettings_.updated = false;
	}
	for (const auto& [addr, peer] : peers_) {
		openlr2::ArenaPeer p{};
		p.playerId = addresses_.ToPlayerId(addr);
		p.username = peer.username;
		p.isHost = (addr == hostAddr_);
		p.ready = peer.ready;
		p.selectedHash = peer.selectedHash;
		p.option = peer.option;
		p.gauge = peer.gauge;
		openlr2::ArenaPeerScore sc{};
		sc.poor = peer.score.poor;
		sc.bad = peer.score.bad;
		sc.good = peer.score.good;
		sc.great = peer.score.great;
		sc.pgreat = peer.score.p_great;
		sc.maxCombo = peer.score.max_combo;
		sc.score = peer.score.score;
		sc.currentNotes = peer.score.current_notes;
		p.score = sc;
		out.players.push_back(std::move(p));
	}
}

void LanClient::SendSelectedChart(
	int randomSeed,
	const char* hash,
	const char* title,
	const char* artist,
	unsigned option,
	unsigned gauge,
	bool itemModeEnabled
) {
	SelectedBmsMessage msg{};
	msg.randomSeed = randomSeed;
	msg.hash = hash ? hash : "";
	msg.title = title ? title : "";
	msg.artist = artist ? artist : "";
	msg.option = option;
	msg.gauge = gauge;
	msg.itemModeEnabled = itemModeEnabled;
	{
		std::lock_guard lock(mu_);
		// A new host selection clears every ready flag on the server.
		// Never accept the previous round's snapshot, even for the same hash.
		for (auto& [addr, peer] : peers_) {
			if (remoteId_ == hostAddr_ || addr == remoteId_) {
				peer.ready = false;
				peer.selectedHash.clear();
			}
		}
		roundState_ = ReadyState::Waiting;
		chartHash_ = msg.hash;
		chartTitle_ = msg.title;
		chartArtist_ = msg.artist;
		randomSeed_ = randomSeed;
		itemMode_ = itemModeEnabled;
	}
	Send(ClientToServer::CTS_SELECTED_BMS, Pack(msg));
}

void LanClient::SendScore(const openlr2::ArenaPeerScore& score) {
	Score lan{};
	lan.poor = score.poor;
	lan.bad = score.bad;
	lan.good = score.good;
	lan.great = score.great;
	lan.p_great = score.pgreat;
	lan.max_combo = score.maxCombo;
	lan.score = score.score;
	lan.current_notes = score.currentNotes;
	Send(ClientToServer::CTS_PLAYER_SCORE, Pack(lan));
}

ReadyState LanClient::CheckReady() const {
	// Read only readiness. PollInto also consumes one-shot item events.
	std::lock_guard lock(mu_);
	if (roundState_ != ReadyState::Waiting) return roundState_;
	if (peers_.empty() || chartHash_.empty()) return ReadyState::Waiting;
	for (const auto& [addr, peer] : peers_) {
		if (!peer.ready || peer.selectedHash != chartHash_) return ReadyState::Waiting;
	}
	return ReadyState::Ready;
}

void LanClient::SendReady() {
	Send(ClientToServer::CTS_LOADING_COMPLETE, std::string{});
}

void LanClient::SendCancelled() {
	Send(ClientToServer::CTS_CHART_CANCELLED, std::string{});
}

void LanClient::SendChat(const char* message) {
	if (message == nullptr) return;
	Send(ClientToServer::CTS_MESSAGE, std::string(message));
}

void LanClient::SendMissingChart() {
	Send(ClientToServer::CTS_MISSING_CHART, std::string{});
}

void LanClient::SetHost(int playerId) {
	Address a = addresses_.ToAddress(playerId);
	if (a.host.empty()) return;
	Send(ClientToServer::CTS_SET_HOST, Pack(a));
}

void LanClient::KickUser(int playerId) {
	Address a = addresses_.ToAddress(playerId);
	if (a.host.empty()) return;
	Send(ClientToServer::CTS_KICK_USER, Pack(a));
}

void LanClient::SendItemJson(const char* jsonObject) {
	if (jsonObject == nullptr) return;
	int id = -1;
	unsigned level = 0;
	if (std::sscanf(jsonObject, "{\"rolledItemId\":%d,\"level\":%u}", &id, &level) != 2) return;
	CurrentItem item{};
	item.rolledItemId = id;
	item.level = static_cast<unsigned short>(level);
	Send(ClientToServer::CTS_ITEM, Pack(item));
}

void LanClient::SendItemSettingsJson(const char* jsonObject) {
	if (jsonObject == nullptr) return;
	ItemSettings settings{};
	unsigned thr = 0;
	if (std::sscanf(jsonObject, "{\"threshold\":%u", &thr) != 1) return;
	settings.threshold = thr;
	const char* p = std::strstr(jsonObject, "\"settings\":[");
	if (p == nullptr) return;
	p += 12;
	while (*p && *p != ']') {
		while (*p && (*p == ',' || *p == ' ' || *p == '\n' || *p == '\t')) ++p;
		if (*p == ']') break;
		if (*p != '{') break;
		ItemSetting row{};
		if (std::sscanf(
				p,
				"{\"lv1\":%u,\"lv2\":%u,\"lv3\":%u,\"weight\":%u}",
				&row.lv1,
				&row.lv2,
				&row.lv3,
				&row.weight
			)
			!= 4) {
			break;
		}
		settings.settings.push_back(row);
		const char* next = std::strchr(p, '}');
		if (next == nullptr) break;
		p = next + 1;
	}
	if (settings.settings.empty()) return;
	Send(ClientToServer::CTS_ITEM_SETTINGS, Pack(settings));
}

} // namespace openlr2::arena_lan
