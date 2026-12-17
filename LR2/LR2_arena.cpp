#include "LR2_arena.h"

#include "arena_lan_client.h"
#include "En_timer.h"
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

namespace openlr2::arena {
namespace {

constexpr int kLeaveGraceAfterJoinMs = 5000;

struct ToastLine {
	std::string text;
	int expireMs{};
};

} // namespace

struct Session {
	arena_lan::LanClient client;
	int prevInsert{};
	std::atomic<bool> waitingReady{};
	std::atomic<const char*> abortReason{};
	bool roundSelected{}; // Written before starting the play thread.
	char lanUserInput[128]{};
	openlr2::ArenaRoomState cached{};
	int forcedSeed{};
	bool hasForcedSeed{};
	bool matchFinished{};
	bool matchInProgress{};
	std::string lastArmedChartHash{};
	int lastArmedRandomSeed{};
	std::string lastMissingCheckHash{};
	int lastMissingCheckSeed{};
	std::string lastGuestSearchHash{};
	int lastGuestSearchSeed{};
	std::string pendingGuestSearchHash{};
	sqlite3* songDb{};
	bool wasConnected{};
	int cachedChartMaxEx{};
	int leaveBlockedUntilMs{};
	ToastLine toast{};
};

void SessionDeleter::operator()(Session* session) const {
	delete session;
}

namespace {
void ArmLeaveGrace(game* g) {
	g->arena->leaveBlockedUntilMs = static_cast<int>(GetNowCount()) + kLeaveGraceAfterJoinMs;
}

void RefreshState(game* g) {
	if (!g || !g->arena) return;
	g->arena->client.PollInto(g->arena->cached);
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

bool HaveLocalChart(game* g, const std::string& hash) {
	if (hash.empty() || g == nullptr) return false;
	if (g->arena->songDb != nullptr) {
		SONGDATA song{};
		if (GetSongData(hash.c_str(), &song, g->arena->songDb, &g->sSelect) == 1) {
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
	if (g == nullptr || g->arena->cached.chartHash.empty()) return;
	if (g->arena->cached.chartHash == g->arena->lastMissingCheckHash && g->arena->cached.randomSeed == g->arena->lastMissingCheckSeed) {
		return;
	}
	g->arena->lastMissingCheckHash = g->arena->cached.chartHash;
	g->arena->lastMissingCheckSeed = g->arena->cached.randomSeed;
	if (HaveLocalChart(g, g->arena->cached.chartHash)) return;
	g->arena->client.SendMissingChart();
	Toast(g, ToastKind::Error, "You do not have this chart!");
}

bool IsSelfHost(game* g) {
	return g->arena->cached.connected && g->arena->cached.selfPlayerId != 0 && g->arena->cached.selfPlayerId == g->arena->cached.hostId;
}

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
		g->sSelect.selTitle = g->sSelect.bmsList[g->sSelect.cur_song].title;
		g->sSelect.selFilepath = g->sSelect.bmsList[g->sSelect.cur_song].filepath;
		g->sSelect.selFolder = g->sSelect.bmsList[g->sSelect.cur_song].folder;
	}
	g->sSelect.searchInput = hash.c_str();
	g->sSelect.text_num = 30;
}

void MaybeGuestHashSearch(game* g) {
	if (g == nullptr || !g->arena->cached.connected || IsSelfHost(g)) {
		g->arena->pendingGuestSearchHash.clear();
		return;
	}
	if (g->arena->cached.chartHash.empty()) {
		g->arena->pendingGuestSearchHash.clear();
		return;
	}

	if (g->arena->cached.chartHash != g->arena->lastGuestSearchHash || g->arena->cached.randomSeed != g->arena->lastGuestSearchSeed) {
		g->arena->lastGuestSearchSeed = g->arena->cached.randomSeed;
		if (!HaveLocalChart(g, g->arena->cached.chartHash)) {
			g->arena->lastGuestSearchHash = g->arena->cached.chartHash;
			g->arena->pendingGuestSearchHash.clear();
			return;
		}
		g->arena->pendingGuestSearchHash = g->arena->cached.chartHash;
	}

	if (g->arena->pendingGuestSearchHash.empty()) return;
	if (g->procSelecter != 2) return;
	if (g->sSelect.searchFocused != 0) return;

	ArmGuestHashSearch(g, g->arena->pendingGuestSearchHash);
	g->arena->lastGuestSearchHash = g->arena->pendingGuestSearchHash;
	g->arena->pendingGuestSearchHash.clear();
}

void DrawToast(game* g) {
	if (g->arena->toast.text.empty()) return;
	const int now = static_cast<int>(GetNowCount());
	if (now >= g->arena->toast.expireMs) {
		g->arena->toast = {};
		return;
	}
	DrawBox(8, 8, 8 + 640, 8 + 28, GetColor(0, 0, 0), TRUE);
	DrawString(16, 14, g->arena->toast.text.c_str(), GetColor(255, 255, 255));
}

bool EdgeKey(int key, int& prev) {
	const int down = CheckHitKey(key) ? 1 : 0;
	const bool edge = down && !prev;
	prev = down;
	return edge;
}

} // namespace

std::string FormatChartDisplayArtist(game* g) {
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
	if (hash.empty() || g == nullptr) return {};
	CSTR path{};
	if (g->arena->songDb != nullptr) {
		SONGDATA song{};
		if (GetSongData(hash.c_str(), &song, g->arena->songDb, &g->sSelect) == 1) {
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
	return path.body;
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
	if (!g) return;
	g->arena.reset(new Session{});
	g->arena->songDb = db;
	g->arena->lanUserInput[0] = '\0';
	if (g->config.network.arenaUsername.body && g->config.network.arenaUsername.body[0] != '\0') {
		std::snprintf(g->arena->lanUserInput, sizeof(g->arena->lanUserInput), "%s", g->config.network.arenaUsername.body);
	} else {
		std::snprintf(g->arena->lanUserInput, sizeof(g->arena->lanUserInput), "Player");
	}
}

void SetSongDb(game* g, sqlite3* db) {
	g->arena->songDb = db;
}

void Shutdown(game* g) {
	if (g) g->arena.reset();
}

bool IsMenuBlockingInput() {
	return false;
}

bool WantsOsCursor() {
	return false;
}

void MutePlayButtonsIfMenuOpen(game* /*g*/) {}

void TickUi(game* g) {
	if (!g || !g->arena) return;

	if (EdgeKey(KEY_INPUT_INSERT, g->arena->prevInsert)) {
		if (IsConnected(g)) {
			Leave(g);
		} else {
			Connect(g, g->arena->lanUserInput);
		}
	}

	if (IsConnected(g)) {
		RefreshState(g);
	}

	const bool connectedNow = IsConnected(g);
	if (g->arena->wasConnected && !connectedNow) {
		Toast(g, ToastKind::Info, "Disconnected from the server");
		g->arena->hasForcedSeed = false;
		g->arena->forcedSeed = 0;
		g->arena->matchInProgress = false;
		g->arena->matchFinished = false;
		g->arena->cachedChartMaxEx = 0;
	}
	g->arena->wasConnected = connectedNow;

	if (connectedNow) {
		MaybeCheckMissingChart(g);
		MaybeGuestHashSearch(g);
		if (!g->arena->cached.chartHash.empty() && g->arena->cached.randomSeed != 0
			&& (g->arena->cached.chartHash != g->arena->lastArmedChartHash
				|| g->arena->cached.randomSeed != g->arena->lastArmedRandomSeed)) {
			g->arena->forcedSeed = g->arena->cached.randomSeed;
			g->arena->hasForcedSeed = true;
			g->arena->lastArmedChartHash = g->arena->cached.chartHash;
			g->arena->lastArmedRandomSeed = g->arena->cached.randomSeed;
			g->arena->matchFinished = false;
		}
		if (g->procSelecter == 4) {
			if (g->arena->cachedChartMaxEx <= 0) {
				int notes = g->gameplay.player[PLAYER_1].totalnotes;
				if (notes <= 0) notes = g->gameplay.player[PLAYER_1].total_note;
				if (notes > 0) g->arena->cachedChartMaxEx = notes * 2;
			}
			g->gameplay.targetScore.exscore = BestOpponentEx(g);
		}
	}

	if (g->arena->waitingReady.load()) {
		DrawString(16, 14, "Waiting for all players...", GetColor(255, 255, 255));
	} else {
		DrawToast(g);
	}
}

char* LanUserInputBuf(game* g) { return g->arena->lanUserInput; }
size_t LanUserInputCap(game* g) { return sizeof(g->arena->lanUserInput); }

bool Connect(game* g, const char* username) {
	if (!g || !g->arena) return false;
	if (username == nullptr || username[0] == '\0') {
		Toast(g, ToastKind::Error, "Username required (arena_username in openlr2-config.xml)");
		return false;
	}
	if (g->config.network.arenaHost.length() <= 0) {
		Toast(g, ToastKind::Error, "Set arena_host in openlr2-config.xml (LR2ArenaEx host)");
		return false;
	}
	const std::string host = g->config.network.arenaHost.body ? g->config.network.arenaHost.body : "";
	// MVP: always default lobby (no room code).
	const int port = g->config.network.arenaPort;
	if (!g->arena->client.Connect(host.c_str(), static_cast<unsigned short>(port > 0 && port <= 65535 ? port : 2222), username, nullptr)) {
		Toast(g, ToastKind::Error, "Arena connect failed");
		return false;
	}
	RefreshState(g);
	if (g->arena->cached.connected) {
		std::snprintf(g->arena->lanUserInput, sizeof(g->arena->lanUserInput), "%s", username);
		ArmLeaveGrace(g);
		Toast(g, ToastKind::Success, "Connected to arena (Insert = leave)");
	}
	return g->arena->cached.connected;
}

int LeaveBlockedUntilMs(game* g) {
	return g->arena->leaveBlockedUntilMs;
}

bool IsLeaveBlocked(game* g) {
	return static_cast<int>(GetNowCount()) < g->arena->leaveBlockedUntilMs;
}

void Leave(game* g) {
	if (!g || !g->arena) return;
	const int now = static_cast<int>(GetNowCount());
	if (now < g->arena->leaveBlockedUntilMs) {
		Toast(g, ToastKind::Info, "Leave ignored (just joined)");
		return;
	}
	g->arena->client.Disconnect();
	g->arena->cached = {};
	g->arena->hasForcedSeed = false;
	g->arena->forcedSeed = 0;
	g->arena->matchFinished = false;
	g->arena->matchInProgress = false;
	g->arena->lastArmedChartHash.clear();
	g->arena->lastArmedRandomSeed = 0;
	g->arena->lastMissingCheckHash.clear();
	g->arena->lastMissingCheckSeed = 0;
	g->arena->lastGuestSearchHash.clear();
	g->arena->lastGuestSearchSeed = 0;
	g->arena->pendingGuestSearchHash.clear();
	g->arena->cachedChartMaxEx = 0;
	g->arena->leaveBlockedUntilMs = 0;
	Toast(g, ToastKind::Info, "Left arena");
}

bool IsConnected(game* g) {
	return g && g->arena && g->arena->client.IsConnected();
}

bool IsInMatch(game* g) {
	return IsConnected(g);
}

const openlr2::ArenaRoomState& State(game* g) {
	RefreshState(g);
	return g->arena->cached;
}

void OnChartSelected(game* g, const char* hash, const char* title, const char* artist, unsigned option, unsigned gauge) {
	if (!g || !g->arena) return;
	g->arena->abortReason = nullptr;
	g->arena->roundSelected = false;
	if (!IsConnected(g)) return;
	if (hash == nullptr || hash[0] == '\0') {
		g->arena->abortReason = "No chart hash available.";
		return;
	}
	if (g->procSelecter == 7) return;

	RefreshState(g);
	g->arena->matchFinished = false;
	g->arena->matchInProgress = true;
	const bool host = g->arena->cached.selfPlayerId == g->arena->cached.hostId;

	g->gameplay.targetScore.exscore = 0;
	{
		int notes = g->gameplay.player[PLAYER_1].totalnotes;
		if (notes <= 0) notes = g->gameplay.player[PLAYER_1].total_note;
		if (notes <= 0 && g->sSelect.cur_song >= 0) {
			notes = g->sSelect.bmsList[g->sSelect.cur_song].mybest.total_notes;
		}
		g->arena->cachedChartMaxEx = notes > 0 ? notes * 2 : 0;
	}

	if (!g->arena->cached.selfPlayerId || !g->arena->cached.hostId || (!host && g->arena->cached.chartHash != hash)) {
		g->arena->matchInProgress = false;
		g->arena->abortReason = "Select the same chart as the host.";
		return;
	}
	g->arena->roundSelected = true;

	int seed = g->gameplay.randomseed;
	if (seed == 0) {
		seed = GetRand(0x7ffe);
		if (seed == 0) seed = 1;
		g->gameplay.randomseed = seed;
	}

	g->arena->client.SendSelectedChart(
		seed,
		hash,
		title != nullptr ? title : "",
		artist != nullptr ? artist : "",
		option,
		gauge,
		false
	);
}

int TakeForcedRandomSeed(game* g) {
	if (!g || !g->arena) return 0;
	RefreshState(g);
	if (g->arena->cached.connected && g->arena->cached.selfPlayerId == g->arena->cached.hostId) return 0;
	if (!g->arena->hasForcedSeed) return 0;
	g->arena->hasForcedSeed = false;
	return g->arena->forcedSeed;
}

bool HasMatchAbort(game* g) {
	return g->arena && g->arena->abortReason.load() != nullptr;
}

bool ConsumeMatchAbort(game* g) {
	if (!g->arena) return false;
	const char* reason = g->arena->abortReason.exchange(nullptr);
	if (!reason) return false;
	if (IsConnected(g) && g->arena->matchInProgress) g->arena->client.SendCancelled();
	g->arena->matchInProgress = false;
	Toast(g, ToastKind::Error, reason);
	return true;
}

bool OnLoadingCompleteWaitReady(game* g, std::stop_token stop) {
	using arena_lan::ReadyState;
	using Clock = std::chrono::steady_clock;
	if (!g->arena || !g->arena->roundSelected) return true;
	auto& session = *g->arena;
	const auto deadline = Clock::now() + std::chrono::seconds(60);
	session.waitingReady = true;
	bool sent = false;
	while (!stop.stop_requested() && !g->gameplay.flag_closingPhase) {
		const auto state = session.client.CheckReady();
		if (!session.client.IsConnected() || state == ReadyState::Interrupted) {
			session.abortReason = "Match interrupted.";
			break;
		}
		if (state == ReadyState::MissingChart) {
			session.abortReason = "A player is missing the chart.";
			break;
		}
		if (!sent) {
			session.client.SendReady();
			sent = true;
		} else if (state == ReadyState::Ready) {
			session.waitingReady = false;
			return true;
		}
		if (Clock::now() >= deadline) {
			session.abortReason = "Ready wait timed out.";
			break;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
	}
	session.waitingReady = false;
	return false;
}

void OnScoreSnapshot(game* g, bool /*finalScore*/) {
	if (!IsConnected(g)) return;
	g->arena->client.SendScore(SnapshotScore(g));
}

void OnJudgeCombo(game* /*g*/, bool /*comboIncrease*/) {
	// Items deferred to feat/arena_overlay.
}

void Toast(game* g, ToastKind /*kind*/, const char* message) {
	if (message == nullptr || message[0] == '\0') return;
	g->arena->toast.text = message;
	g->arena->toast.expireMs = static_cast<int>(GetNowCount()) + 3500;
	ErrorLogFmtAdd("Arena: %s\n", message);
}

void OnReturnToMenu(game* g) {
	g->arena->roundSelected = false;
	g->arena->abortReason = nullptr;
	if (!IsConnected(g)) return;
	if (g->arena->matchInProgress && !g->arena->matchFinished) {
		const auto& score = SnapshotScore(g);
		const int judged =
			score.poor + score.bad + score.good + score.great + score.pgreat;
		bool selfReady = false;
		for (const auto& p : g->arena->cached.players) {
			if (p.playerId == g->arena->cached.selfPlayerId) {
				selfReady = p.ready;
				break;
			}
		}
		const int maxEx = g->arena->cachedChartMaxEx > 0 ? g->arena->cachedChartMaxEx : 0;
		if (!(judged * 2 >= maxEx && selfReady)) {
			g->arena->client.SendCancelled();
		}
	}
	g->arena->matchInProgress = false;
	g->arena->hasForcedSeed = false;
	g->arena->forcedSeed = 0;
	g->arena->lastArmedChartHash.clear();
	g->arena->lastArmedRandomSeed = 0;
}

void OnResult(game* g) {
	if (!IsConnected(g)) return;
	g->arena->matchFinished = true;
	OnScoreSnapshot(g, true);
	RefreshState(g);
}

int BestOpponentEx(game* g) {
	RefreshState(g);
	if (g->arena->cached.players.size() <= 1) {
		for (const auto& p : g->arena->cached.players) {
			if (p.playerId == g->arena->cached.selfPlayerId) {
				return p.score.pgreat * 2 + p.score.great;
			}
		}
		const auto own = SnapshotScore(g);
		return own.pgreat * 2 + own.great;
	}
	int best = 0;
	for (const auto& p : g->arena->cached.players) {
		if (p.playerId == g->arena->cached.selfPlayerId) continue;
		best = std::max(best, p.score.pgreat * 2 + p.score.great);
	}
	return best;
}

int CachedChartMaxEx(game* g) {
	return g->arena->cachedChartMaxEx;
}

bool IsRandomFlipEnabled() {
	return false;
}

void SetRandomFlipEnabled(bool /*on*/) {}

void ApplyRandomFlip7(int* /*noteRandomTableRow*/) {
	// Deferred with overlay settings.
}

} // namespace openlr2::arena
