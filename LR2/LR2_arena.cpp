#include "LR2_arena.h"

#include "arena_backend.h"
#include "arena_overlay.h"
#include "arena_gui_util.h"
#include "arena_keys.h"
#include "arena_maniac.h"
#include "En_timer.h"
#include "LR2_customir.h"
#include "LR2_songmanage.h"
#include "structure.h"

#include <DxLib.h>
#include <sqlite3.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

// cstring: MutePlayButtons memset keyboard+MIDI inputID

namespace openlr2::arena {
namespace {

game* gGame{};
bool menuVisible{};
bool graphVisible{}; // showGraph default false
bool automaticGraph{true}; // automaticGraph default true
bool itemModeEnabled{};
/** When true, Insert menu blocks ReactInput / play buttons (default ON). */
bool muteGameInputs{true};
bool randomFlip{}; // random_flip
char roomIdInput[64]{};
char lanHostInput[128]{}; // LAN host buffer
char lanUserInput[128]{}; // LAN username buffer
char chatInput[257]{}; // 256 chars + NUL (UTF-8)
openlr2::ArenaRoomState cached{};
int forcedSeed{};
bool hasForcedSeed{};
bool matchFinished{};
bool matchInProgress{}; // chart selected this round (cancel only from in-play return)
std::string lastArmedChartHash{};
int lastArmedRandomSeed{};
std::string lastMissingCheckHash{};
int lastMissingCheckSeed{};
/** Last room chart hash we finished handling for guest select search (hit or miss). */
std::string lastGuestSearchHash{};
int lastGuestSearchSeed{};
/** Hash waiting for song-select (`procSelecter == 2`) to arm searchType=3. */
std::string pendingGuestSearchHash{};
sqlite3* songDb{};
int prevMouseDispFlag{-1};
std::size_t lastToastChatCount{};
int prevProcSelecter{-1};
bool wasConnected{};
int cachedChartMaxEx{}; // chart max EX
/** GetNowCount() deadline — Leave() is a no-op until this time (join grace). */
int leaveBlockedUntilMs{};
constexpr int kLeaveGraceAfterJoinMs = 5000;

void ArmLeaveGrace() {
	leaveBlockedUntilMs = static_cast<int>(GetNowCount()) + kLeaveGraceAfterJoinMs;
}
int lastOjamaTickMs{-1};

void RefreshState(game* g) {
	if (g == nullptr) {
		cached = {};
		return;
	}
	// PollState drains one-shot queues into `out`. Preserve any undrained
	// local pending so a second poll in the same frame (e.g. BestOpponentEx)
	// cannot drop Item / ItemSettings before DrainPendingItems.
	auto keepItems = cached.pendingItems;
	const bool keepSettings = cached.itemSettings.updated;
	const auto keepSettingsBody = cached.itemSettings;
	openlr2::arena_backend::Active().PollState(g, cached);
	if (!keepItems.empty()) {
		cached.pendingItems.insert(
			cached.pendingItems.end(), keepItems.begin(), keepItems.end()
		);
	}
	if (keepSettings && !cached.itemSettings.updated) {
		cached.itemSettings = keepSettingsBody;
		cached.itemSettings.updated = true;
	}
}

std::string JoinTitleSubtitle(const char* title, const char* subtitle) {
	std::string out = title && title[0] != '\0' ? title : "";
	if (subtitle != nullptr && subtitle[0] != '\0') {
		if (!out.empty()) out.push_back(' ');
		out += subtitle;
	}
	return out;
}

openlr2::ArenaPeerScore SnapshotScore(game* g) {
	openlr2::ArenaPeerScore s{};
	if (g == nullptr) return s;
	const auto& p = g->gameplay.player[PLAYER_1];
	// judgecount: 0 unknown, 1 poor, 2 bad, 3 good, 4 great, 5 pgreat
	s.poor = p.judgecount[1];
	s.bad = p.judgecount[2];
	s.good = p.judgecount[3];
	s.great = p.judgecount[4];
	s.pgreat = p.judgecount[5];
	s.maxCombo = p.max_combo;
	s.score = p.score;
	s.currentNotes = p.note_current;
	return s;
}

} // namespace

std::string FormatChartDisplayArtist(game* g) {
	// artist + " " + subartist.
	if (g == nullptr) return {};
	std::string artist;
	std::string sub;
	if (g->sSelect.metaSelected.artist.body && g->sSelect.metaSelected.artist.body[0] != '\0') {
		artist = g->sSelect.metaSelected.artist.body;
	}
	if (g->sSelect.metaSelected.subartist.body && g->sSelect.metaSelected.subartist.body[0] != '\0') {
		sub = g->sSelect.metaSelected.subartist.body;
	}
	if (artist.empty() && g->sSelect.cur_song >= 0) {
		const CSTR& a = g->sSelect.bmsList[g->sSelect.cur_song].artist;
		if (a.body && a.body[0] != '\0') artist = a.body;
		const CSTR& s = g->sSelect.bmsList[g->sSelect.cur_song].subartist;
		if (s.body && s.body[0] != '\0') sub = s.body;
	}
	if (artist.empty()) return sub;
	if (sub.empty()) return artist;
	return artist + " " + sub;
}

std::string LookupChartRelativePath(game* g, const std::string& hash) {
	// folder\file relative to LR2 root when possible.
	if (hash.empty() || g == nullptr) return {};
	CSTR path{};
	if (songDb != nullptr) {
		SONGDATA song{};
		if (GetSongData(hash.c_str(), &song, songDb, &g->sSelect) == 1) {
			if (song.filepath.body && song.filepath.body[0] != '\0') {
				path = song.filepath;
			}
		}
	}
	if ((!path.body || path.body[0] == '\0') && g->sSelect.bmsList != nullptr) {
		for (int i = 0; i < g->sSelect.bmsListCount; ++i) {
			const CSTR& h = g->sSelect.bmsList[i].hash;
			if (h.body && hash == h.body) {
				path = g->sSelect.bmsList[i].filepath;
				break;
			}
		}
	}
	if (!path.body || path.body[0] == '\0') return {};
	std::string full = path.body;
	// Prefer folder\filename when both are available (AX u8string relative).
	for (int i = 0; i < g->sSelect.bmsListCount; ++i) {
		const CSTR& h = g->sSelect.bmsList[i].hash;
		if (!(h.body && hash == h.body)) continue;
		const CSTR& folder = g->sSelect.bmsList[i].folder;
		if (folder.body && folder.body[0] != '\0') {
			const char* slash = std::strrchr(full.c_str(), '\\');
			const char* slash2 = std::strrchr(full.c_str(), '/');
			const char* base = slash;
			if (slash2 != nullptr && (base == nullptr || slash2 > base)) base = slash2;
			if (base != nullptr && base[1] != '\0') {
				return std::string(folder.body) + "\\" + (base + 1);
			}
		}
		break;
	}
	return full;
}

std::string FormatChartDisplayTitle(game* g) {
	if (g == nullptr) return {};
	if (g->sSelect.cur_song >= 0) {
		const auto& song = g->sSelect.bmsList[g->sSelect.cur_song];
		if (song.fulltitle.body && song.fulltitle.body[0] != '\0') {
			return song.fulltitle.body;
		}
		const std::string joined = JoinTitleSubtitle(
			song.title.body ? song.title.body : "",
			song.subtitle.body ? song.subtitle.body : ""
		);
		if (!joined.empty()) return joined;
	}
	return JoinTitleSubtitle(
		g->sSelect.metaSelected.title.body ? g->sSelect.metaSelected.title.body : "",
		g->sSelect.metaSelected.subtitle.body ? g->sSelect.metaSelected.subtitle.body : ""
	);
}

void Init(game* g, sqlite3* db) {
	gGame = g;
	songDb = db;
	menuVisible = false;
	graphVisible = false;
	automaticGraph = openlr2::arena_gui::LoadAutomaticGraph();
	itemModeEnabled = false;
	muteGameInputs = openlr2::arena_gui::LoadMuteGameInputs();
	randomFlip = openlr2::arena_gui::LoadRandomFlip();
	openlr2::arena_keys::Load();
	openlr2::arena_maniac::SetupDefaults();
	openlr2::arena_maniac::SetSfxVolume(openlr2::arena_gui::LoadItemSfxVolume());
	openlr2::arena_gui::LoadItemSfxPathsIntoManiac();
	if (g != nullptr) openlr2::arena_maniac::BindGame(g);
	roomIdInput[0] = '\0';
	lanHostInput[0] = '\0';
	lanUserInput[0] = '\0';
	// Username from arena.ini. Remote host comes from config arena_host (empty until set).
	openlr2::arena_gui::LoadLanUsername(lanUserInput, sizeof(lanUserInput));
	chatInput[0] = '\0';
	cached = {};
	forcedSeed = 0;
	hasForcedSeed = false;
	matchFinished = false;
	matchInProgress = false;
	lastArmedChartHash.clear();
	lastArmedRandomSeed = 0;
	lastMissingCheckHash.clear();
	lastMissingCheckSeed = 0;
	lastToastChatCount = 0;
	prevMouseDispFlag = -1;
	prevProcSelecter = -1;
	wasConnected = false;
	cachedChartMaxEx = 0;
	lastOjamaTickMs = -1;
}

void SetSongDb(sqlite3* db) {
	songDb = db;
}

void Shutdown() {
	openlr2::arena_maniac::ShutdownSfx();
	if (gGame != nullptr) {
		leaveBlockedUntilMs = 0; // allow HTTP leave on process exit
		Leave(gGame);
		openlr2::arena_overlay::ShutdownHost(gGame);
	}
	gGame = nullptr;
	songDb = nullptr;
}

bool HaveLocalChart(game* g, const std::string& hash) {
	if (hash.empty() || g == nullptr) return false;
	if (songDb != nullptr) {
		SONGDATA song{};
		if (GetSongData(hash.c_str(), &song, songDb, &g->sSelect) == 1) {
			return true;
		}
	}
	for (int i = 0; i < g->sSelect.bmsListCount; ++i) {
		const CSTR& h = g->sSelect.bmsList[i].hash;
		if (h.body && hash == h.body) return true;
	}
	return false;
}

void MaybeCheckMissingChart(game* g) {
	if (g == nullptr || cached.chartHash.empty()) return;
	// notify on every host select (hash or seed change).
	if (cached.chartHash == lastMissingCheckHash && cached.randomSeed == lastMissingCheckSeed) {
		return;
	}
	lastMissingCheckHash = cached.chartHash;
	lastMissingCheckSeed = cached.randomSeed;
	if (HaveLocalChart(g, cached.chartHash)) return;
	openlr2::arena_backend::Active().SendMissingChart(g);
	// "[!] You do not have this chart!"
	Toast(ToastKind::Error, "You do not have this chart!");
}

void DrainPendingItems(game* g) {
	for (const auto& p : cached.pendingItems) {
		openlr2::arena_maniac::CurrentItem item{};
		item.rolledItemId = p.rolledItemId;
		item.level = static_cast<unsigned short>(p.level);
		// SFX only on receive (no toast).
		openlr2::arena_maniac::TriggerItem(g, item);
	}
	cached.pendingItems.clear();
	if (cached.itemSettings.updated) {
		openlr2::arena_maniac::ItemSettingsPayload payload{};
		payload.threshold = cached.itemSettings.threshold;
		for (const auto& r : cached.itemSettings.settings) {
			payload.settings.push_back({r.lv1, r.lv2, r.lv3, r.weight});
		}
		openlr2::arena_maniac::ApplyItemSettings(payload);
		cached.itemSettings.updated = false;
		// no toast on settings sync.
	}
}

void TryUseHeldItem(game* g) {
	if (g == nullptr) return;
	if (openlr2::arena_maniac::HeldItem().rolledItemId < 0) return;
	// SFX on send; no success toast.
	(void)openlr2::arena_maniac::UseItem(g);
}

void ToastNewChatIfHidden() {
	if (menuVisible) {
		lastToastChatCount = cached.chatLog.size();
		return;
	}
	// Plugin caps chatLog; if truncated, unstick the index.
	if (cached.chatLog.size() < lastToastChatCount) {
		lastToastChatCount = 0;
	}
	while (lastToastChatCount < cached.chatLog.size()) {
		const auto& line = cached.chatLog[lastToastChatCount++];
		if (line.empty()) continue;
		// system [#]/[!] only; user lines: title=user, content=msg.
		if (line.rfind("[!] ", 0) == 0) {
			Toast(ToastKind::Error, line.c_str() + 4);
		} else if (line.rfind("[#] ", 0) == 0) {
			Toast(ToastKind::Info, line.c_str() + 4);
		} else if (line.rfind("[", 0) == 0) {
			// [chart], [arena error], … — not toasted on system path.
			continue;
		} else {
			// user lines "name: message" → title=name, body=message (no colon → skipped).
			const auto colon = line.find(": ");
			if (colon != std::string::npos && colon > 0 && colon < 64 && colon + 2 < line.size()) {
				const std::string name = line.substr(0, colon);
				openlr2::arena_overlay::PushToast(0, name.c_str(), line.c_str() + colon + 2);
			}
		}
	}
}

bool IsSelfHost() {
	return cached.connected && cached.selfPlayerId != 0 && cached.selfPlayerId == cached.hostId;
}

/** Arm song-select text search for an exact hash (guest only). */
void ArmGuestHashSearch(game* g, const std::string& hash) {
	if (g == nullptr || hash.empty()) return;

	char qbuf[1024]{};
	sqlite3_snprintf(
		1024,
		qbuf,
		"SELECT * FROM song LEFT JOIN score ON song.hash = score.hash WHERE song.hash = '%q'",
		hash.c_str()
	);

	g->config.select.difficulty = 0;
	g->sSelect.searchFocused = 1;
	g->sSelect.filterDifficulty = 0;
	g->sSelect.filterKey = g->config.select.key;
	g->sSelect.curQuery[0] = qbuf;
	g->sSelect.queryCount = 1;
	g->sSelect.searchType = 3;
	g->sSelect.searchMax = g->config.select.searchmax;
	g->sSelect.filterSort = g->config.select.sort;
	g->sSelect.unk4fb8[0] = 0;
	if (g->sSelect.cur_song >= 0 && g->sSelect.bmsList != nullptr) {
		// CSTR::operator=(CSTR&) needs non-const refs (same as Scene02_Songselect).
		g->sSelect.selTitle = g->sSelect.bmsList[g->sSelect.cur_song].title;
		g->sSelect.selFilepath = g->sSelect.bmsList[g->sSelect.cur_song].filepath;
		g->sSelect.selFolder = g->sSelect.bmsList[g->sSelect.cur_song].folder;
	}
	g->sSelect.searchInput = hash.c_str();
	// dwGame[7045] = 30 (search-bar text slot).
	g->sSelect.text_num = 30;
}

void MaybeGuestHashSearch(game* g) {
	if (g == nullptr || !cached.connected || IsSelfHost()) {
		pendingGuestSearchHash.clear();
		return;
	}
	if (cached.chartHash.empty()) {
		pendingGuestSearchHash.clear();
		return;
	}

	// re-run on every selected-chart message (hash or seed change).
	if (cached.chartHash != lastGuestSearchHash || cached.randomSeed != lastGuestSearchSeed) {
		lastGuestSearchSeed = cached.randomSeed;
		if (!HaveLocalChart(g, cached.chartHash)) {
			lastGuestSearchHash = cached.chartHash;
			pendingGuestSearchHash.clear();
			return;
		}
		pendingGuestSearchHash = cached.chartHash;
	}

	if (pendingGuestSearchHash.empty()) return;
	if (g->procSelecter != 2) return;
	// Do not interrupt an in-flight select search (1→2→4→0).
	if (g->sSelect.searchFocused != 0) return;

	ArmGuestHashSearch(g, pendingGuestSearchHash);
	lastGuestSearchHash = pendingGuestSearchHash;
	pendingGuestSearchHash.clear();
}

void DrainCharBuffer() {
	while (GetInputChar(TRUE) != 0) {
	}
}

/** Drop Select's MakeKeyInput so ProcessActKeyInput cannot steal CharBuf from Arena TEXTINPUT. */
void CancelSelectTextInput(game* g) {
	if (g == nullptr) return;
	if (g->txtStruct.st_text_num != -1 || GetActiveKeyInput() != -1) {
		DeleteKeyInput(g->txtStruct.hKeyInput);
		g->txtStruct.st_text_num = -1;
		g->txtStruct.hKeyInput = -1;
	}
	// 1 = search box focused; leave 2/4 (async search) alone.
	if (g->sSelect.searchFocused == 1) g->sSelect.searchFocused = 0;
}

bool IsMenuBlockingInput() {
	// mute only (no soft WantCapture when mute OFF); modals also block.
	return (menuVisible && muteGameInputs) || openlr2::arena_overlay::IsModalOpen();
}

bool WantsOsCursor() {
	return menuVisible || graphVisible;
}

void MutePlayButtonsIfMenuOpen(game* g) {
	if (g == nullptr) return;
	const bool block =
		(menuVisible && muteGameInputs) || openlr2::arena_overlay::IsModalOpen();
	if (!block) return;
	// Swallow scene-facing controls after ReactInput.
	// Overlay skin/fallback reads GetMousePoint/GetMouseInput directly (not KeyInput).
	for (int i = 0; i < 20; ++i) {
		g->KeyInput.p1_buttonInput[i] = 0;
		g->KeyInput.p2_buttonInput[i] = 0;
	}
	g->KeyInput.mouse_buttonL = 0;
	g->KeyInput.mouse_buttonR = 0;
	g->KeyInput.mouse_buttonW = 0;
	g->KeyInput.mouse_button4 = 0;
	g->KeyInput.is_doubleclick = 0;
	// -1 is the neutral "no drag" sentinel (0 would match skin object ID 0).
	g->KeyInput.is_drag_now = -1;
	g->KeyInput.p1_scratchDelta = 0;
	g->KeyInput.p2_scratchDelta = 0;
	g->KeyInput.mousewheel = 0;
	// Do NOT DrainCharBuffer here: ReactInput fills DxLib's char queue after TickUi,
	// and overlay PollTextInput reads it next frame via GetInputChar. Draining here
	// starved text fields until key-repeat (~0.5s).
}

void TickUi(game* g) {
	if (g == nullptr) return;

	using openlr2::arena_keys::Binding;

	// Swallow Select KeyInput before overlay work when mute/modal is on (item +/- must not
	// trigger option_change / list scroll under the panel).
	if (IsMenuBlockingInput()) MutePlayButtonsIfMenuOpen(g);

	// Lazy-init overlay buffers + skin on first TickUi (not at process start).
	if (!openlr2::arena_overlay::IsHostReady()) {
		if (!openlr2::arena_overlay::InitHost(g)) {
			Toast(ToastKind::Error, "Arena overlay init failed");
			return;
		}
	}
	if (!openlr2::arena_overlay::IsSkinLoaded() && !openlr2::arena_overlay::IsSkinLoadFailed()) {
		(void)openlr2::arena_overlay::LoadSkin(g);
	}

	// hide graph on select when automaticGraph.
	if (automaticGraph && g->procSelecter == 2 && prevProcSelecter != 2) {
		graphVisible = false;
	}
	prevProcSelecter = g->procSelecter;

	const bool waitingBind = openlr2::arena_overlay::IsModalOpen();
	{
		static int prevMenu{};
		if (!waitingBind && openlr2::arena_keys::EdgeHit(g, Binding::MenuToggle, prevMenu)) {
			const bool wasOpen = menuVisible;
			menuVisible = !menuVisible;
			// Drain only on open/close edges. Per-frame drain stole CharBuf from MakeKeyInput
			// (song-select search / folder rename) whenever the overlay was hidden.
			DrainCharBuffer();
			if (menuVisible) CancelSelectTextInput(g);
			if (wasOpen && !menuVisible) {
				chatInput[0] = '\0';
			}
		}
	}
	// Mute keeps Select mouse at 0, so Proc_Text cannot cancel an already-active MakeKeyInput;
	// ProcessActKeyInput would then drain WM_CHAR before Arena PumpTextInput.
	if (IsMenuBlockingInput()) CancelSelectTextInput(g);
	{
		static int prevGraph{};
		if (!waitingBind && openlr2::arena_keys::EdgeHit(g, Binding::GraphToggle, prevGraph)) {
			graphVisible = !graphVisible;
		}
	}
	{
		static int prevItem{};
		if (!waitingBind && openlr2::arena_keys::EdgeHit(g, Binding::ItemTrigger, prevItem)) {
			bool selfReady = false;
			for (const auto& p : cached.players) {
				if (p.playerId == cached.selfPlayerId) {
					selfReady = p.ready;
					break;
				}
			}
			if (IsConnected(g) && openlr2::arena_maniac::IsItemModeEnabled() && selfReady) {
				TryUseHeldItem(g);
			}
		}
	}

	if (menuVisible || graphVisible) {
		if (prevMouseDispFlag < 0) {
			prevMouseDispFlag = GetMouseDispFlag();
		}
		SetMouseDispFlag(TRUE);
	} else if (prevMouseDispFlag >= 0) {
		SetMouseDispFlag(prevMouseDispFlag);
		prevMouseDispFlag = -1;
	}

	if (menuVisible || graphVisible || IsConnected(g)) {
		RefreshState(g);
	}

	const bool connectedNow = IsConnected(g);
	if (wasConnected && !connectedNow) {
		// disconnect: toast + reset maniac/seed.
		Toast(ToastKind::Info, "Disconnected from the server");
		openlr2::arena_maniac::ResetMatch();
		hasForcedSeed = false;
		forcedSeed = 0;
		matchInProgress = false;
		matchFinished = false;
		cachedChartMaxEx = 0;
	}
	wasConnected = connectedNow;

	if (connectedNow) {
		MaybeCheckMissingChart(g);
		MaybeGuestHashSearch(g);
		DrainPendingItems(g);
		ToastNewChatIfHidden();
		// single itemModeEnabled from host chart select (guests follow room).
		const bool host = cached.selfPlayerId != 0 && cached.selfPlayerId == cached.hostId;
		openlr2::arena_maniac::SetItemModeEnabled(
			host ? itemModeEnabled : cached.itemModeEnabled
		);
		// item timer: wall-clock ms (not frame*16).
		if (g->procSelecter == 4) {
			const int nowMs = static_cast<int>(GetTimeWrap());
			int dt = 16;
			if (lastOjamaTickMs >= 0) {
				dt = nowMs - lastOjamaTickMs;
				if (dt < 1) dt = 1;
				if (dt > 100) dt = 100;
			}
			lastOjamaTickMs = nowMs;
			openlr2::arena_maniac::TickActive(g, dt);
		} else {
			lastOjamaTickMs = -1;
		}
		// Arm forced seed when host chart hash *or* seed changes (same-hash rematch).
		if (!cached.chartHash.empty() && cached.randomSeed != 0
			&& (cached.chartHash != lastArmedChartHash
				|| cached.randomSeed != lastArmedRandomSeed)) {
			forcedSeed = cached.randomSeed;
			hasForcedSeed = true;
			lastArmedChartHash = cached.chartHash;
			lastArmedRandomSeed = cached.randomSeed;
			matchFinished = false;
		}
		if (g->procSelecter == 4) {
			// Late fill max EX once BMS notes are known.
			if (cachedChartMaxEx <= 0) {
				int notes = g->gameplay.player[PLAYER_1].totalnotes;
				if (notes <= 0) notes = g->gameplay.player[PLAYER_1].total_note;
				if (notes > 0) cachedChartMaxEx = notes * 2;
			}
			// Pacemaker always write (incl. 0 / alone = own EX).
			g->gameplay.targetScore.exscore = BestOpponentEx(g);
		}
	}

	openlr2::arena_overlay::Frame(
		g,
		cached,
		menuVisible,
		graphVisible,
		muteGameInputs,
		itemModeEnabled,
		automaticGraph,
		randomFlip,
		roomIdInput,
		sizeof(roomIdInput),
		lanHostInput,
		sizeof(lanHostInput),
		lanUserInput,
		sizeof(lanUserInput),
		chatInput,
		sizeof(chatInput)
	);
}

char* RoomIdInputBuf() { return roomIdInput; }
char* LanHostInputBuf() { return lanHostInput; }
char* LanUserInputBuf() { return lanUserInput; }
size_t RoomIdInputCap() { return sizeof(roomIdInput); }
size_t LanHostInputCap() { return sizeof(lanHostInput); }
size_t LanUserInputCap() { return sizeof(lanUserInput); }

namespace {

int ArenaPortFromConfig(game* g) {
	int port = g != nullptr ? g->config.network.arenaPort : 0;
	if (port <= 0 || port > 65535) port = 2222;
	return port;
}

} // namespace

namespace {

/** Uppercase, strip whitespace/non-alnum. */
std::string NormalizeRoomCode(const char* in) {
	std::string out;
	if (in == nullptr) return out;
	for (const char* p = in; *p != '\0'; ++p) {
		const unsigned char c = static_cast<unsigned char>(*p);
		if (c >= 'a' && c <= 'z') out.push_back(static_cast<char>(c - 'a' + 'A'));
		else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) out.push_back(static_cast<char>(c));
		else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
		else return std::string("\x01"); // invalid char marker
	}
	return out;
}

} // namespace

bool IsLanServerRunning() {
	return openlr2::arena_backend::Lan().IsLanServerRunning();
}

bool StartLanServer(game* g) {
	const int port = ArenaPortFromConfig(g != nullptr ? g : gGame);
	if (!openlr2::arena_backend::Lan().StartLanServer("0.0.0.0", static_cast<unsigned short>(port))) {
		char msg[96];
		std::snprintf(msg, sizeof(msg), "Failed to start LAN server on :%d", port);
		Toast(ToastKind::Error, msg);
		return false;
	}
	char msg[96];
	std::snprintf(msg, sizeof(msg), "LAN server listening on :%d", port);
	Toast(ToastKind::Success, msg);
	return true;
}

void StopLanServer(game* g) {
	(void)g;
	openlr2::arena_backend::Lan().StopLanServer();
	Toast(ToastKind::Info, "LAN server stopped");
}

bool Connect(game* g, const char* username, const char* roomIdOpt) {
	if (g == nullptr || username == nullptr || username[0] == '\0') {
		Toast(ToastKind::Error, "Username required");
		return false;
	}
	const std::string room = NormalizeRoomCode(roomIdOpt);
	if (room == "\x01" || (!room.empty() && (room.size() < 4 || room.size() > 16))) {
		Toast(ToastKind::Error, "Room code must be A-Z / 0-9, 4-16 chars");
		return false;
	}
	const bool localServer = IsLanServerRunning();
	if (!localServer && room.empty()) {
		Toast(ToastKind::Error, "Room code required (or Start Server)");
		return false;
	}
	std::string host;
	if (localServer) {
		host = "127.0.0.1";
	} else if (g->config.network.arenaHost.length() > 0) {
		host = g->config.network.arenaHost.body ? g->config.network.arenaHost.body : "";
	} else {
		Toast(ToastKind::Error, "Set arena_host in openlr2-config.xml (or Start Server)");
		return false;
	}
	if (!openlr2::arena_backend::Active().Connect(g, host.c_str(), username, room.empty() ? nullptr : room.c_str())) {
		Toast(ToastKind::Error, "Arena connect failed");
		return false;
	}
	RefreshState(g);
	if (cached.connected) {
		openlr2::arena_gui::SaveLanConnectCredentials(username);
		DrainCharBuffer();
		lastToastChatCount = cached.chatLog.size();
		ArmLeaveGrace();
		Toast(ToastKind::Success, "Connected to arena");
	}
	return cached.connected;
}

int LeaveBlockedUntilMs() {
	return leaveBlockedUntilMs;
}

bool IsLeaveBlocked() {
	return static_cast<int>(GetNowCount()) < leaveBlockedUntilMs;
}

void Leave(game* g) {
	const int now = static_cast<int>(GetNowCount());
	const bool connected = g != nullptr && openlr2::arena_backend::Active().IsConnected(g);
	ErrorLogFmtAdd(
		"Arena Leave requested now=%d blockedUntil=%d connected=%d\n",
		now,
		leaveBlockedUntilMs,
		connected ? 1 : 0
	);
	if (now < leaveBlockedUntilMs) {
		ErrorLogFmtAdd("Arena Leave SUPPRESSED (join grace)\n");
		Toast(ToastKind::Info, "Leave ignored (just joined)");
		return;
	}
	if (g != nullptr) openlr2::arena_backend::Active().Leave(g);
	openlr2::arena_maniac::ResetMatch();
	cached = {};
	hasForcedSeed = false;
	forcedSeed = 0;
	matchFinished = false;
	matchInProgress = false;
	lastArmedChartHash.clear();
	lastArmedRandomSeed = 0;
	lastMissingCheckHash.clear();
	lastMissingCheckSeed = 0;
	lastGuestSearchHash.clear();
	lastGuestSearchSeed = 0;
	pendingGuestSearchHash.clear();
	lastToastChatCount = 0;
	cachedChartMaxEx = 0;
	lastOjamaTickMs = -1;
	leaveBlockedUntilMs = 0;
	roomIdInput[0] = '\0';
	chatInput[0] = '\0';
	DrainCharBuffer();
	Toast(ToastKind::Info, "Left arena room");
}

bool IsConnected(game* g) {
	return g != nullptr && openlr2::arena_backend::Active().IsConnected(g);
}

bool IsInMatch(game* g) {
	return IsConnected(g);
}

const openlr2::ArenaRoomState& State(game* g) {
	RefreshState(g);
	return cached;
}

void OnChartSelected(game* g, const char* hash, const char* title, const char* artist, unsigned option, unsigned gauge) {
	if (g == nullptr || !openlr2::arena_backend::Active().IsConnected(g)) return;
	if (hash == nullptr || hash[0] == '\0') return;
	// Skinselect play-skin preview uses sample_*.bme; do not broadcast as an Arena pick.
	if (g->procSelecter == 7) return;

	RefreshState(g);
	matchFinished = false;
	matchInProgress = true;
	const bool host = cached.selfPlayerId == cached.hostId;

	// pacemaker reset + maniac ResetState on chart select.
	g->gameplay.targetScore.exscore = 0;
	openlr2::arena_maniac::ResetState();
	{
		int notes = g->gameplay.player[PLAYER_1].totalnotes;
		if (notes <= 0) notes = g->gameplay.player[PLAYER_1].total_note;
		if (notes <= 0 && g->sSelect.cur_song >= 0) {
			notes = g->sSelect.bmsList[g->sSelect.cur_song].mybest.total_notes;
		}
		cachedChartMaxEx = notes > 0 ? notes * 2 : 0;
	}

	// non-host selecting a different chart → warn.
	if (!host && !cached.chartHash.empty() && cached.chartHash != hash) {
		Toast(ToastKind::Error, "You are not the host; please go back to the main menu and select the same song as the host!");
	}

	// send whatever seed LR2 will use (roll only if still 0).
	int seed = g->gameplay.randomseed;
	if (seed == 0) {
		seed = GetRand(0x7ffe);
		if (seed == 0) seed = 1;
		g->gameplay.randomseed = seed;
	}

	// show graph on chart select when automaticGraph.
	if (automaticGraph) {
		graphVisible = true;
	}

	openlr2::arena_backend::Active().SendSelectedChart(g, 
		seed,
		hash,
		title != nullptr ? title : "",
		artist != nullptr ? artist : "",
		option,
		gauge,
		host ? itemModeEnabled : cached.itemModeEnabled
	);
}

int TakeForcedRandomSeed(game* g) {
	if (g == nullptr) return 0;
	RefreshState(g);
	// Host uses LR2 seed path; guests consume room seed while armed.
	if (cached.connected && cached.selfPlayerId == cached.hostId) return 0;
	if (!hasForcedSeed) return 0;
	return forcedSeed;
}

void OnLoadingCompleteWaitReady(game* g) {
	if (g == nullptr || !openlr2::arena_backend::Active().IsConnected(g)) return;
	// skip ready if already returning to menu (Esc / close).
	if (g->gameplay.flag_closingPhase) return;
	// order: send ready, then toast, then wait.
	openlr2::arena_backend::Active().SendReady(g);
	Toast(ToastKind::Info, "Loading complete, waiting for all players...");
	for (;;) {
		// OpenLR2 play-thread safety (AX can softlock); Esc / close aborts wait.
		if (g->gameplay.flag_closingPhase) return;
		RefreshState(g);
		if (!cached.connected) return;
		{
			bool everyoneReady = false;
			if (cached.connected && !cached.players.empty()) {
				const std::string& hash = cached.players.front().selectedHash;
				if (!hash.empty()) {
					everyoneReady = std::ranges::all_of(cached.players, [&](const openlr2::ArenaPeer& p) {
						return p.ready && p.selectedHash == hash;
					});
				}
			}
			if (everyoneReady) break;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
	}
	// clear forced seed after lock release.
	hasForcedSeed = false;
	forcedSeed = 0;
}

void OnScoreSnapshot(game* g, bool finalScore) {
	if (g == nullptr || !openlr2::arena_backend::Active().IsConnected(g)) return;
	openlr2::arena_backend::Active().SendScore(g, SnapshotScore(g), finalScore);
}

void OnJudgeCombo(game* g, bool comboIncrease) {
	if (g == nullptr || !IsConnected(g)) return;
	openlr2::arena_maniac::SetItemModeEnabled(itemModeEnabled || cached.itemModeEnabled);
	if (!openlr2::arena_maniac::IsItemModeEnabled()) return;
	if (comboIncrease) {
		int notes = g->gameplay.player[PLAYER_1].totalnotes;
		if (notes <= 0) notes = g->gameplay.player[PLAYER_1].total_note;
		openlr2::arena_maniac::OnComboIncrease(g, notes);
	} else {
		openlr2::arena_maniac::OnComboBreak();
	}
}

void Toast(ToastKind kind, const char* message) {
	if (message == nullptr || message[0] == '\0') return;
	int k = 0;
	switch (kind) {
	case ToastKind::Success: k = 1; break;
	case ToastKind::Warning: k = 2; break;
	case ToastKind::Error: k = 3; break;
	case ToastKind::Info:
	default: k = 0; break;
	}
	openlr2::arena_overlay::PushToast(k, message);
}

void OnReturnToMenu(game* g) {
	if (g == nullptr || !openlr2::arena_backend::Active().IsConnected(g)) return;
	// cancel only from in-play return; skip if chart already cleared.
	if (matchInProgress && !matchFinished) {
		const auto& score = SnapshotScore(g);
		const int judged =
			score.poor + score.bad + score.good + score.great + score.pgreat;
		bool selfReady = false;
		for (const auto& p : cached.players) {
			if (p.playerId == cached.selfPlayerId) {
				selfReady = p.ready;
				break;
			}
		}
		const int maxEx = cachedChartMaxEx > 0
			? cachedChartMaxEx
			: openlr2::arena_gui::ChartMaxEx(g, cached);
		if (!(judged * 2 >= maxEx && selfReady)) {
			openlr2::arena_backend::Active().SendCancelled(g);
		}
	}
	matchInProgress = false;
	hasForcedSeed = false;
	forcedSeed = 0;
	lastArmedChartHash.clear();
	lastArmedRandomSeed = 0;
	// hide graph when automaticGraph + ResetState (not full ResetMatch).
	if (automaticGraph) {
		graphVisible = false;
	}
	openlr2::arena_maniac::ResetState();
}

void OnResult(game* g) {
	if (g == nullptr || !openlr2::arena_backend::Active().IsConnected(g)) return;
	matchFinished = true;
	openlr2::arena_maniac::ResetMatch();
	OnScoreSnapshot(g, true);
	RefreshState(g);
	// Result persistence is deferred (no IR submit).
}

int BestOpponentEx(game* g) {
	RefreshState(g);
	// pacemaker: alone → own EX.
	if (cached.players.size() <= 1) {
		for (const auto& p : cached.players) {
			if (p.playerId == cached.selfPlayerId) {
				return p.score.pgreat * 2 + p.score.great;
			}
		}
		const auto own = SnapshotScore(g);
		return own.pgreat * 2 + own.great;
	}
	int best = 0;
	for (const auto& p : cached.players) {
		if (p.playerId == cached.selfPlayerId) continue;
		best = std::max(best, p.score.pgreat * 2 + p.score.great);
	}
	return best;
}

int CachedChartMaxEx() {
	return cachedChartMaxEx;
}

bool IsRandomFlipEnabled() {
	return randomFlip;
}

void SetRandomFlipEnabled(bool on) {
	randomFlip = on;
}

void ApplyRandomFlip7(int* noteRandomTableRow) {
	// random flip: swap(5,6) → mirror → swap(5,6) cancels; net effect is mirror only.
	// Do not call GetRand — AX reused the hooked return value and must not advance RNG here.
	if (!randomFlip || noteRandomTableRow == nullptr) return;
	for (int i = 1; i <= 7; ++i) {
		noteRandomTableRow[i] = 8 - noteRandomTableRow[i];
	}
}

} // namespace openlr2::arena
