#pragma once

#include "arena_types.h"

#include <string>

struct game;

namespace openlr2::arena_backend {

struct Backend {
	virtual ~Backend() = default;

	/**
	 * Connect as msgpack Arena client over WebSocket.
	 * @param host  Bare host (ws://host:arena_port/) or a full ws:// / wss:// URL base.
	 * @param roomId optional (nullable/empty = default lobby).
	 */
	virtual bool Connect(
		game* g,
		const char* host,
		const char* username,
		const char* roomId
	) = 0;
	virtual bool StartLanServer(const char* bindHost, unsigned short port) = 0;
	virtual void StopLanServer() = 0;
	[[nodiscard]] virtual bool IsLanServerRunning() const = 0;

	virtual void Leave(game* g) = 0;
	[[nodiscard]] virtual bool IsConnected(game* g) = 0;
	virtual void PollState(game* g, openlr2::ArenaRoomState& out) = 0;

	virtual void SendSelectedChart(
		game* g,
		int randomSeed,
		const char* hash,
		const char* title,
		const char* artist,
		unsigned option,
		unsigned gauge,
		bool itemModeEnabled
	) = 0;
	virtual void SendScore(game* g, const openlr2::ArenaPeerScore& score, bool finalScore) = 0;
	virtual void SendReady(game* g) = 0;
	virtual void SendCancelled(game* g) = 0;
	virtual void SendChat(game* g, const char* message) = 0;
	virtual void SendMissingChart(game* g) = 0;
	virtual void SetHost(game* g, int playerId) = 0;
	virtual void KickUser(game* g, int playerId) = 0;
	virtual void SendItemJson(game* g, const char* jsonObject) = 0;
	virtual void SendItemSettingsJson(game* g, const char* jsonObject) = 0;
};

/** The only transport is LAN msgpack wire (local server or remote ws/wss). */
[[nodiscard]] Backend& Active();
[[nodiscard]] Backend& Lan();

} // namespace openlr2::arena_backend
