#pragma once

#include "arena_types.h"

#include <string>
#include <stop_token>

struct game;
struct sqlite3;

// OpenLR2 Arena LAN MVP: msgpack WebSocket client only (external LR2ArenaEx host).
// Overlay / skin / graph / items / room-code UI live on feat/arena_overlay.
namespace openlr2::arena {

void Init(game* g, sqlite3* songDb = nullptr);
void Shutdown(game* g);
void SetSongDb(game* g, sqlite3* songDb);

/** Per-frame: Insert toggles Connect/Leave; polls session; guest chart search. */
void TickUi(game* g);

[[nodiscard]] bool IsMenuBlockingInput();
[[nodiscard]] bool WantsOsCursor();
void MutePlayButtonsIfMenuOpen(game* g);

/**
 * Connect to `arena_host` (required). Username from config `arena_username` or argument.
 * Room code is not used in MVP (always default ArenaEx lobby).
 */
bool Connect(game* g, const char* username);
void Leave(game* g);
[[nodiscard]] int LeaveBlockedUntilMs(game* g);
[[nodiscard]] bool IsLeaveBlocked(game* g);

char* LanUserInputBuf(game* g);
size_t LanUserInputCap(game* g);

[[nodiscard]] bool IsConnected(game* g);
[[nodiscard]] bool IsInMatch(game* g);
[[nodiscard]] const openlr2::ArenaRoomState& State(game* g);

[[nodiscard]] std::string FormatChartDisplayTitle(game* g);
[[nodiscard]] std::string FormatChartDisplayArtist(game* g);
[[nodiscard]] std::string LookupChartRelativePath(game* g, const std::string& hash);

void OnChartSelected(game* g, const char* hash, const char* title, const char* artist, unsigned option, unsigned gauge);
[[nodiscard]] int TakeForcedRandomSeed(game* g);
bool HasMatchAbort(game* g);
bool ConsumeMatchAbort(game* g);
bool OnLoadingCompleteWaitReady(game* g, std::stop_token stop);
void OnScoreSnapshot(game* g, bool finalScore);
void OnJudgeCombo(game* g, bool comboIncrease);
void OnReturnToMenu(game* g);
void OnResult(game* g);

enum class ToastKind { Info, Success, Warning, Error };
void Toast(game* g, ToastKind kind, const char* message);

[[nodiscard]] int BestOpponentEx(game* g);
[[nodiscard]] int CachedChartMaxEx(game* g);

[[nodiscard]] bool IsRandomFlipEnabled();
void SetRandomFlipEnabled(bool on);
void ApplyRandomFlip7(int* noteRandomTableRow);

} // namespace openlr2::arena
