#include "LR2_arena.h"

#include "arena_lan_client.h"
#include "arena_session.h"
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

Session::Session() : client(std::make_unique<arena_lan::LanClient>()) {}
Session::~Session() = default;

namespace {

constexpr int kLeaveGraceAfterJoinMs = 5000;

void ArmLeaveGrace(Session& session) {
	session.leaveBlockedUntilMs = static_cast<int>(GetNowCount()) + kLeaveGraceAfterJoinMs;
}

void RefreshState(Session& session) {
	session.client->PollInto(session.cached);
}

std::string JoinTitleSubtitle(std::string_view title, std::string_view subtitle) {
	std::string out(title);
	if (!subtitle.empty()) {
		if (!out.empty()) out.push_back(' ');
		out += subtitle;
	}
	return out;
}

openlr2::ArenaPeerScore SnapshotScore(game& g) {
	openlr2::ArenaPeerScore s{};
	const auto& p = g.gameplay.player[PLAYER_1];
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

bool HaveLocalChart(game& g, const std::string& hash) {
	if (hash.empty()) return false;
	if (g.arena->songDb != nullptr) {
		SONGDATA song{};
		if (GetSongData(hash.c_str(), &song, g.arena->songDb, &g.sSelect) == 1) {
			return true;
		}
	}
	for (int i = 0; i < g.sSelect.bmsListCount; ++i) {
		const CSTR& h = g.sSelect.bmsList[i].hash;
		if (h.body && hash == h.body) return true;
	}
	return false;
}

void MaybeCheckMissingChart(game& g) {
	if (g.arena->cached.chartHash.empty()) return;
	if (g.arena->cached.chartHash == g.arena->lastMissingCheckHash && g.arena->cached.randomSeed == g.arena->lastMissingCheckSeed) {
		return;
	}
	g.arena->lastMissingCheckHash = g.arena->cached.chartHash;
	g.arena->lastMissingCheckSeed = g.arena->cached.randomSeed;
	if (HaveLocalChart(g, g.arena->cached.chartHash)) return;
	g.arena->client->SendMissingChart();
	Toast(*g.arena, ToastKind::Error, "You do not have this chart!");
}

bool IsSelfHost(const Session& session) {
	return session.cached.connected && session.cached.selfPlayerId != 0 && session.cached.selfPlayerId == session.cached.hostId;
}

void ArmGuestHashSearch(game& g, const std::string& hash) {
	if (hash.empty()) return;

	char qbuf[1024]{};
	sqlite3_snprintf(
		1024,
		qbuf,
		"SELECT * FROM song LEFT JOIN score ON song.hash = score.hash WHERE song.hash = '%q'",
		hash.c_str()
	);

	g.config.select.difficulty = 0;
	g.sSelect.searchFocused = 1;
	g.sSelect.filterDifficulty = 0;
	g.sSelect.filterKey = g.config.select.key;
	g.sSelect.curQuery[0] = qbuf;
	g.sSelect.queryCount = 1;
	g.sSelect.searchType = 3;
	g.sSelect.searchMax = g.config.select.searchmax;
	g.sSelect.filterSort = g.config.select.sort;
	g.sSelect.unk4fb8[0] = 0;
	if (g.sSelect.cur_song >= 0 && g.sSelect.bmsList != nullptr) {
		g.sSelect.selTitle = g.sSelect.bmsList[g.sSelect.cur_song].title;
		g.sSelect.selFilepath = g.sSelect.bmsList[g.sSelect.cur_song].filepath;
		g.sSelect.selFolder = g.sSelect.bmsList[g.sSelect.cur_song].folder;
	}
	g.sSelect.searchInput = hash.c_str();
	g.sSelect.text_num = 30;
}

void MaybeGuestHashSearch(game& g) {
	if (!g.arena->cached.connected || IsSelfHost(*g.arena)) {
		g.arena->pendingGuestSearchHash.clear();
		return;
	}
	if (g.arena->cached.chartHash.empty()) {
		g.arena->pendingGuestSearchHash.clear();
		return;
	}

	if (g.arena->cached.chartHash != g.arena->lastGuestSearchHash || g.arena->cached.randomSeed != g.arena->lastGuestSearchSeed) {
		g.arena->lastGuestSearchSeed = g.arena->cached.randomSeed;
		if (!HaveLocalChart(g, g.arena->cached.chartHash)) {
			g.arena->lastGuestSearchHash = g.arena->cached.chartHash;
			g.arena->pendingGuestSearchHash.clear();
			return;
		}
		g.arena->pendingGuestSearchHash = g.arena->cached.chartHash;
	}

	if (g.arena->pendingGuestSearchHash.empty()) return;
	if (g.procSelecter != 2) return;
	if (g.sSelect.searchFocused != 0) return;

	ArmGuestHashSearch(g, g.arena->pendingGuestSearchHash);
	g.arena->lastGuestSearchHash = g.arena->pendingGuestSearchHash;
	g.arena->pendingGuestSearchHash.clear();
}

void DrawToast(Session& session) {
	if (session.toast.text.empty()) return;
	const int now = static_cast<int>(GetNowCount());
	if (now >= session.toast.expireMs) {
		session.toast = {};
		return;
	}
	DrawBox(8, 8, 8 + 640, 8 + 28, GetColor(0, 0, 0), TRUE);
	DrawString(16, 14, session.toast.text.c_str(), GetColor(255, 255, 255));
}

bool EdgeKey(int key, int& prev) {
	const int down = CheckHitKey(key) ? 1 : 0;
	const bool edge = down && !prev;
	prev = down;
	return edge;
}

} // namespace

std::string FormatChartDisplayArtist(game& g) {
	std::string artist;
	std::string sub;
	if (g.sSelect.metaSelected.artist.body && g.sSelect.metaSelected.artist.body[0] != '\0') {
		artist = g.sSelect.metaSelected.artist.body;
	}
	if (g.sSelect.metaSelected.subartist.body && g.sSelect.metaSelected.subartist.body[0] != '\0') {
		sub = g.sSelect.metaSelected.subartist.body;
	}
	if (artist.empty() && g.sSelect.cur_song >= 0) {
		const CSTR& a = g.sSelect.bmsList[g.sSelect.cur_song].artist;
		if (a.body && a.body[0] != '\0') artist = a.body;
		const CSTR& s = g.sSelect.bmsList[g.sSelect.cur_song].subartist;
		if (s.body && s.body[0] != '\0') sub = s.body;
	}
	if (artist.empty()) return sub;
	if (sub.empty()) return artist;
	return artist + " " + sub;
}

std::string FormatChartDisplayTitle(game& g) {
	if (g.sSelect.cur_song >= 0) {
		const auto& song = g.sSelect.bmsList[g.sSelect.cur_song];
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
		g.sSelect.metaSelected.title.body ? g.sSelect.metaSelected.title.body : "",
		g.sSelect.metaSelected.subtitle.body ? g.sSelect.metaSelected.subtitle.body : ""
	);
}

void Init(game& g, sqlite3* db) {
	g.arena = std::make_unique<Session>();
	g.arena->songDb = db;
	g.arena->lanUserInput[0] = '\0';
	if (g.config.network.arenaUsername.body && g.config.network.arenaUsername.body[0] != '\0') {
		std::snprintf(g.arena->lanUserInput, sizeof(g.arena->lanUserInput), "%s", g.config.network.arenaUsername.body);
	} else {
		std::snprintf(g.arena->lanUserInput, sizeof(g.arena->lanUserInput), "Player");
	}
}

void SetSongDb(Session& session, sqlite3* db) {
	session.songDb = db;
}

void Shutdown(game& g) {
	g.arena.reset();
}

void TickUi(game& g) {
	if (!g.arena) return;

	if (EdgeKey(KEY_INPUT_INSERT, g.arena->prevInsert)) {
		if (IsConnected(*g.arena)) {
			Leave(*g.arena);
		} else {
			const auto& network = g.config.network;
			Connect(*g.arena, network.arenaHost.body ? network.arenaHost.body : "", network.arenaPort);
		}
	}

	if (IsConnected(*g.arena)) {
		RefreshState(*g.arena);
	}

	const bool connectedNow = IsConnected(*g.arena);
	if (g.arena->wasConnected && !connectedNow) {
		Toast(*g.arena, ToastKind::Info, "Disconnected from the server");
		g.arena->hasForcedSeed = false;
		g.arena->forcedSeed = 0;
		g.arena->matchInProgress = false;
		g.arena->matchFinished = false;
		g.arena->cachedChartMaxEx = 0;
	}
	g.arena->wasConnected = connectedNow;

	if (connectedNow) {
		MaybeCheckMissingChart(g);
		MaybeGuestHashSearch(g);
		if (!g.arena->cached.chartHash.empty() && g.arena->cached.randomSeed != 0
			&& (g.arena->cached.chartHash != g.arena->lastArmedChartHash
				|| g.arena->cached.randomSeed != g.arena->lastArmedRandomSeed)) {
			g.arena->forcedSeed = g.arena->cached.randomSeed;
			g.arena->hasForcedSeed = true;
			g.arena->lastArmedChartHash = g.arena->cached.chartHash;
			g.arena->lastArmedRandomSeed = g.arena->cached.randomSeed;
			g.arena->matchFinished = false;
		}
		if (g.procSelecter == 4) {
			if (g.arena->cachedChartMaxEx <= 0) {
				int notes = g.gameplay.player[PLAYER_1].totalnotes;
				if (notes <= 0) notes = g.gameplay.player[PLAYER_1].total_note;
				if (notes > 0) g.arena->cachedChartMaxEx = notes * 2;
			}
			g.gameplay.targetScore.exscore = BestOpponentEx(g);
		}
	}

	if (g.arena->waitingReady.load()) {
		DrawString(16, 14, "Waiting for all players...", GetColor(255, 255, 255));
	} else {
		DrawToast(*g.arena);
	}
}

bool Connect(Session& session, std::string_view host, int port) {
	std::string_view username = session.lanUserInput;
	if (username.empty()) {
		Toast(session, ToastKind::Error, "Username required (arena_username in openlr2-config.xml)");
		return false;
	}
	if (host.empty()) {
		Toast(session, ToastKind::Error, "Set arena_host in openlr2-config.xml (LR2ArenaEx host)");
		return false;
	}
	// MVP: always default lobby (no room code).
	if (!session.client->Connect(host, static_cast<unsigned short>(port > 0 && port <= 65535 ? port : 2222), username, nullptr)) {
		Toast(session, ToastKind::Error, "Arena connect failed");
		return false;
	}
	RefreshState(session);
	if (session.cached.connected) {
		ArmLeaveGrace(session);
		Toast(session, ToastKind::Success, "Connected to arena (Insert = leave)");
	}
	return session.cached.connected;
}

void Leave(Session& session) {
	const int now = static_cast<int>(GetNowCount());
	if (now < session.leaveBlockedUntilMs) {
		Toast(session, ToastKind::Info, "Leave ignored (just joined)");
		return;
	}
	session.client->Disconnect();
	session.cached = {};
	session.hasForcedSeed = false;
	session.forcedSeed = 0;
	session.matchFinished = false;
	session.matchInProgress = false;
	session.lastArmedChartHash.clear();
	session.lastArmedRandomSeed = 0;
	session.lastMissingCheckHash.clear();
	session.lastMissingCheckSeed = 0;
	session.lastGuestSearchHash.clear();
	session.lastGuestSearchSeed = 0;
	session.pendingGuestSearchHash.clear();
	session.cachedChartMaxEx = 0;
	session.leaveBlockedUntilMs = 0;
	Toast(session, ToastKind::Info, "Left arena");
}

bool IsConnected(const Session& session) {
	return session.client->IsConnected();
}

void OnChartSelected(game& g, std::string_view hash, std::string_view title, std::string_view artist, unsigned option, unsigned gauge) {
	if (!g.arena) return;
	g.arena->abortReason = nullptr;
	g.arena->roundSelected = false;
	if (!IsConnected(*g.arena)) return;
	if (hash.empty()) {
		g.arena->abortReason = "No chart hash available.";
		return;
	}
	if (g.procSelecter == 7) return;

	RefreshState(*g.arena);
	g.arena->matchFinished = false;
	g.arena->matchInProgress = true;
	const bool host = g.arena->cached.selfPlayerId == g.arena->cached.hostId;

	g.gameplay.targetScore.exscore = 0;
	{
		int notes = g.gameplay.player[PLAYER_1].totalnotes;
		if (notes <= 0) notes = g.gameplay.player[PLAYER_1].total_note;
		if (notes <= 0 && g.sSelect.cur_song >= 0) {
			notes = g.sSelect.bmsList[g.sSelect.cur_song].mybest.total_notes;
		}
		g.arena->cachedChartMaxEx = notes > 0 ? notes * 2 : 0;
	}

	if (!g.arena->cached.selfPlayerId || !g.arena->cached.hostId || (!host && g.arena->cached.chartHash != hash)) {
		g.arena->matchInProgress = false;
		g.arena->abortReason = "Select the same chart as the host.";
		return;
	}
	g.arena->roundSelected = true;

	int seed = g.gameplay.randomseed;
	if (seed == 0) {
		seed = GetRand(0x7ffe);
		if (seed == 0) seed = 1;
		g.gameplay.randomseed = seed;
	}

	g.arena->client->SendSelectedChart(
		seed,
		hash,
		title,
		artist,
		option,
		gauge,
		false
	);
}

int TakeForcedRandomSeed(Session& session) {
	RefreshState(session);
	if (session.cached.connected && session.cached.selfPlayerId == session.cached.hostId) return 0;
	if (!session.hasForcedSeed) return 0;
	session.hasForcedSeed = false;
	return session.forcedSeed;
}

bool HasMatchAbort(const Session& session) {
	return session.abortReason.load() != nullptr;
}

bool ConsumeMatchAbort(Session& session) {
	const char* reason = session.abortReason.exchange(nullptr);
	if (!reason) return false;
	if (IsConnected(session) && session.matchInProgress) session.client->SendCancelled();
	session.matchInProgress = false;
	Toast(session, ToastKind::Error, reason);
	return true;
}

bool OnLoadingCompleteWaitReady(Session& session, std::stop_token stop) {
	using arena_lan::ReadyState;
	using Clock = std::chrono::steady_clock;
	if (!session.roundSelected) return true;
	const auto deadline = Clock::now() + std::chrono::seconds(60);
	session.waitingReady = true;
	bool sent = false;
	while (!stop.stop_requested()) {
		const auto state = session.client->CheckReady();
		if (!session.client->IsConnected() || state == ReadyState::Interrupted) {
			session.abortReason = "Match interrupted.";
			break;
		}
		if (state == ReadyState::MissingChart) {
			session.abortReason = "A player is missing the chart.";
			break;
		}
		if (!sent) {
			session.client->SendReady();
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

void OnScoreSnapshot(game& g, bool /*finalScore*/) {
	if (!IsConnected(*g.arena)) return;
	g.arena->client->SendScore(SnapshotScore(g));
}

void Toast(Session& session, ToastKind /*kind*/, std::string_view message) {
	if (message.empty()) return;
	session.toast.text = message;
	session.toast.expireMs = static_cast<int>(GetNowCount()) + 3500;
	ErrorLogFmtAdd("Arena: %s\n", session.toast.text.c_str());
}

void OnReturnToMenu(game& g) {
	g.arena->roundSelected = false;
	g.arena->abortReason = nullptr;
	if (!IsConnected(*g.arena)) return;
	if (g.arena->matchInProgress && !g.arena->matchFinished) {
		const auto& score = SnapshotScore(g);
		const int judged =
			score.poor + score.bad + score.good + score.great + score.pgreat;
		bool selfReady = false;
		for (const auto& p : g.arena->cached.players) {
			if (p.playerId == g.arena->cached.selfPlayerId) {
				selfReady = p.ready;
				break;
			}
		}
		const int maxEx = g.arena->cachedChartMaxEx > 0 ? g.arena->cachedChartMaxEx : 0;
		if (!(judged * 2 >= maxEx && selfReady)) {
			g.arena->client->SendCancelled();
		}
	}
	g.arena->matchInProgress = false;
	g.arena->hasForcedSeed = false;
	g.arena->forcedSeed = 0;
	g.arena->lastArmedChartHash.clear();
	g.arena->lastArmedRandomSeed = 0;
}

void OnResult(game& g) {
	if (!IsConnected(*g.arena)) return;
	g.arena->matchFinished = true;
	OnScoreSnapshot(g, true);
	RefreshState(*g.arena);
}

int BestOpponentEx(game& g) {
	RefreshState(*g.arena);
	if (g.arena->cached.players.size() <= 1) {
		for (const auto& p : g.arena->cached.players) {
			if (p.playerId == g.arena->cached.selfPlayerId) {
				return p.score.pgreat * 2 + p.score.great;
			}
		}
		const auto own = SnapshotScore(g);
		return own.pgreat * 2 + own.great;
	}
	int best = 0;
	for (const auto& p : g.arena->cached.players) {
		if (p.playerId == g.arena->cached.selfPlayerId) continue;
		best = std::max(best, p.score.pgreat * 2 + p.score.great);
	}
	return best;
}

} // namespace openlr2::arena
