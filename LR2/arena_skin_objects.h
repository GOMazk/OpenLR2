#pragma once

#include "arena_types.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

struct game;
struct skstruct;
struct Timer;
struct CSVbuf;
struct DSTstruct;

/**
 * Arena-only skin objects (`#SRC_ARENA_*` / `#DST_ARENA_*`). Syntax: new_command(skin).md "Arena overlay".
 *
 * Task 11: TEXTINPUT caret / selection / clipboard, IME composition, CJK fallback fonts.
 * Task 8: generic BUTTON ops 410-442 / 450-479 (`PollArenaButtons`), dispatched by arena_overlay.
 * Task 6: `#SRC_ARENA_GRAPH` (`skstruct::arenaGraph`) + BUTTON 428-430 graph tabs.
 * Task 5: `#SRC_ARENA_CHATLOG` (`skstruct::arenaChatLog`) + BUTTON 417 Send.
 * Task 4: `#SRC_ARENA_PLAYERLIST` (`skstruct::arenaPlayerList`) + BUTTON 422/423 host actions.
 * Task 3: `#SRC_ARENA_TEXTINPUT` (`skstruct::arenaTextInput`). Named SkinObject members (not packed
 * into `otherObject`); InitSkin / ReadDST / font rebind manage them like other typed objects.
 * Runtime state (focus, UTF-8 decoder) lives here.
 */
namespace openlr2::arena_skin {

/** TEXTINPUT field kinds (locked: SRC field op1). Buffer owners: see TextBuffers. */
enum class TextKind : int {
	RoomId = 0,  // arena::RoomIdInputBuf() — room code A-Z0-9 4-16 (Enter = Connect)
	LanHost = 1, // legacy/unused (host is config arena_host)
	LanUser = 2, // arena::LanUserInputBuf() — username (Enter = Connect)
	Chat = 3,    // overlay chat buffer (Enter = send)
};
constexpr int kTextKindCount = 4;

/** Single keyboard-focus owner for Arena text fields (skin objects and the failed-skin fallback share it). */
enum class FocusField { None, RoomId, LanHost, LanUser, Chat };

[[nodiscard]] FocusField& FocusRef();
[[nodiscard]] constexpr FocusField FocusFromKind(int kind) {
	return (kind >= 0 && kind < kTextKindCount) ? static_cast<FocusField>(kind + 1) : FocusField::None;
}
[[nodiscard]] constexpr int KindFromFocus(FocusField f) { return static_cast<int>(f) - 1; }

struct TextBuffers {
	char* roomId = nullptr;
	std::size_t roomCap = 0;
	char* lanHost = nullptr;
	std::size_t lanHostCap = 0;
	char* lanUser = nullptr;
	std::size_t lanUserCap = 0;
	char* chat = nullptr;
	std::size_t chatCap = 0;
};

/** Result of one frame of text-input processing. */
struct TextInputFrameResult {
	/**
	 * Kind whose skin-owned field received Enter this frame (-1 = none). Fields without a skin object keep their
	 * own Enter handling in the overlay fallback. Host decides what "commit" means (Connect / Send).
	 */
	int committedKind = -1;
};

/** Parse `#SRC_ARENA_TEXTINPUT,<id>,<font>,<kind>,<align>,<pad>,<boxstyle>`. Returns false (and logs) on bad kind. */
[[nodiscard]] bool ParseSrcTextInput(skstruct* sk, const CSVbuf& csv, int line);

/** True when the loaded skin has at least one TEXTINPUT of this kind. */
[[nodiscard]] bool SkinOwnsKind(const skstruct* sk, int kind);

/**
 * Per-frame: hit-test clicks (focus) on visible TEXTINPUT objects. `mouseL` = 1 on the press edge.
 * Clicking outside every skin field clears focus when the focused kind is skin-owned.
 */
void HandleClicks(game* g, skstruct* sk, Timer* T, int offX, int offY, int mx, int my, int mouseL, bool inputAllowed);

/**
 * Drain DxLib's char queue into the focused buffer at the caret (single input path for skin + fallback).
 * Ctrl+A/C/X/V, Backspace and Enter arrive as control codes in the queue; Left/Right/Home/End/Delete (+Shift)
 * are polled with their own key repeat. Enter commits from the queue, so the Enter that confirms an IME
 * conversion (no WM_CHAR) never sends.
 */
[[nodiscard]] TextInputFrameResult PumpTextInput(game* g, skstruct* sk, const TextBuffers& bufs);

/** Draw every visible TEXTINPUT (box + clipped text + selection + caret + IME composition / candidates). */
void DrawTextInputs(game* g, skstruct* sk, Timer* T, int offX, int offY, const TextBuffers& bufs);

/** Fields that take IME input: every kind but the ASCII room id. */
[[nodiscard]] constexpr bool KindWantsIme(int kind) {
	return kind > static_cast<int>(TextKind::RoomId) && kind < kTextKindCount;
}

/**
 * Per-frame IME owner (call every frame, also while the overlay is hidden). DxLib's IME is enabled only while
 * `wantIme` (an IME kind is focused and the overlay takes input), then the composition is snapshotted for
 * DrawTextInputs. DxLib hides the OS composition / candidate windows, so the overlay draws both.
 */
void UpdateIme(bool wantIme);

/** Reset focus + decoder + caret, and release the IME (skin reload / host shutdown). */
void ResetRuntime();

/**
 * Sample skin homes: Menu (40,40), Graph (580,40), Hud (580,460). Call each frame before Resolve/draw so
 * panel drag offsets apply to hit-tests and custom Arena objects.
 */
void SetLayerOrigins(int menuX, int menuY, int graphX, int graphY, int hudX, int hudY);
/** Offset for a DST's layer (1001=Graph, 1002=Hud, else Menu) from SetLayerOrigins. */
void LayerOffsetFromDst(const DSTstruct& dst, int& ox, int& oy);

/**
 * I10: give every skin font a glyph fallback chain (first installed of Meiryo / Yu Gothic / MS Gothic, then
 * Malgun Gothic) via DxLib substitution fonts, so JA and KO text render whatever `config.skin.fontname` is.
 * Call after the skin's #FONTs are created.
 */
void AttachCjkFallbackFonts(skstruct* sk);
/** Delete the substitution fonts created by AttachCjkFallbackFonts (skin reload / host shutdown). */
void ReleaseCjkFallbackFonts();
/**
 * Scene LoadSceneG → InitFontToHandle wipes every DxLib font handle, including Arena's.
 * Snapshot after Arena #FONT load; Ensure before each Arena draw to recreate + rebind if wiped.
 */
void SnapshotArenaFontSpecs(skstruct* sk);
void EnsureArenaFonts(skstruct* sk);

// --- Task 4: #SRC_ARENA_PLAYERLIST ----------------------------------------------------------------

/** BUTTON `op1` values the Arena overlay dispatches for the player list (host actions on the selection). */
constexpr int kButtonGiveHost = 422;
constexpr int kButtonKick = 423;

/**
 * Parse `#SRC_ARENA_PLAYERLIST,<id>,<font>,<rowH>,<align>,<pad>,<boxstyle>[,<gr>,<sx>,<sy>,<sw>,<sh>]`.
 * Optional trailing fields crop a host-badge IMAGE from `#IMAGE` index `gr` (drawn instead of a `*` prefix).
 */
[[nodiscard]] bool ParseSrcPlayerList(skstruct* sk, const CSVbuf& csv, int line);

/**
 * `[R]` ready-on-room-chart prefix + username.
 * When `hostIcon` is false, host peers also get a `* ` text prefix (fallback if the skin has no host IMAGE).
 */
[[nodiscard]] std::string PeerRowLabel(const ArenaPeer& p, const ArenaRoomState& state, bool hostIcon = false);

/** Row index into `ArenaRoomState::players` of the selected peer; -1 = none. Shared by skin lists and BUTTON 422/423. */
[[nodiscard]] int SelectedPeerIndex();
/** Select row `index` (out of range clears). Tracks the peer's playerId so roster changes cannot shift the target. */
void SelectPeer(const ArenaRoomState& state, int index);
/** Per-frame: re-resolve the selection by playerId (clears when the peer left / not connected). */
void SyncSelection(const ArenaRoomState& state);

/** Pointer sample for the list pass (`mouseL`: 1 press edge, 2 hold, 3 release; `wheel` = DxLib wheel volume). */
struct PointerInput {
	int mx = 0;
	int my = 0;
	int mouseL = 0;
	int wheel = 0;
	bool allowed = true;
};

/**
 * Per-frame: wheel scroll, click-to-select row and right-edge drag-resize on every visible PLAYERLIST.
 * Resize is persisted to arena.ini on release.
 */
void UpdatePlayerLists(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state);

/** Draw every visible PLAYERLIST (above the plain skin objects, like TEXTINPUT). */
void DrawPlayerLists(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state);

/**
 * Guard for host actions: connected, local player is host, a peer is selected and it is not the local player.
 * On success `peerId` = target `ArenaPeer::playerId`.
 */
[[nodiscard]] bool ResolveHostActionTarget(const ArenaRoomState& state, int& peerId);

// --- Task 5: #SRC_ARENA_CHATLOG -------------------------------------------------------------------

/** BUTTON `op1`: Send the chat buffer (TEXTINPUT kind 3). */
constexpr int kButtonSendChat = 417;

/** Parse `#SRC_ARENA_CHATLOG,<id>,<font>,<lineH>,<pad>,<boxstyle>`. */
[[nodiscard]] bool ParseSrcChatLog(skstruct* sk, const CSVbuf& csv, int line);


/** Per-frame: wheel scroll over a visible CHATLOG; stick-to-bottom is re-derived (at the end = stuck). */
void UpdateChatLogs(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state);

/** Draw every visible CHATLOG (above the plain skin objects, like TEXTINPUT / PLAYERLIST). */
void DrawChatLogs(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state);

/** Jump to the newest message and stick there (called after the local player sends a chat line). */
void ChatStickToBottom();

// --- Task 6: #SRC_ARENA_GRAPH ---------------------------------------------------------------------

/** BUTTON `op1`: Graph tab Score (EX) / BP / MAX COMBO. */
constexpr int kButtonGraphScore = 428;
constexpr int kButtonGraphBp = 429;
constexpr int kButtonGraphCombo = 430;

/** GRAPH object part (SRC field 3). */
enum class GraphPart : int {
	Bars = 0,    // plot: bars, values, names, A/AA/AAA guides (Score tab); width grows with the player count
	Details = 1, // table: Player EX Rate BP PG GR GD BD/PR, wheel-scrolls when rows overflow the DST height
	Footer = 2,  // one text line: "Option <x>  Gauge <y>"
};

/** Graph tab driven by skin BUTTON 428-430: 0 Score (EX), 1 BP, 2 MAX COMBO. */
[[nodiscard]] int& GraphTabRef();

/** Parse `#SRC_ARENA_GRAPH,<id>,<font>,<part>,<rowH>,<pad>,<colW>,<minW>,<boxstyle>`. */
[[nodiscard]] bool ParseSrcGraph(skstruct* sk, const CSVbuf& csv, int line);


/** Per-frame: wheel-scroll the Details part under the cursor (row clamp keeps it valid when peers leave). */
void UpdateGraphs(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state);

/** Draw every visible GRAPH object (above the plain skin objects, like the other Arena objects). */
void DrawGraphs(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in, const ArenaRoomState& state);

// --- Task 7: SFX file-pick buttons ----------------------------------------------------------------

/** BUTTON `op1`: item SFX file pick / preview (row = SRC field 14 = `op4`) and reset all. */
constexpr int kButtonSfxPick = 436;
constexpr int kButtonSfxPreview = 437;
constexpr int kButtonSfxReset = 438;

// --- Task 8: generic Arena BUTTON ops -------------------------------------------------------------

/** Arena BUTTON `op1` ranges dispatched by the overlay: 410..442 (table in new_command(skin).md) and 450..479. */
constexpr int kButtonOpFirst = 410;
constexpr int kButtonOpLast = 442;
constexpr int kButtonExtFirst = 450;
constexpr int kButtonExtLast = 479;
[[nodiscard]] constexpr bool IsArenaButtonOp(int op) {
	return (op >= kButtonOpFirst && op <= kButtonOpLast) || (op >= kButtonExtFirst && op <= kButtonExtLast);
}

struct ButtonHit {
	int op = 0;  // BUTTON op1; 0 = no press this frame
	int arg = 0; // SRC field 14 (`op4`, default 0): row / binding / item-field index
};

/** Press-edge hit test of visible Arena BUTTONs (`IsArenaButtonOp`). The last-declared (topmost) hit wins. */
[[nodiscard]] ButtonHit PollArenaButtons(game* g, skstruct* sk, Timer* T, int offX, int offY, const PointerInput& in);

/** Union of the visible rects of BUTTONs with `op1` in [opMin, opMax]. false = none visible. */
[[nodiscard]] bool ButtonsBounds(game* g, skstruct* sk, Timer* T, int offX, int offY, int opMin, int opMax, int& x0, int& y0, int& x1, int& y1);

/** Largest `op4` among BUTTONs with `op1` in [opMin, opMax] (any visibility); -1 = none declared. */
[[nodiscard]] int MaxButtonArg(const skstruct* sk, int opMin, int opMax);

/**
 * Word-wrap `s` for the first `#SRC_TEXT` whose `st` is `slot`, using that object's font and first-frame DST width
 * (minus 4 px). Returns at most `maxLines` lines (the last one is cut, not ellipsised). No such TEXT: `s` unwrapped.
 */
[[nodiscard]] std::vector<std::string> WrapForTextSlot(const skstruct* sk, int slot, const std::string& s, int maxLines);

// --- Pure helpers (no DxLib dependency; unit-testable) --------------------------------------------

/**
 * Bars width policy (I5): `minW + nPlayers * colW`, clamped to `maxW` (room left on screen from the DST x) and >= 1.
 * `colW <= 0` disables growth: the DST width is used (still clamped to `maxW`).
 */
[[nodiscard]] int GraphWidth(int minW, int colW, int nPlayers, int dstW, int maxW);

/** One wrapped visual line: byte range inside the source string. */
struct WrapSpan {
	int off = 0;
	int len = 0;
};
/** Pixel width of one UTF-8 codepoint (`cp` points at its lead byte, `len` bytes). */
using CodepointWidthFn = std::function<int(const char* cp, int len)>;
/**
 * Word-wrap `s` (UTF-8) to `maxW` px, appending spans to `out`. Breaks at the last blank that fits, otherwise
 * inside the word at a codepoint boundary (so CJK wraps anywhere). The blank at a break is dropped. At least one
 * codepoint is placed per line, so it always terminates. An empty string yields one empty span.
 */
void WrapUtf8(const char* s, int maxW, const CodepointWidthFn& width, std::vector<WrapSpan>& out);

/** Clamp a first-visible-row scroll value to [0, max(0, rowCount - visibleRows)]. */
[[nodiscard]] int ClampScroll(int scroll, int rowCount, int visibleRows);
/** Clamp a resized list width to the allowed range. */
[[nodiscard]] int ClampListWidth(int w);

/** Remove the last UTF-8 codepoint (walks back over continuation bytes). No-op on empty. */
void Utf8PopBack(char* s);
/** Byte offset of the codepoint boundary before `pos` (0 stays 0). */
[[nodiscard]] int Utf8PrevBoundary(const char* s, int pos);
/** Byte offset of the codepoint boundary after `pos` in a string of `n` bytes (`n` stays `n`). */
[[nodiscard]] int Utf8NextBoundary(const char* s, int pos, int n);
/** True if `s` is well-formed UTF-8. */
[[nodiscard]] bool Utf8Valid(const char* s);

} // namespace openlr2::arena_skin
