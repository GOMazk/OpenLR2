#pragma once

#include "arena_lan_net.h"
#include "arena_types.h"

#include <ixwebsocket/IXWebSocket.h>

#include <atomic>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace openlr2::arena_lan {

enum class ReadyState { Waiting, Ready, Interrupted, MissingChart };

/**
 * One ArenaEx-compatible WebSocket client session.
 * Own one instance; do not use process-wide globals.
 * WS callbacks and PollInto share mu_.
 */
class LanClient {
public:
	LanClient() = default;
	LanClient(const LanClient&) = delete;
	LanClient& operator=(const LanClient&) = delete;
	~LanClient();

	/**
	 * Connect to ws://host:port/ (+ ?room=... when non-empty).
	 * Port 0 defaults to 2222. An empty roomId selects the default lobby.
	 */
	bool Connect(
		std::string_view host,
		unsigned short port,
		std::string_view username,
		std::string_view roomId = {}
	);
	void Disconnect();
	[[nodiscard]] std::vector<std::string> DrainLogs();
	[[nodiscard]] bool IsConnected();

	void Send(ClientToServer id, std::vector<char> data);
	void Send(ClientToServer id, const std::string& msg);

	/** Snapshot into OpenLR2 ArenaRoomState (thread-safe). */
	void PollInto(openlr2::ArenaRoomState& out);

	void SendSelectedChart(
		int randomSeed,
		std::string_view hash,
		std::string_view title,
		std::string_view artist,
		unsigned option,
		unsigned gauge,
		bool itemModeEnabled
	);
	void SendScore(const openlr2::ArenaPeerScore& score);
	void SendReady();
	[[nodiscard]] ReadyState CheckReady() const;
	void SendCancelled();
	void SendMissingChart();

private:
	void DestroyLocked();
	void ParsePacket(std::span<const char> data);
	void OnMessage(const ix::WebSocketMessagePtr& msg);
	static std::string UrlEncode(std::string_view s);

	ix::WebSocket ws_;
	mutable std::mutex mu_;
	std::vector<std::string> pendingLogs_;
	std::atomic<bool> connected_{false};
	bool netInited_{};

	std::string hostUrl_;
	std::string room_;
	std::string username_;

	Address remoteId_{};
	Address hostAddr_{};
	std::unordered_map<Address, Peer> peers_;
	std::string chartHash_;
	ReadyState roundState_{ReadyState::Interrupted};
	std::string chartTitle_;
	std::string chartArtist_;
	int randomSeed_{};
	bool itemMode_{};
	AddressMap addresses_;
};

} // namespace openlr2::arena_lan
