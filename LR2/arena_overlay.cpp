#include "arena_overlay.h"

#include "En_timer.h"
#include "LR2_arena.h"
#include "LR2_skinload.h"
#include "LR2_skindraw.h"
#include "LR2_skinobject.h"
#include "arena_backend.h"
#include "arena_gui_util.h"
#include "arena_skin_objects.h"
#include "arena_keys.h"
#include "arena_maniac.h"
#include "structure.h"

#include <DxLib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <iterator>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#else
#include "En_dxlibstub.h"
#endif

namespace openlr2::arena_overlay {
namespace {

bool gHostReady = false;
bool gSkinLoaded = false;
/** Hard load failure: do not retry (or toast) every frame. Cleared by InitHost/ShutdownHost. */
bool gSkinLoadFailed = false;
/** Visibility edge for restarting arena clock timers (see TickArenaTimer). */
bool gOverlayWasVisible = false;

struct ToastEntry {
	std::string title;
	std::string message;
	int kind = 0;
	int expireMs = 0;
};
std::deque<ToastEntry> gToasts;

// Keyboard focus is shared with skin TEXTINPUT objects (arena_skin_objects); the failed-skin fallback uses it too.
using FocusField = openlr2::arena_skin::FocusField;
FocusField& gFocus = openlr2::arena_skin::FocusRef();
bool gSkinSendRequested = false;   // skin BUTTON 417 pressed this frame (consumed by PumpTextAndCommit)
int gLobbyTab = 0;
int gMainTab = 0;
// Graph tab (0 Score, 1 BP, 2 Combo) is shared with skin BUTTON 428-430 (arena_skin_objects).
int& gGraphTab = openlr2::arena_skin::GraphTabRef();

bool gPosLoaded = false;

/** Sample-skin panel homes; dragged and persisted as menuPos/graphPos/hudPos. */
constexpr int kMenuHomeX = 40;
constexpr int kMenuHomeY = 40;
constexpr int kMenuW = 520;
constexpr int kMenuH = 664; // titlebar 24 + body 640 (exact 2x panel SRC)
constexpr int kMenuTitleH = 36;
constexpr int kGraphHomeX = 580;
constexpr int kGraphHomeY = 40;
constexpr int kGraphW = 660;
constexpr int kGraphH = 400;
constexpr int kGraphTitleH = 40;
constexpr int kHudHomeX = 580;
constexpr int kHudHomeY = 460;
constexpr int kHudW = 660; // matches graph-width HUD panel (2x atlas 330x80)
constexpr int kHudH = 160;
constexpr int kHudTitleH = 28;
int gMenuX = kMenuHomeX;
int gMenuY = kMenuHomeY;
int gGraphX = kGraphHomeX;
int gGraphY = kGraphHomeY;
int gHudX = kHudHomeX;
int gHudY = kHudHomeY;
enum class DragTarget { None, Menu, Graph, Hud };
DragTarget gDragTarget = DragTarget::None;
int gDragOffX = 0;
int gDragOffY = 0;

openlr2::arena_keys::Binding gWaitingBind{openlr2::arena_keys::Binding::Count};
openlr2::arena_keys::Key gAlreadyBound{};
bool gWaitingForKeyBind = false;
bool gItemSettingsOpen = false;
/** Menu collapsed to its title strip (I3); persisted as arena.ini `menuCollapsed`. Loaded in EnsurePosLoaded. */
bool gMenuCollapsed = false;
/** Skin row lists (BUTTON 435 binds / 436-437 SFX / 450-451 item edit): first visible row; wheel over the buttons. */
int gSkinBindScroll = 0;
int gSkinSfxScroll = 0;
int gSkinItemScroll = 0;

/** Host toggles / buffers owned by LR2_arena, captured each Frame so DispatchButtonOp can run from any skin pass. */
struct FrameRefs {
	bool* menuVisible = nullptr;
	bool* graphVisible = nullptr;
	bool* muteGameInputs = nullptr;
	bool* itemModeEnabled = nullptr;
	bool* automaticGraph = nullptr;
	bool* randomFlip = nullptr;
	char* roomId = nullptr;
	char* lanHost = nullptr;
	char* lanUser = nullptr;
};
FrameRefs gRefs;
bool gRefsValid = false;

bool gChatStickBottom = true;

std::vector<openlr2::arena_maniac::ItemDef> gItemsTmp;
std::vector<openlr2::arena_maniac::ItemDef> gItemsDefault;
int gThresholdTmp = 10;
int gThresholdDefault = 10;
bool gItemDefaultsCaptured = false;

int gUiMx = 0;
int gUiMy = 0;
int gUiMouseL = 0; // 0 idle 1 press 2 hold 3 release
int gUiWheel = 0;
bool gUiWasDown = false;
/** Confirm-Leave: first click arms, second click within window actually leaves. */
int gLeaveConfirmUntilMs = 0;

bool Hit(int x, int y, int w, int h, int mx, int my) {
	return mx >= x && my >= y && mx < x + w && my < y + h;
}

void SampleOverlayPointer() {
	GetMousePoint(&gUiMx, &gUiMy);
	const bool down = (GetMouseInput() & MOUSE_INPUT_LEFT) != 0;
	if (down && !gUiWasDown) gUiMouseL = 1;
	else if (down) gUiMouseL = 2;
	else if (gUiWasDown) gUiMouseL = 3;
	else gUiMouseL = 0;
	gUiWasDown = down;
	gUiWheel = GetMouseWheelRotVol();
}

/** After Join/Connect: drop press edge so the join click cannot also hit Leave. */
void ConsumeOverlayClick(game* g = nullptr) {
	GetMousePoint(&gUiMx, &gUiMy);
	gUiWasDown = (GetMouseInput() & MOUSE_INPUT_LEFT) != 0;
	gUiMouseL = 0;
	gUiWheel = 0;
	// Also clear scene KeyInput so Select BUTTON handlers do not play option_change / steal the click.
	if (g != nullptr) {
		g->KeyInput.mouse_buttonL = 0;
		g->KeyInput.mouse_buttonR = 0;
		g->KeyInput.mousewheel = 0;
	}
}

void ClampPanel(int& x, int& y, int w, int h) {
	int sx = 1280;
	int sy = 720;
	GetDrawScreenSize(&sx, &sy);
	if (sx < 64) sx = 1280;
	if (sy < 64) sy = 720;
	if (x + w > sx) x = sx - w;
	if (y + h > sy) y = sy - h;
	if (x < 0) x = 0;
	if (y < 0) y = 0;
}

void PersistPositions() {
	openlr2::arena_gui::SaveWindowPos("menuPos", gMenuX, gMenuY);
	openlr2::arena_gui::SaveWindowPos("graphPos", gGraphX, gGraphY);
	openlr2::arena_gui::SaveWindowPos("hudPos", gHudX, gHudY);
}

void EnsurePosLoaded() {
	if (gPosLoaded) return;
	openlr2::arena_gui::LoadWindowPos("menuPos", gMenuX, gMenuY, kMenuHomeX, kMenuHomeY);
	openlr2::arena_gui::LoadWindowPos("graphPos", gGraphX, gGraphY, kGraphHomeX, kGraphHomeY);
	openlr2::arena_gui::LoadWindowPos("hudPos", gHudX, gHudY, kHudHomeX, kHudHomeY);
	gMenuCollapsed = openlr2::arena_gui::LoadMenuCollapsed();
	gPosLoaded = true;
}

void SyncLayerOrigins() {
	openlr2::arena_skin::SetLayerOrigins(gMenuX, gMenuY, gGraphX, gGraphY, gHudX, gHudY);
}

/** Bump the last draw-buffer entries by the DST's panel layer offset. */
void BumpLastDraw(skstruct* sk, const DSTstruct& dst, int beforeCount) {
	int ox = 0;
	int oy = 0;
	openlr2::arena_skin::LayerOffsetFromDst(dst, ox, oy);
	if (ox == 0 && oy == 0) return;
	for (int i = beforeCount; i < sk->drBuf.count; ++i) {
		sk->drBuf.dstd[i].x += static_cast<float>(ox);
		sk->drBuf.dstd[i].y += static_cast<float>(oy);
	}
}

void UpdatePanelDrag(bool menuVisible, bool graphVisible, bool hudVisible) {
	const int mx = gUiMx;
	const int my = gUiMy;
	const int mouseL = gUiMouseL;
	if (mouseL == 0 || mouseL == 3) {
		if (gDragTarget != DragTarget::None && mouseL == 3) PersistPositions();
		gDragTarget = DragTarget::None;
		return;
	}
	if (mouseL == 1 && gDragTarget == DragTarget::None && !gWaitingForKeyBind && !gItemSettingsOpen) {
		// Title strip only; skip chrome button zones so Lobby/Settings/Close still click.
		if (menuVisible && Hit(gMenuX, gMenuY, kMenuW, kMenuTitleH, mx, my)
			&& !Hit(gMenuX + 200, gMenuY + 4, 340, 28, mx, my)) {
			gDragTarget = DragTarget::Menu;
			gDragOffX = mx - gMenuX;
			gDragOffY = my - gMenuY;
		} else if (graphVisible && Hit(gGraphX, gGraphY, kGraphW, kGraphTitleH, mx, my)
			&& !Hit(gGraphX + 20, gGraphY + 8, 320, 32, mx, my)
			&& !Hit(gGraphX + kGraphW - 40, gGraphY + 8, 36, 32, mx, my)) {
			gDragTarget = DragTarget::Graph;
			gDragOffX = mx - gGraphX;
			gDragOffY = my - gGraphY;
		} else if (hudVisible && Hit(gHudX, gHudY, kHudW, kHudTitleH, mx, my)) {
			gDragTarget = DragTarget::Hud;
			gDragOffX = mx - gHudX;
			gDragOffY = my - gHudY;
		}
	}
	if (gDragTarget == DragTarget::Menu && menuVisible) {
		gMenuX = mx - gDragOffX;
		gMenuY = my - gDragOffY;
		ClampPanel(gMenuX, gMenuY, kMenuW, gMenuCollapsed ? kMenuTitleH : kMenuH);
	} else if (gDragTarget == DragTarget::Graph && graphVisible) {
		gGraphX = mx - gDragOffX;
		gGraphY = my - gDragOffY;
		ClampPanel(gGraphX, gGraphY, kGraphW, kGraphH);
	} else if (gDragTarget == DragTarget::Hud && hudVisible) {
		gHudX = mx - gDragOffX;
		gHudY = my - gDragOffY;
		ClampPanel(gHudX, gHudY, kHudW, kHudH);
	} else if (gDragTarget != DragTarget::None && mouseL != 1 && mouseL != 2) {
		gDragTarget = DragTarget::None;
	}
}

bool ModalBlocks() {
	// Key-bind capture owns the pointer entirely. Item-edit stays clickable: PollArenaButtons still runs and
	// DispatchButtonOp filters to Save/Cancel/Reset/+/- (and Close). Blocking poll here made the modal dead.
	return gWaitingForKeyBind;
}

void ToggleMenuCollapsed() {
	gMenuCollapsed = !gMenuCollapsed;
	openlr2::arena_gui::SaveMenuCollapsed(gMenuCollapsed);
}

void StartKeyBind(openlr2::arena_keys::Binding b) {
	gWaitingBind = b;
	gAlreadyBound = {};
	gWaitingForKeyBind = true;
	gFocus = FocusField::None;
}

/**
 * Leave (skin BUTTON 411 and the failed-skin fallback): only while connected (never HTTP-leave a stale room id), hard-blocked
 * during join grace, then two presses within 3 s (first arms, second leaves) to kill phantom presses.
 */
void RequestLeave(game* g, const openlr2::ArenaRoomState& state) {
	if (!state.connected || openlr2::arena::IsLeaveBlocked()) return;
	const int nowMs = static_cast<int>(GetNowCount());
	if (nowMs < gLeaveConfirmUntilMs) {
		gLeaveConfirmUntilMs = 0;
		ErrorLogFmtAdd("Arena overlay Confirm Leave click\n");
		openlr2::arena::Leave(g);
	} else {
		gLeaveConfirmUntilMs = nowMs + 3000;
		ErrorLogFmtAdd("Arena overlay Leave armed (confirm)\n");
	}
}

void ResetArenaSkstructFields(skstruct* sk, game* g) {
	for (int i = 0; i < 200; i++) {
		sk->caption[i].fillzero();
		sk->caption[i].assign("(null)");
		sk->GrHandle[i] = -1;
	}
	for (int i = 0; i < 10; i++) {
		sk->helpfilePath[i].fillzero();
		sk->helpfilePath[i].assign("(null)");
	}
	for (int i = 0; i < 20; i++) {
		sk->customfileRANDOM[i].fillzero();
		sk->customfile[i].fillzero();
	}
	sk->skinMD5.fillzero();
	sk->skinMD5.resize2(34);
	sk->skFontname.fillzero();
	sk->skFontname.assign(&g->config.skin.fontname);
	sk->fontname.assign(&g->config.skin.fontname);
	sk->disableImageFont = g->config.skin.disableImageFont;
	sk->drBuf.disableImageFont = g->config.skin.disableImageFont;
}

bool Clicked(int x, int y, int w, int h, int mx, int my, int mouseL) {
	return mouseL == 1 && Hit(x, y, w, h, mx, my);
}

void DrawPanel(int x, int y, int w, int h, int a = 200) {
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, a);
	DrawBox(x, y, x + w, y + h, GetColor(20, 20, 28), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
	DrawBox(x, y, x + w, y + h, GetColor(90, 90, 110), FALSE);
}

void DrawLabel(int x, int y, const char* text, int color = -1) {
	if (color < 0) color = GetColor(255, 255, 255);
	DrawString(x, y, text, color);
}

bool DrawButtonEx(int x, int y, int w, int h, const char* label, int mx, int my, int mouseL, bool enabled) {
	const bool hover = enabled && Hit(x, y, w, h, mx, my);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 220);
	int fill = GetColor(40, 50, 70);
	if (!enabled) fill = GetColor(28, 28, 34);
	else if (hover) fill = GetColor(70, 90, 130);
	DrawBox(x, y, x + w, y + h, fill, TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
	DrawBox(x, y, x + w, y + h, GetColor(120, 140, 180), FALSE);
	DrawString(x + 8, y + h / 2 - 8, label, enabled ? GetColor(240, 240, 240) : GetColor(120, 120, 130));
	return enabled && Clicked(x, y, w, h, mx, my, mouseL);
}

bool DrawButton(int x, int y, int w, int h, const char* label, int mx, int my, int mouseL) {
	return DrawButtonEx(x, y, w, h, label, mx, my, mouseL, true);
}

bool PickAudioFile(char* outPath, size_t outCap) {
#ifdef _WIN32
	if (outPath == nullptr || outCap < 4) return false;
	outPath[0] = '\0';
	OPENFILENAMEA ofn{};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = GetMainWindowHandle();
	ofn.lpstrFile = outPath;
	ofn.nMaxFile = static_cast<DWORD>(outCap);
	ofn.lpstrFilter = "Audio files\0*.wav;*.ogg;*.mp3\0All\0*.*\0";
	ofn.nFilterIndex = 1;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
	return GetOpenFileNameA(&ofn) == TRUE;
#else
	(void)outPath;
	(void)outCap;
	return false;
#endif
}

// --- Arena skin binding tables (documented in new_command(skin).md) -----------------------------
// TEXT slots live in txtStruct.objectStr[500..599]; 0..399 stay scene-owned (Select uses 300/301/302).
constexpr int kTextTitle = 500;
constexpr int kTextConnection = 501;
constexpr int kTextChartTitle = 502;
constexpr int kTextChartArtist = 503;
constexpr int kTextChartPath = 504;
constexpr int kTextSelectedPeer = 505;
constexpr int kTextRoomId = 506;
constexpr int kTextTransport = 507;
constexpr int kTextPlayerRow0 = 510; // 510..529
constexpr int kPlayerRows = 20;
constexpr int kTextChatLine0 = 530; // 530..559 reserved; 12 lines filled
constexpr int kChatLines = 12;
constexpr int kTextLabelGiveHost = 580; // static captions for skin BUTTON 422 / 423
constexpr int kTextLabelKick = 581;
constexpr int kTextLabelSend = 582; // static caption for skin BUTTON 417 (Send chat)
constexpr int kTextLabelGraphScore = 583; // static captions for skin BUTTON 428 / 429 / 430 (Graph tabs)
constexpr int kTextLabelGraphBp = 584;
constexpr int kTextLabelGraphCombo = 585;
constexpr int kTextSfxName0 = 560;  // 560..567: item SFX display name per row (rows past ListSfx() are empty)
constexpr int kTextSfxPath0 = 568;  // 568..575: custom path or "(Default)" per row
constexpr int kSfxRows = 8;
constexpr int kTextLabelSfxPick = 586; // static captions for skin BUTTON 436 / 437 / 438
constexpr int kTextLabelSfxPlay = 587;
constexpr int kTextLabelSfxReset = 588;
constexpr int kTextLeaveCaption = 589;   // "Leave" / "Confirm?" (armed) / "Leave (wait)" (join grace)
constexpr int kTextItemName0 = 600;      // 600..615: item edit row names (row = visible row; + item scroll)
constexpr int kItemRows = 16;
constexpr int kTextItemValue0 = 616;     // 616..679: item edit value labels, 616 + row*4 + field (lv1, lv2, lv3, weight)
constexpr int kTextItemThreshold = 680;  // item edit threshold "N%"
constexpr int kTextHeldIcon = 681;       // HUD held item label ("Empty" when none)
constexpr int kTextEffect0 = 682;        // 682..685: HUD "Current effects" lines
constexpr int kEffectRows = 4;
constexpr int kTextBind0 = 686;          // 686..689: key binding rows "Label: Key" (row + bind scroll)
constexpr int kBindRows = 4;
constexpr int kTextPathLine0 = 690;      // 690..693: room chart path wrapped to the TEXT 690 DST width
constexpr int kPathLines = 4;
constexpr int kTextBindTitle = 694;      // "Binding key for: X" (bind capture)
constexpr int kTextBindStatus = 695;     // "Press any button..." / "<key> is already bound, ..."
constexpr int kTextRoomItemMode = 696;   // "Item mode from room: on/off"
constexpr int kTextLanServer = 697;      // "Listening on :2222" / "Server stopped"
constexpr int kTextLobbyStatus = 698;    // retired: status chrome is IMAGE + opts 1005-1008
constexpr int kTextCollapseCaption = 699; // "[-]" expanded / "[+]" collapsed
// 700..729: static captions (BUTTON labels / headers), see new_command(skin).md.
constexpr int kTextCaption0 = 700;
const char* const kCaptions[] = {
	"Join",             // 700 (retired)
	"Username",         // 701 (Connect form label)
	"LAN",              // 702 (retired)
	"Connect",          // 703
	"Start server",     // 704
	"Stop server",      // 705
	"Lobby",            // 706
	"Settings",         // 707
	"Chat",             // 708
	"Room settings",    // 709
	"Item settings...", // 710
	"Save",             // 711
	"Cancel",           // 712
	"Reset settings",   // 713
	"Disable game inputs when overlay is shown",           // 714
	"Hide/show graph automatically on scene transitions",  // 715
	"Enable random flip",                                   // 716
	"Enable item / ojama mode",                             // 717
	"Bind",             // 718
	"X",                // 719
	"Use item",         // 720
	"-",                // 721
	"+",                // 722
	"Item",             // 723
	"Lv1",              // 724
	"Lv2",              // 725
	"Lv3",              // 726
	"Wt",               // 727
	"Threshold",        // 728
	"Current effects",  // 729
};

// Item SFX actions for skin BUTTON 436 / 437 / 438.
void SfxPickRow(const std::string& id) {
	char path[MAX_PATH]{};
	if (!PickAudioFile(path, sizeof(path))) return;
	openlr2::arena_maniac::SetSfxCustomPath(id.c_str(), path);
	openlr2::arena_gui::SaveItemSfxPath(id.c_str(), path);
	char msg[320];
	std::snprintf(msg, sizeof(msg), "Succesfully loaded file: %s", path);
	openlr2::arena_overlay::PushToast(1, msg);
}

void SfxResetAll() {
	openlr2::arena_maniac::ResetAllCustomSfx();
	openlr2::arena_gui::ClearItemSfxPaths();
	openlr2::arena_overlay::PushToast(0, "All sound effects reset to default sounds!");
}

// dst_option flags (also evaluated by GetOptionFlag_dst via SkinOptionFlag).
constexpr int kOptBase = 1000;
constexpr int kOptCount = 40; // 1000..1039 (1028..1039 reserved)
enum ArenaOpt : int {
	kOptLobby = 1000,
	kOptGraph = 1001,
	kOptHud = 1002,
	kOptSettings = 1003,
	kOptItemEdit = 1004,
	kOptConnected = 1005,
	kOptDisconnected = 1006,
	kOptTransportIr = 1007,   // legacy: always false
	kOptTransportLan = 1008,  // legacy: always false
	kOptSelfHost = 1009,
	kOptLeaveBlocked = 1010,
	kOptMenu = 1011,          // Menu window open (any tab, collapsed or not)
	kOptCollapsed = 1012,     // Menu collapsed (A_LOBBY / A_SETTINGS are then 0)
	kOptLobbyChat = 1013,     // A_LOBBY and sub-tab Chat
	kOptLobbyRoomSet = 1014,  // A_LOBBY and sub-tab Room settings
	kOptMute = 1015,
	kOptAutoGraph = 1016,
	kOptRandomFlip = 1017,
	kOptItemMode = 1018,      // local host item-mode flag
	kOptLanServer = 1019,     // LAN server running
	kOptLeaveConfirm = 1020,  // Leave armed, next 411 leaves
	kOptHeldItem = 1021,      // HUD: an item is held
	kOptHeldLv1 = 1022,       // HUD: held level 1 / 2 / 3
	kOptHeldLv2 = 1023,
	kOptHeldLv3 = 1024,
	kOptBindWait = 1025,      // key-bind capture active
	kOptCanJoin = 1026,       // same as kOptCanConnect
	kOptCanConnect = 1027,    // disconnected + username + (local server || room code)
	kOptGraphTabScore = 1028, // graph tab 0 Score selected
	kOptGraphTabBp = 1029,    // graph tab 1 BP selected
	kOptGraphTabCombo = 1030, // graph tab 2 MAX COMBO selected
};

constexpr int kNumItemEdit0 = 510;       // 510..553: item edit values, slot = 510 + itemIndex*4 + field
constexpr int kNumItemEditCount = 44;    // 11 items * 4 fields (lv1,lv2,lv3,weight)

// BARGRAPH types (#SRC_BARGRAPH op1), Arena-only.
constexpr int kBarItemProgress = 500;    // 0..1 toward the next item level

bool gSkinOpt[kOptCount]{};

void SetOpt(int id, bool v) {
	if (id >= kOptBase && id < kOptBase + kOptCount) gSkinOpt[id - kOptBase] = v;
}

void SetText(game* g, int slot, const char* s) {
	SetObjectString(static_cast<uint>(slot), CSTR(s != nullptr ? s : ""), g->txtStruct.objectStr);
}

/** Combo progress toward the next held-item level, 0..1. */
float ItemProgress() {
	const auto& held = openlr2::arena_maniac::HeldItem();
	const unsigned combo = openlr2::arena_maniac::CurrentCombo();
	const unsigned thr = openlr2::arena_maniac::Threshold();
	float progress = thr > 0 ? static_cast<float>(combo) / static_cast<float>(thr) : 0.f;
	if (held.level < 3) progress -= static_cast<float>(held.level);
	return std::clamp(progress, 0.f, 1.f);
}

const char* const kAccelLabels[] = {"None", "Accel", "Decel", "Random"};

bool IsAccelItem(const openlr2::arena_maniac::ItemDef& item) { return item.name == "Acceleration"; }

unsigned& ItemField(openlr2::arena_maniac::ItemDef& item, int field) {
	switch (field) {
	case 0: return item.lv1;
	case 1: return item.lv2;
	case 2: return item.lv3;
	default: return item.weight;
	}
}

/** Item edit value label: "N%" (lv), accel mode name (Acceleration lv) or weight. */
std::string ItemValueLabel(const openlr2::arena_maniac::ItemDef& item, int field) {
	char buf[32];
	const unsigned v = field == 0 ? item.lv1 : field == 1 ? item.lv2 : field == 2 ? item.lv3 : item.weight;
	if (field == 3) std::snprintf(buf, sizeof(buf), "%u", v);
	else if (IsAccelItem(item)) std::snprintf(buf, sizeof(buf), "%s", kAccelLabels[v % 4]);
	else std::snprintf(buf, sizeof(buf), "%u%%", v);
	return buf;
}

/**
 * Step one item-edit value by `dir` (-1 / +1), clamped (I6: no wrap): lv 0..100 step 5, weight 0..1000 step 10,
 * Acceleration lv cycles its 4 modes both ways.
 */
void StepItemField(openlr2::arena_maniac::ItemDef& item, int field, int dir) {
	unsigned& v = ItemField(item, field);
	if (field != 3 && IsAccelItem(item)) {
		v = static_cast<unsigned>((static_cast<int>(v % 4) + dir + 4) % 4);
		return;
	}
	const int step = field == 3 ? 10 : 5;
	const int hi = field == 3 ? 1000 : 100;
	v = static_cast<unsigned>(std::clamp(static_cast<int>(v) + dir * step, 0, hi));
}

} // namespace

bool SkinOptionFlag(int option) {
	if (option < kOptBase || option >= kOptBase + kOptCount) return false;
	return gSkinOpt[option - kOptBase];
}

int HeldItemProgressPercent() { return static_cast<int>(std::lround(ItemProgress() * 100.f)); }

int ItemEditThresholdPercent() { return gItemSettingsOpen ? gThresholdTmp : -1; }

int ItemEditFieldValue(int numberSlot) {
	if (!gItemSettingsOpen || numberSlot < kNumItemEdit0 || numberSlot >= kNumItemEdit0 + kNumItemEditCount) return -1;
	const int i = numberSlot - kNumItemEdit0;
	const int item = i / 4;
	const int field = i % 4;
	if (item < 0 || item >= static_cast<int>(gItemsTmp.size())) return -1;
	return static_cast<int>(ItemField(gItemsTmp[static_cast<size_t>(item)], field));
}

namespace {

/** Room chart path lookup hits song.db; cache per hash (retry misses at most every 2 s). */
const std::string& CachedChartPath(game* g, const std::string& hash) {
	static std::string sHash;
	static std::string sPath;
	static int sNextRetryMs = 0;
	const int now = static_cast<int>(GetNowCount());
	if (hash != sHash) {
		sHash = hash;
		sPath = openlr2::arena::LookupChartRelativePath(g, hash);
		sNextRetryMs = now + 2000;
	} else if (sPath.empty() && !hash.empty() && now - sNextRetryMs >= 0) {
		sPath = openlr2::arena::LookupChartRelativePath(g, hash);
		sNextRetryMs = now + 2000;
	}
	return sPath;
}

} // namespace

void BindArenaSkinState(game* g, const openlr2::ArenaRoomState& state, const ArenaSkinLayerFlags& layers) {
	if (g == nullptr) return;
	const bool selfHost = state.connected && state.selfPlayerId != 0 && state.selfPlayerId == state.hostId;

	// --- dst_option flags ---
	for (bool& b : gSkinOpt) b = false;
	// The item edit modal (A_ITEMEDIT) replaces the Menu body while open, so skins can place it in the Menu rect.
	const bool menuBody = layers.menuVisible && !layers.menuCollapsed && !layers.itemEditVisible;
	SetOpt(kOptLobby, menuBody && layers.mainTab == 0);
	SetOpt(kOptSettings, menuBody && layers.mainTab == 1);
	SetOpt(kOptMenu, layers.menuVisible);
	SetOpt(kOptCollapsed, layers.menuVisible && layers.menuCollapsed);
	SetOpt(kOptLobbyChat, menuBody && layers.mainTab == 0 && layers.lobbyTab == 0);
	SetOpt(kOptLobbyRoomSet, menuBody && layers.mainTab == 0 && layers.lobbyTab == 1);
	SetOpt(kOptMute, layers.muteGameInputs);
	SetOpt(kOptAutoGraph, layers.automaticGraph);
	SetOpt(kOptRandomFlip, layers.randomFlip);
	SetOpt(kOptItemMode, layers.itemModeEnabled);
	SetOpt(kOptLanServer, openlr2::arena::IsLanServerRunning());
	SetOpt(kOptBindWait, layers.bindWaiting);
	{
		const int nowMs = static_cast<int>(GetNowCount());
		SetOpt(kOptLeaveConfirm, state.connected && !openlr2::arena::IsLeaveBlocked() && nowMs < gLeaveConfirmUntilMs);
		const char* user = openlr2::arena::LanUserInputBuf();
		const char* room = openlr2::arena::RoomIdInputBuf();
		const bool canConnect = !state.connected && user != nullptr && user[0] != '\0'
			&& (openlr2::arena::IsLanServerRunning() || (room != nullptr && room[0] != '\0'));
		SetOpt(kOptCanJoin, canConnect);
		SetOpt(kOptCanConnect, canConnect);
	}
	const auto& held = openlr2::arena_maniac::HeldItem();
	const auto& items = openlr2::arena_maniac::Items();
	const bool hasHeld = held.rolledItemId >= 0 && held.rolledItemId < static_cast<int>(items.size());
	SetOpt(kOptHeldItem, hasHeld);
	SetOpt(kOptHeldLv1, hasHeld && held.level == 1);
	SetOpt(kOptHeldLv2, hasHeld && held.level == 2);
	SetOpt(kOptHeldLv3, hasHeld && held.level == 3);
	SetOpt(kOptGraph, layers.graphVisible);
	SetOpt(kOptHud, layers.hudVisible);
	SetOpt(kOptItemEdit, layers.itemEditVisible);
	SetOpt(kOptConnected, state.connected);
	SetOpt(kOptDisconnected, !state.connected);
	// Transport toggle removed (LAN only): 1007/1008 stay off.
	SetOpt(kOptTransportIr, false);
	SetOpt(kOptTransportLan, false);
	SetOpt(kOptSelfHost, selfHost);
	SetOpt(kOptLeaveBlocked, openlr2::arena::IsLeaveBlocked());
	{
		const int tab = gGraphTab < 0 ? 0 : (gGraphTab > 2 ? 2 : gGraphTab);
		SetOpt(kOptGraphTabScore, layers.graphVisible && tab == 0);
		SetOpt(kOptGraphTabBp, layers.graphVisible && tab == 1);
		SetOpt(kOptGraphTabCombo, layers.graphVisible && tab == 2);
	}

	// NUMBER 500..553 are resolved live in SetObjectValue_Num (no gSkinNum snapshot).

	// --- TEXT slots (500+; never 300/301 which Select owns) ---
	char line[256];
	SetText(g, kTextTitle, "OpenLR2 Arena");
	// Disconnected help / Connected badges are skin IMAGE + opts 1005/1006.
	// Connected room line is skin IMAGE "Room"/"-"/"players" + TEXT 506 (code) + NUMBER 500 (count).
	SetText(g, kTextConnection, "");
	SetText(g, 730, ""); // Room ID label is skin IMAGE
	SetText(g, 731, "Username"); // lobby Username label (SRC_TEXT 731; no atlas sprite)
	SetText(g, kTextChartTitle, state.chartTitle.c_str());
	SetText(g, kTextChartArtist, state.chartArtist.c_str());
	SetText(g, kTextChartPath, ""); // path hidden (privacy / clutter)
	const int selPeer = openlr2::arena_skin::SelectedPeerIndex();
	if (selPeer >= 0 && selPeer < static_cast<int>(state.players.size())) {
		SetText(g, kTextSelectedPeer, state.players[static_cast<size_t>(selPeer)].username.c_str());
	} else {
		SetText(g, kTextSelectedPeer, "");
	}
	SetText(g, kTextRoomId, state.connected ? state.roomId.c_str() : "");
	SetText(g, kTextTransport, "");
	for (int i = 0; i < kPlayerRows; ++i) {
		if (i < static_cast<int>(state.players.size())) {
			const auto& p = state.players[static_cast<size_t>(i)];
			SetText(g, kTextPlayerRow0 + i, openlr2::arena_skin::PeerRowLabel(p, state, /*hostIcon=*/true).c_str());
		} else {
			SetText(g, kTextPlayerRow0 + i, "");
		}
	}
	SetText(g, kTextLabelGiveHost, "Give host");
	SetText(g, kTextLabelKick, "Kick");
	SetText(g, kTextLabelSend, "Send");
	SetText(g, kTextLabelGraphScore, "Score");
	SetText(g, kTextLabelGraphBp, "BP");
	SetText(g, kTextLabelGraphCombo, "MAX COMBO");
	SetText(g, kTextLabelSfxPick, "Pick");
	SetText(g, kTextLabelSfxPlay, "Play");
	SetText(g, kTextLabelSfxReset, "Reset all SFXs");
	SetText(g, 576, "SFX volume");
	{
		// Item SFX table.
		const auto sfx = openlr2::arena_maniac::ListSfx();
		for (int i = 0; i < kSfxRows; ++i) {
			const int idx = i + gSkinSfxScroll;
			if (idx < static_cast<int>(sfx.size())) {
				const auto& s = sfx[static_cast<size_t>(idx)];
				SetText(g, kTextSfxName0 + i, s.name.c_str());
				SetText(g, kTextSfxPath0 + i, s.customPath.empty() ? "(Default)" : s.customPath.c_str());
			} else {
				SetText(g, kTextSfxName0 + i, "");
				SetText(g, kTextSfxPath0 + i, "");
			}
		}
	}
	const size_t chatN = state.chatLog.size();
	for (int i = 0; i < kChatLines; ++i) {
		const int idx = static_cast<int>(chatN) - kChatLines + i;
		if (idx >= 0 && idx < static_cast<int>(chatN)) {
			SetText(g, kTextChatLine0 + i, state.chatLog[static_cast<size_t>(idx)].c_str());
		} else {
			SetText(g, kTextChatLine0 + i, "");
		}
	}

	// --- lobby / settings / item edit / HUD strings (589, 600..729) ---
	for (int i = 0; i < static_cast<int>(std::size(kCaptions)); ++i) SetText(g, kTextCaption0 + i, kCaptions[i]);
	SetText(g, kTextCollapseCaption, layers.menuCollapsed ? "[+]" : "[-]");
	{
		const bool grace = openlr2::arena::IsLeaveBlocked();
		const bool confirming = SkinOptionFlag(kOptLeaveConfirm);
		SetText(g, kTextLeaveCaption, grace ? "Leave (wait)" : (confirming ? "Confirm?" : "Leave"));
	}
	SetText(g, kTextLobbyStatus, ""); // status chrome is IMAGE (opts 1005-1008), not TEXT 698
	{
		char srv[64];
		int port = g->config.network.arenaPort;
		if (port <= 0 || port > 65535) port = 2222;
		std::snprintf(srv, sizeof(srv), "Listening on :%d", port);
		SetText(g, kTextLanServer, openlr2::arena::IsLanServerRunning() ? srv : "Server stopped");
	}
	SetText(g, kTextRoomItemMode, ""); // status is skin IMAGE (opts 1018 / -1018)
	// Chart filesystem path is not shown (was TEXT 690..693). Lookup still used for missing-chart search.
	for (int i = 0; i < kPathLines; ++i) SetText(g, kTextPathLine0 + i, "");
	// Key bindings: label is skin IMAGE; TEXT is key name only (BUTTON 435 row = op4 + bind scroll).
	for (int i = 0; i < kBindRows; ++i) {
		const int idx = i + gSkinBindScroll;
		if (idx < static_cast<int>(openlr2::arena_keys::BindingCount)) {
			const auto b = static_cast<openlr2::arena_keys::Binding>(idx);
			SetText(g, kTextBind0 + i, openlr2::arena_keys::ToString(openlr2::arena_keys::Get(b)).c_str());
		} else {
			SetText(g, kTextBind0 + i, "");
		}
	}
	if (layers.bindWaiting) {
		std::snprintf(line, sizeof(line), "Binding key for: %s", openlr2::arena_keys::Label(gWaitingBind));
		SetText(g, kTextBindTitle, line);
		if (gAlreadyBound.type != openlr2::arena_keys::DeviceType::None) {
			std::snprintf(
				line,
				sizeof(line),
				"%s is already bound, please select another key",
				openlr2::arena_keys::ToString(gAlreadyBound).c_str()
			);
			SetText(g, kTextBindStatus, line);
		} else {
			SetText(g, kTextBindStatus, "Press any button...");
		}
	} else {
		SetText(g, kTextBindTitle, "");
		SetText(g, kTextBindStatus, "");
	}
	// Item edit rows (BUTTON 450/451 arg = row*4 + field, row + item scroll).
	for (int i = 0; i < kItemRows; ++i) {
		const int idx = i + gSkinItemScroll;
		const bool have = layers.itemEditVisible && idx < static_cast<int>(gItemsTmp.size());
		if (have) {
			const auto& it = gItemsTmp[static_cast<size_t>(idx)];
			std::snprintf(line, sizeof(line), "%s %s", it.icon.c_str(), it.name.c_str());
			SetText(g, kTextItemName0 + i, line);
		} else {
			SetText(g, kTextItemName0 + i, "");
		}
		for (int f = 0; f < 4; ++f) {
			SetText(
				g,
				kTextItemValue0 + i * 4 + f,
				have ? ItemValueLabel(gItemsTmp[static_cast<size_t>(idx)], f).c_str() : ""
			);
		}
	}
	std::snprintf(line, sizeof(line), "%d%%", gThresholdTmp);
	SetText(g, kTextItemThreshold, layers.itemEditVisible ? line : "");
	// HUD.
	SetText(g, kTextHeldIcon, hasHeld ? items[static_cast<size_t>(held.rolledItemId)].icon.c_str() : "Empty");
	{
		int row = 0;
		for (const auto& [key, remMs] : openlr2::arena_maniac::ActiveItems()) {
			if (row >= kEffectRows) break;
			if (key.rolledItemId < 0 || key.rolledItemId >= static_cast<int>(items.size())) continue;
			std::string icon = items[static_cast<size_t>(key.rolledItemId)].icon;
			for (unsigned i = 1; i < key.level; ++i) icon += items[static_cast<size_t>(key.rolledItemId)].icon;
			std::snprintf(line, sizeof(line), "%s (%02d:%02d)", icon.c_str(), remMs / 60000, (remMs / 1000) % 60 + 1);
			SetText(g, kTextEffect0 + row, line);
			++row;
		}
		for (; row < kEffectRows; ++row) SetText(g, kTextEffect0 + row, "");
	}
}

namespace {

/**
 * Arena clock policy: the overlay owns `g->arenaTimer`, independent of scene `timer1`/`timer2`
 * (which restart on every Select→Play→Result). DST timers 0 (scene start) and 1 (start input)
 * are armed on skin load and re-armed each time the overlay goes hidden → visible, so
 * `#DST_*` intro animations replay when the user opens the overlay but NOT on scene changes.
 * Other timer ids stay -1 (scene-only events such as key presses are not mirrored).
 */
void ArmArenaTimer(game* g) {
	SetTimeLapse(0, &g->arenaTimer);
	SetTimeLapse(1, &g->arenaTimer);
}

void TickArenaTimer(game* g, bool overlayVisible) {
	const double now = GetTimeWrap();
	g->arenaTimer.tickTime = now - g->arenaTimer.gameTick;
	g->arenaTimer.gameTick = now;
	if (overlayVisible && !gOverlayWasVisible) ArmArenaTimer(g);
	gOverlayWasVisible = overlayVisible;
}

/**
 * Arena BARGRAPH value source: type 500 = item progress toward the next level (0..1). Unknown types draw nothing
 * (never read scene-only values from the Select list).
 */
bool ArenaBarGraphValue(game* g, int type, float& minV, float& maxV, float& val) {
	(void)g;
	minV = 0.f;
	maxV = 0.f;
	val = 0.f;
	if (type != kBarItemProgress) return false;
	maxV = 1.f;
	val = ItemProgress();
	return true;
}

openlr2::arena_skin::PointerInput SkinPointer() {
	openlr2::arena_skin::PointerInput p;
	p.mx = gUiMx;
	p.my = gUiMy;
	p.mouseL = gUiMouseL;
	p.wheel = gUiWheel;
	// Modals are skin layers (A_ITEMEDIT / A_BIND_WAIT) whose buttons must stay live, so DispatchButtonOp filters
	// ops while a modal is open instead of the pointer being swallowed.
	p.allowed = true;
	return p;
}

/** Wheel over the visible BUTTONs [opMin, opMax] scrolls that skin row list (rows = max op4 / div + 1). */
void WheelSkinRows(game* g, skstruct* sk, Timer* T, int offX, int offY, const openlr2::arena_skin::PointerInput& in, int opMin, int opMax, int div, int total, int& scroll) {
	const int maxArg = openlr2::arena_skin::MaxButtonArg(sk, opMin, opMax);
	if (maxArg < 0) {
		scroll = 0;
		return;
	}
	const int visibleRows = maxArg / div + 1;
	int x0 = 0;
	int y0 = 0;
	int x1 = 0;
	int y1 = 0;
	if (in.allowed && in.wheel != 0 && openlr2::arena_skin::ButtonsBounds(g, sk, T, offX, offY, opMin, opMax, x0, y0, x1, y1)
		&& in.mx >= x0 && in.mx < x1 && in.my >= y0 && in.my < y1) {
		scroll -= in.wheel;
	}
	scroll = openlr2::arena_skin::ClampScroll(scroll, total, visibleRows);
}

void FillAndDrawSkin(game* g, const openlr2::ArenaRoomState& state) {
	if (!gSkinLoaded) return;
	skstruct* sk = &g->arenaSkstruct;
	Timer* T = &g->arenaTimer;
	openlr2::arena_skin::EnsureArenaFonts(sk);
	const bool hudVisible = SkinOptionFlag(kOptHud);
	// Origins before hit-tests so BUTTON Resolve matches drawn positions.
	SyncLayerOrigins();
	// Prefer BUTTON clicks over title-bar drag (Score/BP/MAX live in the graph title strip).
	bool buttonTookPress = false;
	if (gDragTarget == DragTarget::None && !ModalBlocks()) {
		const auto early = openlr2::arena_skin::PollArenaButtons(g, sk, T, 0, 0, SkinPointer());
		if (early.op != 0) {
			DispatchButtonOp(g, early.op, early.arg);
			buttonTookPress = true;
			ConsumeOverlayClick(g);
			// Same-frame selected-tab chrome (BindArenaSkinState already ran with the old tab).
			if (early.op >= 428 && early.op <= 430) {
				const int tab = gGraphTab < 0 ? 0 : (gGraphTab > 2 ? 2 : gGraphTab);
				SetOpt(kOptGraphTabScore, tab == 0);
				SetOpt(kOptGraphTabBp, tab == 1);
				SetOpt(kOptGraphTabCombo, tab == 2);
			}
		}
	}
	if (!buttonTookPress) {
		UpdatePanelDrag(
			gRefsValid && gRefs.menuVisible != nullptr && *gRefs.menuVisible,
			gRefsValid && gRefs.graphVisible != nullptr && *gRefs.graphVisible,
			hudVisible
		);
	}
	SyncLayerOrigins();
	InitDrawingBuffer(&sk->drBuf);
	for (int i = 0; i < 1000; ++i) {
		sk->op[i] = GetOptionFlag_dst(g, i) ? 1 : 0;
	}
	const auto visible = [g](const DSTstruct& dst) {
		return GetOptionFlag_dst(g, dst.opt1) && GetOptionFlag_dst(g, dst.opt2) && GetOptionFlag_dst(g, dst.opt3);
	};
	// IMAGE
	for (int i = 0; i < sk->image.srcSize; i++) {
		if (visible(sk->image.dst[i])) {
			const int before = sk->drBuf.count;
			AddDrawingBuffer_Image2(&sk->drBuf, &sk->image.src[i], &sk->image.dst[i], T);
			BumpLastDraw(sk, sk->image.dst[i], before);
		}
	}
	// BUTTON (draw only; clicks are hit-tested in FillAndDrawSkin via PollArenaButtons)
	for (int i = 0; i < sk->otherObject[1].srcSize; i++) {
		if (visible(sk->otherObject[1].dst[i])) {
			const int before = sk->drBuf.count;
			AddDrawingBuffer_Image(&sk->drBuf, &sk->otherObject[1].src[i], &sk->otherObject[1].dst[i], T);
			BumpLastDraw(sk, sk->otherObject[1].dst[i], before);
		}
	}
	// SLIDER (visual only; no scene SetObjectValue_Slider mouse binding)
	for (int i = 0; i < sk->otherObject[2].srcSize; i++) {
		if (visible(sk->otherObject[2].dst[i])) {
			const int before = sk->drBuf.count;
			AddDrawingBuffer_Slider(&sk->drBuf, &sk->otherObject[2].src[i], &sk->otherObject[2].dst[i], T);
			BumpLastDraw(sk, sk->otherObject[2].dst[i], before);
		}
	}
	// BARGRAPH
	for (int i = 0; i < sk->otherObject[5].srcSize; i++) {
		if (!visible(sk->otherObject[5].dst[i])) continue;
		float minV = 0.f;
		float maxV = 0.f;
		float val = 0.f;
		if (!ArenaBarGraphValue(g, sk->otherObject[5].src[i].op1, minV, maxV, val)) continue;
		if (val > maxV) val = maxV;
		if (val > minV) {
			const int before = sk->drBuf.count;
			AddDrawingBuffer_BarGraph(&sk->drBuf, &sk->otherObject[5].src[i], &sk->otherObject[5].dst[i], T, minV, maxV, val);
			BumpLastDraw(sk, sk->otherObject[5].dst[i], before);
		}
	}
	// NUMBER
	for (int i = 0; i < sk->otherObject[6].srcSize; i++) {
		if (visible(sk->otherObject[6].dst[i])) {
			const int before = sk->drBuf.count;
			AddDrawingBuffer_Numbers(
				&sk->drBuf,
				&sk->otherObject[6].src[i],
				&sk->otherObject[6].dst[i],
				T,
				static_cast<int>(SetObjectValue_Num(g, sk->otherObject[6].src[i].op1)),
				0,
				0
			);
			BumpLastDraw(sk, sk->otherObject[6].dst[i], before);
		}
	}
	// TEXT
	for (int i = 0; i < sk->otherObject[0].srcSize; i++) {
		if (visible(sk->otherObject[0].dst[i])) {
			const int before = sk->drBuf.count;
			AddDrawingBuffer_Text(&sk->drBuf, &sk->otherObject[0].src[i], &sk->otherObject[0].dst[i], T);
			BumpLastDraw(sk, sk->otherObject[0].dst[i], before);
		}
	}
	// Layer offsets are already baked into the buffer / ResolveIn; LRDraw off = 0.
	constexpr int offX = 0;
	constexpr int offY = 0;
	for (int i = 0; i < sk->drBuf.count; i++) {
		LRDraw(&sk->drBuf, &g->txtStruct, &g->sSelect, sk, i, offX, offY);
	}
	const bool dragging = gDragTarget != DragTarget::None;
	const bool itemEdit = gItemSettingsOpen;
	// While dragging the title bar, skip clicks so focus/buttons do not steal the gesture.
	// Item-edit owns the menu body: do not let TEXTINPUT / lists under the same rect steal presses.
	openlr2::arena_skin::HandleClicks(
		g, sk, T, offX, offY, gUiMx, gUiMy, gUiMouseL, !ModalBlocks() && !dragging && !itemEdit
	);
	openlr2::arena_skin::PointerInput ptr = SkinPointer();
	if (itemEdit) ptr.allowed = false; // mute playerlist/chatlog/graph pointer while modal is up
	openlr2::arena_skin::UpdatePlayerLists(g, sk, T, offX, offY, ptr, state);
	openlr2::arena_skin::UpdateChatLogs(g, sk, T, offX, offY, ptr, state);
	openlr2::arena_skin::UpdateGraphs(g, sk, T, offX, offY, ptr, state);
	if (!itemEdit) {
		WheelSkinRows(g, sk, T, offX, offY, ptr, 435, 435, 1, static_cast<int>(openlr2::arena_keys::BindingCount), gSkinBindScroll);
		WheelSkinRows(g, sk, T, offX, offY, ptr, 436, 437, 1, static_cast<int>(openlr2::arena_maniac::ListSfx().size()), gSkinSfxScroll);
	}
	// Item-edit wheel still uses a fresh pointer (lists muted above).
	{
		openlr2::arena_skin::PointerInput wheelPtr = SkinPointer();
		WheelSkinRows(g, sk, T, offX, offY, wheelPtr, 450, 451, 4, static_cast<int>(gItemsTmp.size()), gSkinItemScroll);
	}
	// BUTTON press already handled above (before drag); hold/release do not re-fire.
	(void)dragging;
}

/** Second skin pass: PLAYERLIST + CHATLOG + GRAPH + TEXTINPUT objects drawn above the plain skin objects. */
void DrawSkinTextInputs(game* g, const openlr2::ArenaRoomState& state, const openlr2::arena_skin::TextBuffers& textBufs) {
	if (!gSkinLoaded) return;
	openlr2::arena_skin::DrawPlayerLists(
		g, &g->arenaSkstruct, &g->arenaTimer, 0, 0, SkinPointer(), state
	);
	openlr2::arena_skin::DrawChatLogs(
		g, &g->arenaSkstruct, &g->arenaTimer, 0, 0, SkinPointer(), state
	);
	openlr2::arena_skin::DrawGraphs(
		g, &g->arenaSkstruct, &g->arenaTimer, 0, 0, SkinPointer(), state
	);
	openlr2::arena_skin::DrawTextInputs(
		g, &g->arenaSkstruct, &g->arenaTimer, 0, 0, textBufs
	);
}

void DrawToasts() {
	const int now = static_cast<int>(GetNowCount());
	while (!gToasts.empty() && gToasts.front().expireMs <= now) gToasts.pop_front();
	int ty = 8;
	for (const auto& t : gToasts) {
		int col = GetColor(200, 200, 220);
		if (t.kind == 1) col = GetColor(120, 220, 140);
		else if (t.kind == 2) col = GetColor(230, 200, 80);
		else if (t.kind == 3) col = GetColor(240, 100, 100);
		const bool titled = !t.title.empty();
		const int boxH = titled ? 46 : 28;
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 200);
		DrawBox(20, ty, 20 + 640, ty + boxH, GetColor(10, 10, 16), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
		if (titled) {
			DrawString(28, ty + 5, t.title.c_str(), col);
			DrawString(28, ty + 25, t.message.c_str(), GetColor(220, 220, 230));
		} else {
			DrawString(28, ty + 6, t.message.c_str(), col);
		}
		ty += boxH + 4;
	}
}

void CaptureItemDefaultsOnce() {
	if (gItemDefaultsCaptured) return;
	gItemsDefault = openlr2::arena_maniac::Items();
	gThresholdDefault = static_cast<int>(openlr2::arena_maniac::ThresholdMult() * 100.f);
	if (gThresholdDefault < 1) gThresholdDefault = 10;
	gItemDefaultsCaptured = true;
}

void OpenItemSettings() {
	CaptureItemDefaultsOnce();
	gItemsTmp = openlr2::arena_maniac::Items();
	gThresholdTmp = static_cast<int>(openlr2::arena_maniac::ThresholdMult() * 100.f);
	if (gThresholdTmp < 1) gThresholdTmp = 10;
	gItemSettingsOpen = true;
	gSkinItemScroll = 0;
	gFocus = FocusField::None;
}

/** Item edit actions for skin BUTTON 425 / 426 / 427. */
void SaveItemSettings(game* g) {
	const bool allZero = std::all_of(gItemsTmp.begin(), gItemsTmp.end(), [](const auto& it) {
		return it.weight == 0;
	});
	if (allZero) {
		PushToast(3, "Item weights must not be all zeroes!");
		return;
	}
	openlr2::arena_maniac::Items() = gItemsTmp;
	openlr2::arena_maniac::ThresholdMult() = static_cast<float>(gThresholdTmp) / 100.f;
	openlr2::arena_maniac::UpdateItemWeights();
	openlr2::arena_maniac::SendItemSettings(g);
	gItemSettingsOpen = false;
}

void CancelItemSettings() {
	gItemsTmp = openlr2::arena_maniac::Items();
	gThresholdTmp = static_cast<int>(openlr2::arena_maniac::ThresholdMult() * 100.f);
	gItemSettingsOpen = false;
}

void ResetItemSettingsTmp() {
	CaptureItemDefaultsOnce();
	gItemsTmp = gItemsDefault;
	gThresholdTmp = gThresholdDefault;
}

/** Pull host-pushed item settings into the edit copy (skin item edit layer). */
void SyncItemSettingsTmp() {
	// While the modal is open, keep the local edit buffer. A remote/settings echo must not
	// wipe mid-click increments (looks like +/- "sometimes does nothing").
	if (gItemSettingsOpen) {
		if (gItemsTmp.empty()) gItemsTmp = openlr2::arena_maniac::Items();
		return;
	}
	if (openlr2::arena_maniac::SettingsRemoteUpdated()) {
		gItemsTmp = openlr2::arena_maniac::Items();
		gThresholdTmp = static_cast<int>(openlr2::arena_maniac::ThresholdMult() * 100.f);
		openlr2::arena_maniac::SettingsRemoteUpdated() = false;
	}
	if (gItemsTmp.empty()) gItemsTmp = openlr2::arena_maniac::Items();
}

void CancelKeyBind() {
	gWaitingBind = openlr2::arena_keys::Binding::Count;
	gAlreadyBound = {};
	gWaitingForKeyBind = false;
}

/** Key-bind capture step (skin A_BIND_WAIT layer): bind the first new press; Esc cancels. */
void PollKeyBindCapture(game* g) {
	const auto pressed = openlr2::arena_keys::PollNewPress(g);
	if (pressed.type != openlr2::arena_keys::DeviceType::None) {
		if (!openlr2::arena_keys::Bind(gWaitingBind, pressed)) {
			gAlreadyBound = pressed;
		} else {
			openlr2::arena_keys::Save();
			CancelKeyBind();
			PushToast(1, "Key binding saved");
			return;
		}
	}
	if (g->KeyInput.inputID[KEY_INPUT_ESCAPE] == 1) CancelKeyBind();
}

/**
 * Thin fallback, drawn only when the Arena skin failed to load (sticky `gSkinLoadFailed`): Connect / Leave and
 * nothing else. The skin is the product UI; settings, graph, HUD and LAN are intentionally not duplicated here.
 */
void DrawSkinFallback(game* g, const openlr2::ArenaRoomState& state, bool& menuVisible, char* roomIdInput) {
	if (!menuVisible) return;
	constexpr int x = 40;
	constexpr int y = 40;
	constexpr int w = 440;
	constexpr int h = 170;
	const int mx = gUiMx;
	const int my = gUiMy;
	const int mouseL = gUiMouseL;
	DrawPanel(x, y, w, h, 220);
	DrawLabel(x + 12, y + 10, "OpenLR2 Arena (skin failed to load)");
	if (DrawButton(x + w - 28, y + 8, 20, 20, "X", mx, my, mouseL)) menuVisible = false;
	if (state.connected) {
		DrawLabel(x + 16, y + 44, "Connected", GetColor(120, 220, 140));
		const bool grace = openlr2::arena::IsLeaveBlocked();
		const bool confirming = !grace && static_cast<int>(GetNowCount()) < gLeaveConfirmUntilMs;
		const char* label = grace ? "Leave (wait)" : (confirming ? "Confirm?" : "Leave");
		if (DrawButtonEx(x + 16, y + 72, 120, 24, label, mx, my, mouseL, !grace)) RequestLeave(g, state);
	} else {
		DrawLabel(x + 16, y + 40, "Not connected", GetColor(255, 120, 120));
		if (gFocus != FocusField::RoomId && gFocus != FocusField::LanUser) gFocus = FocusField::LanUser;

		const auto drawField = [&](int fy, FocusField field, const char* text, const char* hint) {
			const bool focused = gFocus == field;
			if (mouseL == 1 && Hit(x + 16, fy, 280, 24, mx, my)) gFocus = field;
			DrawBox(x + 16, fy, x + 296, fy + 24, focused ? GetColor(30, 50, 70) : GetColor(15, 15, 22), TRUE);
			DrawBox(x + 16, fy, x + 296, fy + 24, GetColor(100, 100, 120), FALSE);
			char buf[160];
			std::snprintf(buf, sizeof(buf), "%s%s", text, focused ? "_" : "");
			if (buf[0] == '\0') DrawString(x + 22, fy + 6, hint, GetColor(110, 110, 130));
			else DrawString(x + 22, fy + 6, buf, GetColor(230, 230, 230));
		};
		char* const lanUserInput = openlr2::arena::LanUserInputBuf();
		drawField(y + 64, FocusField::LanUser, lanUserInput, "Username");
		drawField(y + 94, FocusField::RoomId, roomIdInput, "Room code (optional with local server)");

		const bool localServer = openlr2::arena::IsLanServerRunning();
		const bool canConnect = lanUserInput[0] != '\0' && (localServer || roomIdInput[0] != '\0');
		const bool enter = (gFocus == FocusField::RoomId || gFocus == FocusField::LanUser)
			&& g->KeyInput.inputID[KEY_INPUT_RETURN] == 1;
		if ((DrawButtonEx(x + 304, y + 94, 110, 24, "Connect", mx, my, mouseL, canConnect) || (enter && canConnect))) {
			openlr2::arena::Connect(g, lanUserInput, roomIdInput);
			ConsumeOverlayClick(g);
		}
		if (DrawButtonEx(x + 16, y + 128, 140, 24, localServer ? "Stop Server" : "Start Server", mx, my, mouseL, true)) {
			if (localServer) openlr2::arena::StopLanServer(g);
			else openlr2::arena::StartLanServer(g);
			ConsumeOverlayClick(g);
		}
	}
}

/**
 * Match the failed-skin fallback: when Lobby shows the disconnected join form, keep a field focused so typing
 * works without an extra click (skin otherwise leaves FocusField::None and PumpTextInput discards CharBuf).
 */
void EnsureLobbyJoinFocus(const openlr2::ArenaRoomState& state) {
	if (gMenuCollapsed || gMainTab != 0 || ModalBlocks()) return;
	if (state.connected) {
		if (gFocus == FocusField::RoomId || gFocus == FocusField::LanUser) {
			gFocus = FocusField::None;
		}
		return;
	}
	if (gFocus != FocusField::LanUser && gFocus != FocusField::RoomId) gFocus = FocusField::LanUser;
}

/**
 * Single text-input path (skin + failed-skin fallback): drain DxLib's char queue into the focused buffer, then
 * apply Enter for skin-owned fields (kind 0/2 = Connect, 3 = Send chat). The fallback panel handles
 * its own Enter.
 */
void PumpTextAndCommit(game* g, const openlr2::ArenaRoomState& state, const openlr2::arena_skin::TextBuffers& bufs, bool active) {
	const bool sendButton = gSkinSendRequested; // skin BUTTON 417
	gSkinSendRequested = false;
	if (!active || ModalBlocks()) return;
	if (sendButton && state.connected && bufs.chat[0] != '\0') {
		openlr2::arena_backend::Active().SendChat(g, bufs.chat);
		bufs.chat[0] = '\0';
		gChatStickBottom = true;
		openlr2::arena_skin::ChatStickToBottom();
	}
	const auto res = openlr2::arena_skin::PumpTextInput(g, &g->arenaSkstruct, bufs);
	switch (res.committedKind) {
	case static_cast<int>(openlr2::arena_skin::TextKind::RoomId):
	case static_cast<int>(openlr2::arena_skin::TextKind::LanUser):
		if (!state.connected && bufs.lanUser[0] != '\0') {
			openlr2::arena::Connect(g, bufs.lanUser, bufs.roomId);
			ConsumeOverlayClick(g);
		}
		break;
	case static_cast<int>(openlr2::arena_skin::TextKind::Chat):
		if (state.connected && bufs.chat[0] != '\0') {
			openlr2::arena_backend::Active().SendChat(g, bufs.chat);
			bufs.chat[0] = '\0';
			gChatStickBottom = true;
			openlr2::arena_skin::ChatStickToBottom();
		}
		break;
	default: break;
	}
}

} // namespace

bool InitHost(game* g) {
	gHostReady = false;
	gSkinLoaded = false;
	gSkinLoadFailed = false;
	gOverlayWasVisible = false;
	if (g == nullptr) return false;
	g->arenaTimer = Timer{};
	InitTimer(&g->arenaTimer);
	ResetArenaSkstructFields(&g->arenaSkstruct, g);
	if (AllocDrawingBuffer(&g->arenaSkstruct.drBuf) == -1) return false;
	InitSkin(&g->arenaSkstruct, 0, 0);
	gHostReady = true;
	gPosLoaded = false;
	return true;
}

void ShutdownHost(game* g) {
	if (g != nullptr && gHostReady) {
		ClearSkinGraph(&g->arenaSkstruct);
	}
	openlr2::arena_skin::ReleaseCjkFallbackFonts();
	gSkinLoaded = false;
	gSkinLoadFailed = false;
	gOverlayWasVisible = false;
	gHostReady = false;
	gToasts.clear();
	openlr2::arena_skin::ResetRuntime();
	gWaitingForKeyBind = false;
	gItemSettingsOpen = false;
}

bool LoadSkin(game* g) {
	if (!gHostReady || g == nullptr) return false;
	if (gSkinLoaded) return true;
	// Hard failure is sticky: no per-frame reload, no toast spam. Retry needs InitHost/ShutdownHost.
	if (gSkinLoadFailed) return false;
	CSTR path = g->config.skin.skinFilePath[SKINTYPE_ARENA];
	if (path.body == nullptr || path.body[0] == '\0') {
		path.assign("LR2files/Theme/OpenLR2/Arena/openlr2-arena.lr2skin");
		g->config.skin.skinFilePath[SKINTYPE_ARENA].assign(&path);
	}
	ClearSkinGraph(&g->arenaSkstruct);
	ResetArenaSkstructFields(&g->arenaSkstruct, g);
	openlr2::arena_skin::ResetRuntime();
	(void)LoadScene(&g->arenaSkstruct, path, 0, 0);
	// Select/other LoadSceneG calls InitFontToHandle and wipes these handles; snapshot + EnsureArenaFonts recover.
	openlr2::arena_skin::SnapshotArenaFontSpecs(&g->arenaSkstruct);
	openlr2::arena_skin::AttachCjkFallbackFonts(&g->arenaSkstruct);
	const skstruct& sk = g->arenaSkstruct;
	bool any = sk.image.srcSize > 0;
	// 0..6 text/button/slider/onmouse/BGA/bargraph/number, 8 arena textinput, 9 arena playerlist, 10 arena chatlog, 11 arena graph (7 = mask is not drawn here).
	for (int i = 0; i < 8 && !any; ++i) any = i != 7 && sk.otherObject[i].srcSize > 0;
	if (!any) {
		any = sk.arenaTextInput.srcSize > 0 || sk.arenaPlayerList.srcSize > 0
			|| sk.arenaChatLog.srcSize > 0 || sk.arenaGraph.srcSize > 0;
	}
	// Stub skins (IMAGE-only / no Arena BUTTON 410+ or TEXTINPUT) count as load failure so
	// DrawSkinFallback Join/Leave chrome still appears after builtin chrome retirement.
	bool hasArenaControls = sk.arenaTextInput.srcSize > 0;
	if (!hasArenaControls) {
		const SkinObject& buttons = sk.otherObject[1];
		for (int i = 0; i < buttons.srcSize; ++i) {
			const int op = buttons.src[i].op1;
			if (op >= 410 && op <= 453) {
				hasArenaControls = true;
				break;
			}
		}
	}
	gSkinLoaded = any && hasArenaControls;
	if (!gSkinLoaded) {
		gSkinLoadFailed = true;
		PushToast(3, "Failed to load Arena skin (Join/Leave fallback only)");
	} else {
		ArmArenaTimer(g);
	}
	return gSkinLoaded;
}

bool ReloadSkin(game* g) {
	if (!gHostReady || g == nullptr) return false;
	// Explicit user action (Skinselect pick): clear sticky failure / loaded state and retry.
	gSkinLoadFailed = false;
	gSkinLoaded = false;
	return LoadSkin(g);
}

bool IsHostReady() { return gHostReady; }
bool IsSkinLoaded() { return gSkinLoaded; }
bool IsSkinLoadFailed() { return gSkinLoadFailed; }

void PushToast(int kind, const char* message) {
	PushToast(kind, nullptr, message);
}

void PushToast(int kind, const char* title, const char* message) {
	if (message == nullptr || message[0] == '\0') return;
	ToastEntry e;
	if (title != nullptr) e.title = title;
	e.kind = kind;
	e.message = message;
	e.expireMs = static_cast<int>(GetNowCount()) + 3000;
	gToasts.push_back(std::move(e));
	while (gToasts.size() > 8) gToasts.pop_front();
}

bool IsWaitingForKeyBind() { return gWaitingForKeyBind; }
bool IsModalOpen() { return gWaitingForKeyBind || gItemSettingsOpen; }

void DispatchButtonOp(game* g, int op, int arg) {
	if (g == nullptr || !gRefsValid || !openlr2::arena_skin::IsArenaButtonOp(op)) return;
	const openlr2::ArenaRoomState& state = openlr2::arena::State(g);
	const bool selfHost = state.connected && state.selfPlayerId != 0 && state.selfPlayerId == state.hostId;
	// Modal layers own the pointer: only their own ops act while they are open.
	if (gWaitingForKeyBind && op != 435) return;
	if (gItemSettingsOpen) {
		const bool itemOp = (op >= 425 && op <= 427) || (op >= 450 && op <= 453);
		const bool closeMenu = (op == 440); // titlebar X → hide menu → CancelItemSettings on next Frame
		if (!itemOp && !closeMenu) return;
	}
	switch (op) {
	case 410: // legacy Join alias
	case 414: // Connect (Username + optional/required room code)
		if (!state.connected && gRefs.lanUser[0] != '\0') {
			openlr2::arena::Connect(g, gRefs.lanUser, gRefs.roomId);
			ConsumeOverlayClick(g);
		}
		break;
	case 411: RequestLeave(g, state); break;
	case 412: // legacy transport toggles: no-op (LAN only)
	case 413: break;
	case 415: if (!openlr2::arena::IsLanServerRunning()) openlr2::arena::StartLanServer(g); break;
	case 416: if (openlr2::arena::IsLanServerRunning()) openlr2::arena::StopLanServer(g); break;
	case 417: gSkinSendRequested = true; break; // consumed by PumpTextAndCommit
	case 418: gMainTab = 0; break;
	case 419: gMainTab = 1; break;
	case 420: gLobbyTab = 0; break;
	case 421: gLobbyTab = 1; break;
	case 422:
	case 423: {
		int peerId = 0;
		if (!openlr2::arena_skin::ResolveHostActionTarget(state, peerId)) break;
		if (op == 422) openlr2::arena_backend::Active().SetHost(g, peerId);
		else openlr2::arena_backend::Active().KickUser(g, peerId);
		break;
	}
	case 424: if (selfHost) OpenItemSettings(); break;
	case 425: if (gItemSettingsOpen) SaveItemSettings(g); break;
	case 426: if (gItemSettingsOpen) CancelItemSettings(); break;
	case 427: if (gItemSettingsOpen) ResetItemSettingsTmp(); break;
	case 428:
	case 429:
	case 430: gGraphTab = op - 428; break;
	case 431:
		*gRefs.muteGameInputs = !*gRefs.muteGameInputs;
		openlr2::arena_gui::SaveMuteGameInputs(*gRefs.muteGameInputs);
		break;
	case 432:
		*gRefs.automaticGraph = !*gRefs.automaticGraph;
		openlr2::arena_gui::SaveAutomaticGraph(*gRefs.automaticGraph);
		break;
	case 433:
		*gRefs.randomFlip = !*gRefs.randomFlip;
		openlr2::arena::SetRandomFlipEnabled(*gRefs.randomFlip);
		openlr2::arena_gui::SaveRandomFlip(*gRefs.randomFlip);
		break;
	case 434: if (selfHost) *gRefs.itemModeEnabled = !*gRefs.itemModeEnabled; break;
	case 435: { // Bind key capture (row + bind scroll); while capturing, any 435 cancels
		if (gWaitingForKeyBind) {
			CancelKeyBind();
			break;
		}
		const int idx = arg + gSkinBindScroll;
		if (idx >= 0 && idx < static_cast<int>(openlr2::arena_keys::BindingCount)) {
			StartKeyBind(static_cast<openlr2::arena_keys::Binding>(idx));
		}
		break;
	}
	case 436:
	case 437: {
		const auto slots = openlr2::arena_maniac::ListSfx();
		const int idx = arg + gSkinSfxScroll;
		if (idx < 0 || idx >= static_cast<int>(slots.size())) break;
		const std::string id = slots[static_cast<size_t>(idx)].id;
		if (op == 436) SfxPickRow(id);
		else openlr2::arena_maniac::PlaySfx(id.c_str());
		break;
	}
	case 438: SfxResetAll(); break;
	case 439: ToggleMenuCollapsed(); break;
	case 440: *gRefs.menuVisible = false; break;
	case 441: *gRefs.graphVisible = false; break;
	case 442: { // Use held item
		const auto& held = openlr2::arena_maniac::HeldItem();
		if (held.rolledItemId >= 0 && held.rolledItemId < static_cast<int>(openlr2::arena_maniac::Items().size())) {
			(void)openlr2::arena_maniac::UseItem(g);
		}
		break;
	}
	case 450:
	case 451: { // Item edit value -/+ : arg = row * 4 + field (lv1, lv2, lv3, weight), row + item scroll
		if (!gItemSettingsOpen) break;
		const int idx = arg / 4 + gSkinItemScroll;
		if (idx < 0 || idx >= static_cast<int>(gItemsTmp.size())) break;
		StepItemField(gItemsTmp[static_cast<size_t>(idx)], arg % 4, op == 450 ? -1 : 1);
		break;
	}
	case 452:
	case 453: // Item edit threshold -/+ 1 (1..100)
		if (gItemSettingsOpen) gThresholdTmp = std::clamp(gThresholdTmp + (op == 452 ? -1 : 1), 1, 100);
		break;
	case 454:
	case 455: { // Item SFX volume -/+ 5% (0..100), persisted
		const int v = std::clamp(openlr2::arena_maniac::SfxVolume() + (op == 454 ? -5 : 5), 0, 100);
		openlr2::arena_maniac::SetSfxVolume(v);
		openlr2::arena_gui::SaveItemSfxVolume(v);
		break;
	}
	default: break;
	}
}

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
) {
	if (!gHostReady || g == nullptr) return;
	gRefs.menuVisible = &menuVisible;
	gRefs.graphVisible = &graphVisible;
	gRefs.muteGameInputs = &muteGameInputs;
	gRefs.itemModeEnabled = &itemModeEnabled;
	gRefs.automaticGraph = &automaticGraph;
	gRefs.randomFlip = &randomFlip;
	gRefs.roomId = roomIdInput;
	gRefs.lanHost = lanHostInput;
	gRefs.lanUser = lanUserInput;
	gRefsValid = true;
	EnsurePosLoaded();
	if (!state.connected) gLeaveConfirmUntilMs = 0;
	if (!menuVisible && gWaitingForKeyBind) CancelKeyBind();
	// The item edit modal is a skin layer, so it cannot stay open with the whole overlay hidden.
	if (gItemSettingsOpen && !menuVisible && !graphVisible) CancelItemSettings();
	if (gItemSettingsOpen) SyncItemSettingsTmp();
	TickArenaTimer(g, menuVisible || graphVisible);
	// Flags/numbers/text are bound every frame (even when hidden) so skins that read them elsewhere
	// never see stale connection/layer state.
	openlr2::arena_skin::SyncSelection(state);
	{
		ArenaSkinLayerFlags layers;
		layers.menuVisible = menuVisible;
		layers.menuCollapsed = gMenuCollapsed;
		layers.mainTab = gMainTab;
		layers.lobbyTab = gLobbyTab;
		layers.graphVisible = graphVisible;
		layers.hudVisible = graphVisible && state.connected && openlr2::arena_maniac::IsItemModeEnabled();
		layers.itemEditVisible = gItemSettingsOpen;
		layers.bindWaiting = gWaitingForKeyBind;
		layers.muteGameInputs = muteGameInputs;
		layers.automaticGraph = automaticGraph;
		layers.randomFlip = randomFlip;
		layers.itemModeEnabled = itemModeEnabled;
		BindArenaSkinState(g, state, layers);
	}
	openlr2::arena_skin::UpdateIme(
		(menuVisible || graphVisible) && !ModalBlocks() && openlr2::arena_skin::KindWantsIme(openlr2::arena_skin::KindFromFocus(gFocus))
	);
	if (!menuVisible && !graphVisible && gToasts.empty() && !gItemSettingsOpen && !gWaitingForKeyBind) return;

	EnsurePosLoaded();
	// One pointer sample per frame, shared by skin objects and the failed-skin fallback.
	SampleOverlayPointer();
	openlr2::arena_skin::TextBuffers textBufs;
	textBufs.roomId = roomIdInput;
	textBufs.roomCap = roomIdCap;
	textBufs.lanHost = lanHostInput;
	textBufs.lanHostCap = lanHostCap;
	textBufs.lanUser = lanUserInput;
	textBufs.lanUserCap = lanUserCap;
	textBufs.chat = chatInput;
	textBufs.chatCap = chatCap;
	if (menuVisible || graphVisible) {
		FillAndDrawSkin(g, state);
	}
	// Key-bind capture (A_BIND_WAIT layer), text input, then toasts. The skin is the product UI; only a failed
	// skin load falls back to the thin Join / Leave panel.
	if (gWaitingForKeyBind) PollKeyBindCapture(g);
	if (menuVisible && !gSkinLoadFailed) EnsureLobbyJoinFocus(state);
	if (menuVisible || graphVisible) DrawSkinTextInputs(g, state, textBufs);
	if (gSkinLoadFailed) DrawSkinFallback(g, state, menuVisible, roomIdInput);
	PumpTextAndCommit(g, state, textBufs, menuVisible || graphVisible);
	DrawToasts();
}

} // namespace openlr2::arena_overlay
