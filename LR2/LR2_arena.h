#pragma once

#include "arena_types.h"

#include <string>
#include <string_view>
#include <stop_token>

struct game;
struct sqlite3;

// OpenLR2 Arena LAN MVP: msgpack WebSocket client only (external LR2ArenaEx host).
// Overlay / skin / graph / items / room-code UI live on feat/arena_overlay.
namespace openlr2::arena {

struct Session;

void Init(game& g, sqlite3* songDb = nullptr);
void Shutdown(game& g);
void SetSongDb(Session& session, sqlite3* songDb);

/** Per-frame: Insert toggles Connect/Leave; polls session; guest chart search. */
void TickUi(game& g);

/**
 * Connect to `arena_host` (required). Username from config `arena_username`.
 * Room code is not used in MVP (always default ArenaEx lobby).
 */
bool Connect(Session& session, std::string_view host, int port);
void Leave(Session& session);

[[nodiscard]] bool IsConnected(const Session& session);

[[nodiscard]] std::string FormatChartDisplayTitle(game& g);
[[nodiscard]] std::string FormatChartDisplayArtist(game& g);

void OnChartSelected(game& g, std::string_view hash, std::string_view title, std::string_view artist, unsigned option, unsigned gauge);
[[nodiscard]] int TakeForcedRandomSeed(Session& session);
bool HasMatchAbort(const Session& session);
bool ConsumeMatchAbort(Session& session);
bool OnLoadingCompleteWaitReady(Session& session, std::stop_token stop);
void OnScoreSnapshot(game& g, bool finalScore);
void OnReturnToMenu(game& g);
void OnResult(game& g);

enum class ToastKind { Info, Success, Warning, Error };
void Toast(Session& session, ToastKind kind, std::string_view message);

[[nodiscard]] int BestOpponentEx(game& g);

} // namespace openlr2::arena
