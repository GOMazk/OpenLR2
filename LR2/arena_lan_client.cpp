#include "arena_lan_client.h"

#include <ixwebsocket/IXNetSystem.h>

#include <chrono>
#include <cstring>
#include <format>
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
	addresses_.Clear();
}

void LanClient::ParsePacket(std::span<const char> data) {
	if (data.empty()) return;
	const auto id = static_cast<unsigned char>(data.front());
	data = data.subspan(1);

	std::lock_guard lock(mu_);
	switch (id) {
	case static_cast<unsigned char>(ServerToClient::STC_PLAYERS_SCORE): {
		auto msg = Unpack<ScoreMessage>(data);
		auto it = peers_.find(msg.player);
		if (it != peers_.end()) {
			it->second.score = msg.score;
		} else {
			pendingLogs_.emplace_back("Arena WS ignored score update for unknown player");
		}
		break;
	}
	case static_cast<unsigned char>(ServerToClient::STC_PLAYERS_READY_UPDATE):
	case static_cast<unsigned char>(ServerToClient::STC_USERLIST): {
		auto pl = Unpack<PeerList>(data);
		for (const auto& [addr, previous] : peers_) {
			const auto it = pl.list.find(addr);
			if (it == pl.list.end() || (previous.ready && !it->second.ready &&
				previous.selectedHash == chartHash_ && it->second.selectedHash.empty())) {
				roundState_ = ReadyState::Interrupted;
			}
		}
		peers_ = std::move(pl.list);
		hostAddr_ = pl.host;
		for (const auto& [addr, _] : peers_) addresses_.Remember(addr);
		addresses_.Remember(hostAddr_);
		break;
	}
	case static_cast<unsigned char>(ServerToClient::STC_SELECTED_CHART_RANDOM): {
		auto sel = Unpack<SelectedBmsMessage>(data);
		if (sel.hash != chartHash_ || sel.randomSeed != randomSeed_) {
			roundState_ = ReadyState::Interrupted;
			// The host reset all players, including guests replaying the same chart.
			for (auto& [addr, peer] : peers_) {
				peer.ready = false;
				peer.selectedHash.clear();
			}
		}
		chartHash_ = sel.hash;
		chartTitle_ = sel.title;
		chartArtist_ = sel.artist;
		randomSeed_ = sel.randomSeed;
		itemMode_ = sel.itemModeEnabled;
		break;
	}
	case static_cast<unsigned char>(ServerToClient::STC_CLIENT_REMOTE_ID): {
		remoteId_ = Unpack<Address>(data);
		addresses_.Remember(remoteId_);
		break;
	}
	case static_cast<unsigned char>(ServerToClient::STC_MISSING_CHART):
		roundState_ = ReadyState::MissingChart;
		break;
	case static_cast<unsigned char>(ServerToClient::STC_MESSAGE): {
		auto msg = Unpack<Message>(data);
		if (msg.systemMessage) {
			// Some ArenaEx hosts report this only as a system message.
			if (msg.message.ends_with(" is missing the selected chart!")) {
				roundState_ = ReadyState::MissingChart;
			}
		}
		break;
	}
	default:
		pendingLogs_.push_back(std::format("Arena WS ignored unsupported packet id={}", id));
		break;
	}
}

void LanClient::OnMessage(const ix::WebSocketMessagePtr& msg) {
	if (msg->type == ix::WebSocketMessageType::Message) {
		ParsePacket(msg->str);
	} else if (msg->type == ix::WebSocketMessageType::Open) {
		connected_.store(true);
		Send(ClientToServer::CTS_USERNAME, username_);
	} else if (msg->type == ix::WebSocketMessageType::Close || msg->type == ix::WebSocketMessageType::Error) {
		auto log = msg->type == ix::WebSocketMessageType::Close
			? std::format("Arena WS Close code={} reason={} remote={}",
				msg->closeInfo.code, msg->closeInfo.reason, static_cast<int>(msg->closeInfo.remote))
			: std::format("Arena WS Error http={} retries={} reason={}",
				msg->errorInfo.http_status, msg->errorInfo.retries, msg->errorInfo.reason);
		std::lock_guard lock(mu_);
		pendingLogs_.push_back(std::move(log));
		DestroyLocked();
	}
}

std::vector<std::string> LanClient::DrainLogs() {
	std::vector<std::string> logs;
	std::lock_guard lock(mu_);
	logs.swap(pendingLogs_);
	return logs;
}

std::string LanClient::UrlEncode(std::string_view s) {
	static const char* kHex = "0123456789ABCDEF";
	std::string out;
	for (const char byte : s) {
		const unsigned char c = static_cast<unsigned char>(byte);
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
	std::string_view host,
	std::string_view username,
	std::string_view roomId
) {
	Disconnect();
	if (host.empty() || username.empty()) {
		return false;
	}
	if (!netInited_) {
		ix::initNetSystem();
		netInited_ = true;
	}
	std::string url;
	if (host.starts_with("ws://") || host.starts_with("wss://")) {
		url = host.substr(0, host.find('?'));
		if (url.back() != '/') url.push_back('/');
	} else {
		url = "ws://";
		url += host;
		if (host.find(':') == std::string_view::npos || host.ends_with(']')) url += ":2222";
		url.push_back('/');
	}
	{
		std::lock_guard lock(mu_);
		hostUrl_ = url;
		room_ = roomId;
		username_ = username;
		DestroyLocked();
	}
	if (!roomId.empty()) {
		url += "?room=" + UrlEncode(roomId);
	}
	if (url.starts_with("wss://")) {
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
	std::string_view hash,
	std::string_view title,
	std::string_view artist,
	unsigned option,
	unsigned gauge,
	bool itemModeEnabled
) {
	SelectedBmsMessage msg{};
	msg.randomSeed = randomSeed;
	msg.hash = hash;
	msg.title = title;
	msg.artist = artist;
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
	std::lock_guard lock(mu_);
	if (roundState_ != ReadyState::Waiting) return roundState_;
	if (!peers_.contains(remoteId_) || chartHash_.empty()) return ReadyState::Waiting;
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

void LanClient::SendMissingChart() {
	Send(ClientToServer::CTS_MISSING_CHART, std::string{});
}

} // namespace openlr2::arena_lan
