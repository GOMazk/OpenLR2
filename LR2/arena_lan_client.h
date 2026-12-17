#pragma once

#include "arena_lan_net.h"
#include "arena_types.h"

#include <ixwebsocket/IXWebSocket.h>

#include <atomic>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace openlr2::arena_lan {

/**
 * One ArenaEx-compatible WebSocket client session.
 * Own one instance (e.g. inside LanBackend); do not use process-wide globals.
 * WS callbacks and PollInto share mu_.
 */
enum class ReadyState { Waiting, Ready, Interrupted, MissingChart };

class LanClient {
public:
	LanClient() = default;
	LanClient(const LanClient&) = delete;
	LanClient& operator=(const LanClient&) = delete;
	~LanClient();

	/**
	 * Connect to ws://host:port/ (+ ?room=... when non-empty).
	 * port 0 => 2222. roomId nullable.
	 */
	bool Connect(
		const char* host,
		unsigned short port,
		const char* username,
		const char* roomId
	);
	void Disconnect();
	[[nodiscard]] bool IsConnected();

	void Send(ClientToServer id, std::vector<char> data);
	void Send(ClientToServer id, const std::string& msg);

	/** Snapshot into OpenLR2 ArenaRoomState (thread-safe). */
	void PollInto(openlr2::ArenaRoomState& out);

	void SendSelectedChart(
		int randomSeed,
		const char* hash,
		const char* title,
		const char* artist,
		unsigned option,
		unsigned gauge,
		bool itemModeEnabled
	);
	void SendScore(const openlr2::ArenaPeerScore& score);
	void SendReady();
	[[nodiscard]] ReadyState CheckReady() const;
	void SendCancelled();
	void SendChat(const char* message);
	void SendMissingChart();
	void SetHost(int playerId);
	void KickUser(int playerId);
	void SendItemJson(const char* jsonObject);
	void SendItemSettingsJson(const char* jsonObject);

private:
	void DestroyLocked();
	void ParsePacket(std::vector<char> data);
	void OnMessage(const ix::WebSocketMessagePtr& msg);
	static std::string UrlEncode(const char* s);

	ix::WebSocket ws_;
	mutable std::mutex mu_;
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
	std::vector<std::string> chat_;
	std::vector<openlr2::ArenaPendingItem> pendingItems_;
	openlr2::ArenaItemSettings itemSettings_{};
	bool itemSettingsUpdated_{};

	AddressMap addresses_;
};

} // namespace openlr2::arena_lan
