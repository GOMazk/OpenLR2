#pragma once

#include "arena_types.h"

struct game;

/**
 * Persistent Arena skin overlay (Select/Play/Result).
 * See docs/superpowers/specs/2026-11-22-arena-skinnable-overlay-design.md
 */
namespace openlr2::arena_overlay {

[[nodiscard]] bool InitHost(game* g);
void ShutdownHost(game* g);
[[nodiscard]] bool LoadSkin(game* g);
/** Force reload (clears loaded + sticky failed flags). Use from Skinselect after the user picks an Arena skin. */
[[nodiscard]] bool ReloadSkin(game* g);
[[nodiscard]] bool IsHostReady();
[[nodiscard]] bool IsSkinLoaded();
/** True after a hard LoadSkin failure (sticky until InitHost/ShutdownHost); callers must not retry per frame. */
[[nodiscard]] bool IsSkinLoadFailed();

/**
 * Arena skin binding: dst_option flags 1000..1039 (1005/1006 = connected/disconnected IMAGE; 1007/1008 retired, always off), NUMBER 500.., TEXT 500..799 (see
 * new_command(skin).md "Arena overlay"). Layer flags come from the host's visibility state.
 */
struct ArenaSkinLayerFlags {
	bool menuVisible = false; /* Lobby/Settings window open */
	bool menuCollapsed = false; /* Menu collapsed to its title strip (body layers hidden) */
	int mainTab = 0;          /* 0 = Lobby, 1 = Settings */
	int lobbyTab = 0;         /* 0 = Chat, 1 = Room settings */
	bool graphVisible = false;
	bool hudVisible = false;      /* item HUD (graph open + connected + item mode) */
	bool itemEditVisible = false; /* item-settings modal */
	bool bindWaiting = false;     /* key-bind capture active */
	bool muteGameInputs = false;
	bool automaticGraph = false;
	bool randomFlip = false;
	bool itemModeEnabled = false; /* local host flag (sent with chart select) */
};
void BindArenaSkinState(game* g, const openlr2::ArenaRoomState& state, const ArenaSkinLayerFlags& layers);

/** dst_option 1000..1039 value last written by BindArenaSkinState (false for unknown/unset ids). */
[[nodiscard]] bool SkinOptionFlag(int option);

/** Held-item combo progress toward the next level, 0..100 % (NUMBER 508 / BARGRAPH 500). */
[[nodiscard]] int HeldItemProgressPercent();
/** Item-settings modal threshold draft % (NUMBER 509). -1 while the modal is closed. */
[[nodiscard]] int ItemEditThresholdPercent();
/**
 * Item-settings modal field (NUMBER 510..553 = 510 + itemIndex*4 + field).
 * field 0..2 = Lv1..Lv3, 3 = weight. -1 while closed / out of range.
 */
[[nodiscard]] int ItemEditFieldValue(int numberSlot);

/** Push TEXT slots + run skin buttons + draw skin + built-in chrome/graph. */
void Frame(
	game* g,
	const openlr2::ArenaRoomState& state,
	bool& menuVisible,
	bool& graphVisible,
	bool& muteGameInputs,
	bool& itemModeEnabled,
	bool& automaticGraph,
	bool& randomFlip,
	char* roomIdInput,
	size_t roomIdCap,
	char* lanHostInput,
	size_t lanHostCap,
	char* lanUserInput,
	size_t lanUserCap,
	char* chatInput,
	size_t chatCap
);

/**
 * Run Arena BUTTON op `op` (410..442 / 450..479, table in new_command(skin).md) with SRC `op4` = `arg`.
 * Used by the overlay's skin pass and by scene skins (SetObjectValue_Button). No-op before the first Frame.
 */
void DispatchButtonOp(game* g, int op, int arg);

/** True while item-settings or bind modal is open (extra input gate). */
[[nodiscard]] bool IsModalOpen();

/** Skin / overlay toast. */
void PushToast(int kind /*0 info..3 error*/, const char* message);
/** Two-line toast: title above body. Empty title = single-line. */
void PushToast(int kind, const char* title, const char* message);

/** True while Settings → Bind is waiting for a key (suppress EdgeHit toggles). */
[[nodiscard]] bool IsWaitingForKeyBind();

} // namespace openlr2::arena_overlay
