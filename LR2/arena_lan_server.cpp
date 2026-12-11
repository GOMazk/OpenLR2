#include "arena_lan_server.h"

#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocketServer.h>

#include <atomic>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace openlr2::arena_lan::server {
namespace {

/**
 * Multi-room LAN / hosted Arena WS (msgpack wire).
 *
 * URL: ws://host:port/?room=ABCD
 * - room: A-Z0-9, max 16 (same as stellaverse-ir normalizeArenaRoomId). Empty = default
 *   lobby. Room codes map 1:1 to this key when OpenLR2 Connects (local server or remote arena_host).
 * Nick is CTS_USERNAME from the client (free text chosen by the client).
 */
struct RoomState {
	std::unordered_map<Address, Peer> peers;
	Address host{};
	ItemSettings itemSettings{};
	bool itemMode{};
};

std::shared_ptr<ix::WebSocketServer> gServer;
std::map<std::string, RoomState> gRooms;
/** Address -> room key (set on WebSocket Open from the URI query). */
std::unordered_map<Address, std::string> gPeerRoom;
std::atomic<bool> gStarted{false};
bool gNetInited{};
std::mutex gMu;

std::string UrlOf(const Address& a) {
	return a.host + ":" + std::to_string(a.port);
}

int HexVal(char c) {
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

std::string UrlDecode(const std::string& s) {
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i) {
		const char c = s[i];
		if (c == '+') {
			out.push_back(' ');
		} else if (c == '%' && i + 2 < s.size() && HexVal(s[i + 1]) >= 0 && HexVal(s[i + 2]) >= 0) {
			out.push_back(static_cast<char>((HexVal(s[i + 1]) << 4) | HexVal(s[i + 2])));
			i += 2;
		} else {
			out.push_back(c);
		}
	}
	return out;
}

/** Extract a query param from a request URI like "/?room=ABCD". */
std::string QueryParam(const std::string& uri, const char* key) {
	const auto q = uri.find('?');
	if (q == std::string::npos) return {};
	const std::string query = uri.substr(q + 1);
	const std::string prefix = std::string(key) + "=";
	size_t pos = 0;
	while (pos <= query.size()) {
		size_t amp = query.find('&', pos);
		if (amp == std::string::npos) amp = query.size();
		const std::string part = query.substr(pos, amp - pos);
		if (part.rfind(prefix, 0) == 0) return UrlDecode(part.substr(prefix.size()));
		pos = amp + 1;
	}
	return {};
}

/** A-Z0-9 uppercase, max 16 chars. Empty = default lobby. */
std::string NormalizeRoom(const std::string& raw) {
	std::string out;
	for (const char ch : raw) {
		unsigned char c = static_cast<unsigned char>(ch);
		if (c >= 'a' && c <= 'z') c = static_cast<unsigned char>(c - 'a' + 'A');
		if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
			out.push_back(static_cast<char>(c));
			if (out.size() >= 16) break;
		}
	}
	return out;
}

/** Caller holds gMu. */
std::string RoomOf(const Address& a) {
	const auto it = gPeerRoom.find(a);
	return it != gPeerRoom.end() ? it->second : std::string{};
}

/** Send to every joined peer of `room` (never outside it). Caller holds gMu. */
void SendToRoom(
	const RoomState& room,
	ServerToClient id,
	std::vector<char> data,
	const Address& origSender,
	bool includeOrigSender
) {
	if (!gServer) return;
	data.insert(data.begin(), static_cast<char>(id));
	const std::string origUrl = UrlOf(origSender);
	for (const auto& c : gServer->getClients()) {
		const std::string url = c->getUrl();
		if (url == origUrl && !includeOrigSender) continue;
		bool inRoom = false;
		for (const auto& [addr, _] : room.peers) {
			if (UrlOf(addr) == url) {
				inRoom = true;
				break;
			}
		}
		if (!inRoom) continue;
		c->sendBinary(data);
	}
}

void SendTo(ServerToClient id, std::vector<char> data, const Address& addr) {
	if (!gServer) return;
	data.insert(data.begin(), static_cast<char>(id));
	const std::string url = UrlOf(addr);
	for (const auto& c : gServer->getClients()) {
		if (c->getUrl() == url) {
			c->sendBinary(data);
			return;
		}
	}
}

void ParsePacket(std::vector<char> data, Address clientAddr) {
	if (data.empty()) return;
	const auto id = static_cast<ClientToServer>(static_cast<unsigned char>(data.front()));
	data.erase(data.begin());

	std::lock_guard lock(gMu);
	const std::string roomKey = RoomOf(clientAddr);

	if (id == ClientToServer::CTS_USERNAME) {
		const std::string username(data.begin(), data.end());
		RoomState& rs = gRooms[roomKey];
		if (rs.peers.empty()) rs.host = clientAddr;
		rs.peers[clientAddr] = Peer{};
		rs.peers[clientAddr].username = username;
		RememberAddress(clientAddr);
		RememberAddress(rs.host);
		SendTo(ServerToClient::STC_CLIENT_REMOTE_ID, Pack(clientAddr), clientAddr);
		if (!rs.itemSettings.settings.empty()) {
			SendTo(ServerToClient::STC_ITEM_SETTINGS, Pack(rs.itemSettings), clientAddr);
		}
		SendToRoom(rs, ServerToClient::STC_USERLIST, Pack(PeerList(rs.peers, rs.host)), clientAddr, true);
		return;
	}

	// Everything else requires an already-joined peer in its own room.
	const auto roomIt = gRooms.find(roomKey);
	if (roomIt == gRooms.end()) return;
	RoomState& rs = roomIt->second;
	if (rs.peers.find(clientAddr) == rs.peers.end()) return;

	switch (id) {
	case ClientToServer::CTS_SELECTED_BMS: {
		auto sel = Unpack<SelectedBmsMessage>(data);
		if (clientAddr == rs.host) {
			rs.itemMode = sel.itemModeEnabled;
			for (auto& [k, p] : rs.peers) {
				p.ready = false;
				p.selectedHash.clear();
				p.score = {};
			}
		}
		rs.peers[clientAddr].selectedHash = sel.hash;
		rs.peers[clientAddr].option = sel.option;
		rs.peers[clientAddr].gauge = sel.gauge;
		if (clientAddr == rs.host) {
			SendToRoom(rs, ServerToClient::STC_SELECTED_CHART_RANDOM, data, clientAddr, true);
		}
		break;
	}
	case ClientToServer::CTS_PLAYER_SCORE: {
		auto score = Unpack<Score>(data);
		rs.peers[clientAddr].score = score;
		SendToRoom(
			rs,
			ServerToClient::STC_PLAYERS_SCORE,
			Pack(ScoreMessage(score, clientAddr)),
			clientAddr,
			true
		);
		break;
	}
	case ClientToServer::CTS_CHART_CANCELLED: {
		rs.peers[clientAddr].ready = false;
		rs.peers[clientAddr].selectedHash.clear();
		SendToRoom(
			rs,
			ServerToClient::STC_PLAYERS_READY_UPDATE,
			Pack(PeerList(rs.peers, rs.host)),
			clientAddr,
			true
		);
		break;
	}
	case ClientToServer::CTS_LOADING_COMPLETE: {
		rs.peers[clientAddr].ready = true;
		SendToRoom(
			rs,
			ServerToClient::STC_PLAYERS_READY_UPDATE,
			Pack(PeerList(rs.peers, rs.host)),
			clientAddr,
			true
		);
		break;
	}
	case ClientToServer::CTS_MESSAGE: {
		SendToRoom(
			rs,
			ServerToClient::STC_MESSAGE,
			Pack(Message(std::string(data.begin(), data.end()), clientAddr, false)),
			clientAddr,
			false
		);
		break;
	}
	case ClientToServer::CTS_MISSING_CHART: {
		const std::string text =
			"[!] " + rs.peers[clientAddr].username + " is missing the selected chart!";
		SendToRoom(rs, ServerToClient::STC_MESSAGE, Pack(Message(text, clientAddr, true)), clientAddr, false);
		break;
	}
	case ClientToServer::CTS_SET_HOST: {
		if (!(clientAddr == rs.host)) break;
		auto newHost = Unpack<Address>(data);
		if (rs.peers.find(newHost) == rs.peers.end()) break;
		rs.host = newHost;
		SendToRoom(
			rs,
			ServerToClient::STC_USERLIST,
			Pack(PeerList(rs.peers, rs.host)),
			clientAddr,
			true
		);
		break;
	}
	case ClientToServer::CTS_KICK_USER: {
		if (!(clientAddr == rs.host) || !gServer) break;
		auto kick = Unpack<Address>(data);
		// Host may only kick peers in its own room.
		if (rs.peers.find(kick) == rs.peers.end()) break;
		const std::string url = UrlOf(kick);
		for (const auto& c : gServer->getClients()) {
			if (c->getUrl() == url) c->close();
		}
		break;
	}
	case ClientToServer::CTS_ITEM:
		SendToRoom(rs, ServerToClient::STC_ITEM, data, clientAddr, false);
		break;
	case ClientToServer::CTS_ITEM_SETTINGS: {
		if (!(clientAddr == rs.host)) break;
		rs.itemSettings = Unpack<ItemSettings>(data);
		SendToRoom(rs, ServerToClient::STC_ITEM_SETTINGS, data, clientAddr, false);
		break;
	}
	default:
		break;
	}
}

void OnClientMessage(
	std::shared_ptr<ix::ConnectionState> connectionState,
	ix::WebSocket& webSocket,
	const ix::WebSocketMessagePtr& msg
) {
	Address clientAddr{};
	clientAddr.host = connectionState->getRemoteIp();
	clientAddr.port = static_cast<unsigned short>(connectionState->getRemotePort());

	if (msg->type == ix::WebSocketMessageType::Open) {
		webSocket.setUrl(UrlOf(clientAddr));
		const std::string room = NormalizeRoom(QueryParam(msg->openInfo.uri, "room"));
		std::lock_guard lock(gMu);
		if (!gStarted.load()) return;
		gPeerRoom[clientAddr] = room;
	} else if (msg->type == ix::WebSocketMessageType::Message) {
		ParsePacket(std::vector<char>(msg->str.begin(), msg->str.end()), clientAddr);
	} else if (msg->type == ix::WebSocketMessageType::Close
		|| msg->type == ix::WebSocketMessageType::Error) {
		std::lock_guard lock(gMu);
		if (!gStarted.load()) return;
		const std::string roomKey = RoomOf(clientAddr);
		gPeerRoom.erase(clientAddr);
		const auto roomIt = gRooms.find(roomKey);
		if (roomIt == gRooms.end()) return;
		RoomState& rs = roomIt->second;
		rs.peers.erase(clientAddr);
		if (rs.peers.empty()) {
			gRooms.erase(roomIt);
			return;
		}
		if (clientAddr == rs.host) {
			rs.host = rs.peers.begin()->first;
		}
		// USERLIST only to the remaining members of this room.
		SendToRoom(rs, ServerToClient::STC_USERLIST, Pack(PeerList(rs.peers, rs.host)), clientAddr, false);
	}
}

void ClearRoomsLocked() {
	gRooms.clear();
	gPeerRoom.clear();
}

} // namespace

bool Start(const char* host, unsigned short port) {
	if (!gNetInited) {
		ix::initNetSystem();
		gNetInited = true;
	}
	Stop();
	const char* bind = (host != nullptr && host[0] != '\0') ? host : "0.0.0.0";
	gServer = std::make_shared<ix::WebSocketServer>(
		port,
		bind,
		ix::SocketServer::kDefaultTcpBacklog,
		ix::SocketServer::kDefaultMaxConnections,
		ix::WebSocketServer::kDefaultHandShakeTimeoutSecs,
		ix::SocketServer::kDefaultAddressFamily,
		15
	);
	gServer->setOnClientMessageCallback(OnClientMessage);
	auto success = gServer->listen();
	if (!success.first) {
		gServer.reset();
		return false;
	}
	{
		std::lock_guard lock(gMu);
		ClearRoomsLocked();
	}
	gStarted.store(true);
	gServer->disablePerMessageDeflate();
	gServer->start();
	return true;
}

bool Stop() {
	// Flip first so in-flight Close handlers do not touch cleared state.
	gStarted.store(false);
	if (gServer) {
		gServer->stop();
		gServer.reset();
	}
	std::lock_guard lock(gMu);
	ClearRoomsLocked();
	return true;
}

bool IsRunning() {
	return gStarted.load();
}

} // namespace openlr2::arena_lan::server
