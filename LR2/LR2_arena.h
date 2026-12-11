#pragma once

#include "arena_types.h"

#include <string>

struct game;
struct sqlite3;

// OpenLR2 Arena. LAN msgpack WebSocket only (arena_lan_*); remote via config arena_host.
namespace openlr2::arena {

void Init(game* g, sqlite3* songDb = nullptr);
void Shutdown();
/** Optional song.db handle for missing-chart lookup (same db Main opens). */
void SetSongDb(sqlite3* songDb);

// Overlay / input (Insert toggles menu). Call once per frame before ScreenFlip.
// Skinnable persistent overlay (+ built-in chrome). See arena_overlay.
void TickUi(game* g);

// True when Insert menu is open and muteGameInputs is on.
[[nodiscard]] bool IsMenuBlockingInput();
/** True while lobby and/or graph overlay is shown (OS cursor). */
[[nodiscard]] bool WantsOsCursor();
/** Zero play buttons + mouse after ReactInput when muteGameInputs is on. */
void MutePlayButtonsIfMenuOpen(game* g);

// Connect helpers (also available from overlay).
/**
 * LAN Arena client. Local Start Server running -> 127.0.0.1 (room optional).
 * Otherwise remote arena_host from config (may be ws:// or wss:// URL; empty = unset) and
 * a room code (A-Z0-9, 4-16) is required.
 */
bool Connect(game* g, const char* username, const char* roomIdOpt);
bool StartLanServer(game* g);
void StopLanServer(game* g);
[[nodiscard]] bool IsLanServerRunning();
/** Disconnect. Blocked for a few seconds after Join/Connect (see ArmLeaveGrace). */
void Leave(game* g);
/** Wall-clock ms until Leave is allowed (0 = allowed). */
[[nodiscard]] int LeaveBlockedUntilMs();
/** True if Leave would be suppressed (join grace). */
[[nodiscard]] bool IsLeaveBlocked();

char* RoomIdInputBuf();
char* LanHostInputBuf();
char* LanUserInputBuf();
size_t RoomIdInputCap();
size_t LanHostInputCap();
size_t LanUserInputCap();

[[nodiscard]] bool IsConnected(game* g);
[[nodiscard]] bool IsInMatch(game* g);
[[nodiscard]] const openlr2::ArenaRoomState& State(game* g);

/** title + subtitle (or fulltitle) for Arena chart share / overlay. */
[[nodiscard]] std::string FormatChartDisplayTitle(game* g);
/** artist + " " + subartist. */
[[nodiscard]] std::string FormatChartDisplayArtist(game* g);
/** Local relative path for room chart hash. */
[[nodiscard]] std::string LookupChartRelativePath(game* g, const std::string& hash);

// Play pipeline hooks.
void OnChartSelected(game* g, const char* hash, const char* title, const char* artist, unsigned option, unsigned gauge);
[[nodiscard]] int TakeForcedRandomSeed(game* g); // 0 = none
void OnLoadingCompleteWaitReady(game* g); // blocks until room ready or disconnect
void OnScoreSnapshot(game* g, bool finalScore);
/** Called from play judge path: comboIncrease true on hit, false on break. */
void OnJudgeCombo(game* g, bool comboIncrease);
void OnReturnToMenu(game* g);
void OnResult(game* g);

enum class ToastKind { Info, Success, Warning, Error };
void Toast(ToastKind kind, const char* message);

// Pacemaker: best opponent EX (pgreat*2+great); alone → own EX.
[[nodiscard]] int BestOpponentEx(game* g);
/** Chart max EX cached at OnChartSelected. */
[[nodiscard]] int CachedChartMaxEx();

/** random_flip — mirror RANDOM layout after shuffle. */
[[nodiscard]] bool IsRandomFlipEnabled();
void SetRandomFlipEnabled(bool on);
/** Apply mirror/swap to 7-key noteRandomTable row (indices 1..7). */
void ApplyRandomFlip7(int* noteRandomTableRow /* length >= 8 */);

} // namespace openlr2::arena
