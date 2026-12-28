#include "LR2_customir.h"

#include "LR2_customir_api.h"
#include "LR2_songmanage.h"
#include "LR2_scene.h"
#include "En_fileutil.h"
#include "filesystem.h"
#include "structure.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <future>
#include <optional>
#include <ranges>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <sqlite3.h>

#ifdef _WIN32
#include <libloaderapi.h>
#include <wtypes.h>

#include <system_error>
#else
#include <dlfcn.h>
#endif // _WIN32

#if _WIN64 || __x86_64__
#ifndef NDEBUG
constexpr auto&& ARCH = "_D.x64";
#else
constexpr auto&& ARCH = ".x64";
#endif // NDEBUG
#else
#ifndef NDEBUG
constexpr auto&& ARCH = "_D.x86";
#else
constexpr auto&& ARCH = ".x86";
#endif // NDEBUG
#endif // __x86_64__

#if _WIN32
constexpr auto&& DLL = ".dll";
static std::expected<HMODULE, std::string> MyLoadLibrary(const std::filesystem::path& fp) {
	HMODULE out = LoadLibraryW(fp.c_str());
	if (out == nullptr) {
		const DWORD error = GetLastError();
		return std::unexpected(std::format("LoadLibrary error: {}", std::system_category().message(error)));
	}
	return out;
}
#else
constexpr auto&& DLL = ".so";
using HMODULE = void*;
static std::expected<HMODULE, std::string> MyLoadLibrary(const std::filesystem::path& fp) {
	HMODULE out = dlopen(fp.string().c_str(), RTLD_NOW);
	if (out == nullptr) {
		char* p = dlerror();
		return std::unexpected(std::format("dlopen error: {}", p));
	}
	return out;
}
static void* GetProcAddress(HMODULE h, const char* name) { return dlsym(h, name); }
static void FreeLibrary(HMODULE h) { dlclose(h);}
#endif // _WIN32

// TODO
#define OverlayNotification ErrorLogFmtAdd

class CustomIR {
public:
	CustomIR() = delete;
	CustomIR(const std::filesystem::path& directory);
	[[nodiscard]] bool DidInitializeSuccessfully() const { return !mName.empty(); }
	bool Login();
	SendScoreStatus SendScore(const IRScoreV1& score);
	openlr2::GetStatus GetResultRank(const char* songHash, openlr2::IRRankResult& out);
	openlr2::GetStatus RestoreCachedRank(const char* songHash, openlr2::IRRankResult& out);
	openlr2::GetStatus GetGhost(const char* songHash, openlr2::GhostMode mode, int targetPlayerId, openlr2::IRGhostResult& out);
	[[nodiscard]] std::string GetWebRankingUrl(const char* songHash);
	openlr2::GetStatus GetRivals(openlr2::IRRivalListResult& out);
	openlr2::GetStatus SyncRivalScores(int rivalId, uint64_t lastUpdateHint, std::vector<openlr2::IRRivalScore>& out);
	[[nodiscard]] const std::string& Name() const { return mName; };
	[[nodiscard]] bool DidLoginSuccessfully() const { return mDidLoginSuccessfully; };
private:
	struct ModuleDeleter {
		void operator()(std::remove_pointer_t<HMODULE>* handle);
	};
	std::unique_ptr<std::remove_pointer_t<HMODULE>, ModuleDeleter> mDllHandle;
	std::string mName;
	MethodTable mMethods;
	bool mDidLoginSuccessfully{};
};

CustomIR::CustomIR(const std::filesystem::path& _directory) {
	for (auto& file : std::filesystem::directory_iterator(_directory)) {
		if (!file.is_regular_file()) continue;
		if (file.path().extension().string() != DLL) continue;
		const auto filename = file.path().filename().string();
		ErrorLogFmtAdd("Trying to load CustomIR %s\n", filename.c_str());
		if (auto s = file.path().stem().string(); !s.ends_with(ARCH)) {
			ErrorLogFmtAdd("'%s' skipping per invalid file name stem (expected %s)\n", s.c_str(), ARCH);
			continue;
		}
		auto handle = MyLoadLibrary(file);
		if (!handle) {
			ErrorLogFmtAdd("'%s' failed to load CustomIR module: %s", filename.c_str(), handle.error().c_str());
			continue;
		}
		mDllHandle.reset(*handle);
		auto GetMethodTable = reinterpret_cast<void (OLR2_IR_API*)(MethodTable&)>(GetProcAddress(mDllHandle.get(), "GetMethodTable"));
		if (GetMethodTable == nullptr) {
			ErrorLogFmtAdd("'%s' skipping per missing 'GetMethodTable' export\n", filename.c_str());
			continue;
		};
		GetMethodTable(mMethods);
		if (mMethods.GetName == nullptr) {
			ErrorLogFmtAdd("'%s' skipping per missing 'GetName' implementation\n", filename.c_str());
			continue;
		};
		mName = mMethods.GetName();
		ErrorLogFmtAdd("CustomIR %s loaded: %s\n", filename.c_str(), mName.c_str());
		break;
	}
}

void CustomIR::ModuleDeleter::operator()(std::remove_pointer_t<HMODULE>* handle) {
	FreeLibrary(handle);
}

bool CustomIR::Login() {
	mDidLoginSuccessfully = mMethods.LoginV1 == nullptr || mMethods.LoginV1();
	return mDidLoginSuccessfully;
}

SendScoreStatus CustomIR::SendScore(const IRScoreV1& score) {
	if (mMethods.SendScoreV1 == nullptr) return SendScoreStatus::Fail;
	return mMethods.SendScoreV1(score);
}

openlr2::GetStatus CustomIR::GetResultRank(const char* songHash, openlr2::IRRankResult& out) {
	if (mMethods.GetResultRank == nullptr) return openlr2::GetStatus::Fail;
	return mMethods.GetResultRank(songHash, -1, out);
}

openlr2::GetStatus CustomIR::RestoreCachedRank(const char* songHash, openlr2::IRRankResult& out) {
	if (mMethods.RestoreCachedRank == nullptr) return openlr2::GetStatus::Fail;
	return mMethods.RestoreCachedRank(songHash, -1, out);
}

openlr2::GetStatus CustomIR::GetGhost(const char* songHash, openlr2::GhostMode mode, int targetPlayerId, openlr2::IRGhostResult& out) {
	if (mMethods.GetGhost == nullptr) return openlr2::GetStatus::Fail;
	return mMethods.GetGhost(songHash, mode, targetPlayerId, out);
}

std::string CustomIR::GetWebRankingUrl(const char* songHash) {
	if (mMethods.GetWebRankingUrl == nullptr) return "";
	return mMethods.GetWebRankingUrl(songHash);
}

openlr2::GetStatus CustomIR::GetRivals(openlr2::IRRivalListResult& out) {
	if (mMethods.GetRivals == nullptr) return openlr2::GetStatus::Fail;
	return mMethods.GetRivals(out);
}

openlr2::GetStatus CustomIR::SyncRivalScores(int rivalId, uint64_t lastUpdateHint, std::vector<openlr2::IRRivalScore>& out) {
	if (mMethods.SyncRivalScores == nullptr) return openlr2::GetStatus::Fail;
	return mMethods.SyncRivalScores(rivalId, lastUpdateHint, out);
}

static std::filesystem::path CustomIRRivalDirectory(const std::string& providerName) {
	return std::filesystem::path(fs::make_preferred("LR2files/CustomIRRival").data()) / providerName;
}

static uint64_t CustomIRRivalLastUpdateHint(const std::filesystem::path& rivalDirectory, int rivalId) {
	const auto dbPath = rivalDirectory / std::format("{}.db", rivalId);

	sqlite3* db = nullptr;
	if(sqlite3_open_v2(dbPath.generic_string().c_str(), &db, SQLITE_OPEN_READONLY, nullptr)
	   != SQLITE_OK)
	{
		return 0;
	}

	sqlite3_stmt* stmt = nullptr;
	if(sqlite3_prepare_v2(db, "SELECT r_lastupdate FROM rival ORDER BY r_lastupdate DESC LIMIT 1", -1, &stmt, nullptr)
	   != SQLITE_OK)
	{
		sqlite3_close(db);
		return 0;
	}

	uint64_t lastUpdate = 0;
	if(sqlite3_step(stmt) == SQLITE_ROW)
		if(sqlite3_int64 const value = sqlite3_column_int64(stmt, 0); value >= 0)
			lastUpdate = static_cast<uint64_t>(value);

	sqlite3_finalize(stmt);

	sqlite3_close(db);

	return lastUpdate;
}

static bool RivalExecSql(sqlite3* db, const char* sql) {
	char* err = nullptr;
	const int rc = sqlite3_exec(db, sql, nullptr, nullptr, &err);
	if (rc != SQLITE_OK) {
		if (err) {
			ErrorLogFmtAdd("CustomIR rival db sql error: %s\n", err);
			sqlite3_free(err);
		}
		return false;
	}
	return true;
}

static bool WriteCustomIRRivalDb(const std::filesystem::path& dbPath, const std::vector<openlr2::IRRivalScore>& scores) {
	std::error_code ec;
	std::filesystem::create_directories(dbPath.parent_path(), ec);

	sqlite3* db = nullptr;
	if (sqlite3_open(dbPath.string().c_str(), &db) != SQLITE_OK) {
		ErrorLogFmtAdd("CustomIR rival db open failed: %s\n", dbPath.string().c_str());
		return false;
	}

	const bool okSchema = RivalExecSql(
		db,
		"CREATE TABLE IF NOT EXISTS rival("
		"hash TEXT primary key,"
		"r_clear INTEGER,"
		"r_totalnotes INTEGER,"
		"r_maxcombo INTEGER,"
		"r_perfect INTEGER,"
		"r_great INTEGER,"
		"r_good INTEGER,"
		"r_bad INTEGER,"
		"r_poor INTEGER,"
		"r_minbp INTEGER,"
		"r_option INTEGER,"
		"r_lastupdate INGEGER)"
	);
	if (!okSchema || !RivalExecSql(db, "DELETE FROM rival") || !RivalExecSql(db, "BEGIN")) {
		sqlite3_close(db);
		return false;
	}

	sqlite3_stmt* stmt = nullptr;
	const char* insertSql =
		"INSERT OR REPLACE INTO rival "
		"(hash,r_clear,r_totalnotes,r_maxcombo,r_perfect,r_great,r_good,r_bad,r_poor,r_minbp,r_option,r_lastupdate) "
		"VALUES(?,?,?,?,?,?,?,?,?,?,?,?)";
	if (sqlite3_prepare_v2(db, insertSql, -1, &stmt, nullptr) != SQLITE_OK) {
		ErrorLogFmtAdd("CustomIR rival db prepare failed: %s\n", sqlite3_errmsg(db));
		sqlite3_close(db);
		return false;
	}

	for (const auto& score : scores) {
		if (score.hash.empty()) {
			continue;
		}
		sqlite3_bind_text(stmt, 1, score.hash.c_str(), -1, SQLITE_TRANSIENT);
		sqlite3_bind_int(stmt, 2, score.clear);
		sqlite3_bind_int(stmt, 3, score.notes);
		sqlite3_bind_int(stmt, 4, score.combo);
		sqlite3_bind_int(stmt, 5, score.pg);
		sqlite3_bind_int(stmt, 6, score.gr);
		sqlite3_bind_int(stmt, 7, score.gd);
		sqlite3_bind_int(stmt, 8, score.bd);
		sqlite3_bind_int(stmt, 9, score.pr);
		sqlite3_bind_int(stmt, 10, score.minbp);
		sqlite3_bind_int(stmt, 11, score.option);
		sqlite3_bind_int64(stmt, 12, static_cast<sqlite3_int64>(score.lastupdate));
		if (sqlite3_step(stmt) != SQLITE_DONE) {
			ErrorLogFmtAdd("CustomIR rival db insert failed: %s\n", sqlite3_errmsg(db));
			sqlite3_finalize(stmt);
			sqlite3_close(db);
			return false;
		}
		sqlite3_reset(stmt);
	}

	sqlite3_finalize(stmt);
	if (!RivalExecSql(db, "COMMIT")) {
		sqlite3_close(db);
		return false;
	}
	sqlite3_close(db);
	return true;
}

static bool WriteCustomIRRivalLr2folder(const std::filesystem::path& folderPath, int rivalId, const std::string& name) {
	std::error_code ec;
	std::filesystem::create_directories(folderPath.parent_path(), ec);

	const std::string content = std::format(
		"#COMMAND __RIVAL__\n"
		"#MAXTRACKS {}\n"
		"#CATEGORY ライバルフォルダ\n"
		"#TITLE {}\n"
		"#INFORMATION_A {}のプレイした曲を表示します\n"
		"#INFORMAION_B\n",
		rivalId,
		name,
		name
	);
	const std::string encoded = utf2ansi(content, 932);

	std::ofstream out(folderPath, std::ios::binary);
	if (!out) {
		return false;
	}
	out.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
	return static_cast<bool>(out);
}

static bool WriteCustomIRRivalArtifacts(
	const std::filesystem::path& rivalDirectory,
	int rivalId,
	const std::string& name,
	const std::vector<openlr2::IRRivalScore>& scores
) {
	const auto dbPath = rivalDirectory / std::format("{}.db", rivalId);
	const auto folderPath = rivalDirectory / std::format("{}.lr2folder", rivalId);
	if (!WriteCustomIRRivalDb(dbPath, scores)) {
		return false;
	}
	if (!WriteCustomIRRivalLr2folder(folderPath, rivalId, name)) {
		return false;
	}
	return true;
}

// All held std::future are automatically awaited on.
// Can hang for up to 15 minutes if score sending fails time and time again...
CUSTOMIR_MANAGER::~CUSTOMIR_MANAGER() = default;

std::optional<std::filesystem::path> CUSTOMIR_MANAGER::RivalPath(int rivalId) const {
	const auto it = std::ranges::find(mRivalPaths, rivalId, &std::pair<int, std::filesystem::path>::first);
	if (it == mRivalPaths.end()) return std::nullopt;
	return it->second;
}

std::span<const std::pair<int, std::filesystem::path>> CUSTOMIR_MANAGER::RivalEntries() const {
	return mRivalPaths;
}

template<class T>
static void cleanUpOldFutures(std::vector<T>& futures) {
	std::vector<int> finishedThreads;
	for (const auto& [i, it] : std::views::enumerate(futures)) {
		if (it.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
			finishedThreads.push_back(static_cast<int>(i));
		}
	}
	std::ranges::reverse(finishedThreads);
	for (auto i : finishedThreads) {
		futures.erase(futures.begin() + i);
	}
}

static void SendScoreWithBlockingRetry(CustomIR& ir, const IRScoreV1& scoreV1) {
	constexpr int tryMax = 6;
	int tryCount = 1;
	while (tryCount <= tryMax) {
		switch (ir.SendScore(scoreV1)) {
		case SendScoreStatus::Fail:
			OverlayNotification("'%s' failed to submit score\n", ir.Name().c_str());
			return;
		case SendScoreStatus::Ok:
			return;
		case SendScoreStatus::Retry:
			std::this_thread::sleep_for(std::chrono::seconds(2 << (2 * tryCount - 1)));
			tryCount++;
			break;
		}
	}
	OverlayNotification("'%s' failed to submit score after %d attempts\n", ir.Name().c_str(), tryCount);
}
static void SendScoreMultiplexed(std::vector<std::future<void>>& mSendThreads, const IRScoreV1& scoreV1, const std::vector<std::shared_ptr<CustomIR>>& irs) {
	cleanUpOldFutures(mSendThreads);
	mSendThreads.reserve(mSendThreads.size() + irs.size());
	for (const auto& ir : irs) {
		mSendThreads.push_back(std::async(
					std::launch::async,
					[](std::shared_ptr<CustomIR> ir, IRScoreV1 score){ SendScoreWithBlockingRetry(*ir, score); },
					ir,
					scoreV1));
	}
}

void CUSTOMIR_MANAGER::Initialize(const std::filesystem::path& directory, std::string displayIr) {
	mDisplayIr = std::move(displayIr);
	for (auto& dir : std::filesystem::directory_iterator(directory)) {
		if (!dir.is_directory()) {
			ErrorLogFmtAdd("'%s' skipped for loading custom IR module, not a directory\n", dir.path().string().c_str());
			continue;
		}
		auto& ir = *mModules.emplace_back(std::make_shared<CustomIR>(dir));
		if (!ir.DidInitializeSuccessfully()) {
			mModules.pop_back();
			ErrorLogFmtAdd("'%s' no valid CustomIR module found\n", dir.path().string().c_str());
			continue;
		}
		if (std::ranges::contains(std::ranges::subrange(mModules.begin(), mModules.end() - 1), ir.Name(), &CustomIR::Name)) {
			ErrorLogFmtAdd("'%s' IR module with such name has already been loaded\n", ir.Name().c_str());
			mModules.pop_back();
			continue;
		}
	}

	std::string allModules;
	{
		bool any = false;
		for (auto& m : mModules) {
			allModules += m->Name();
			allModules += ';';
			any = true;
		}
		if (any)
			allModules.pop_back();
	}
	if (std::ranges::contains(mModules, mDisplayIr, &CustomIR::Name)) {
		ErrorLogFmtAdd("Using '%s' as the display IR out of the list: %s\n", mDisplayIr.c_str(), allModules.c_str());
	} else {
		ErrorLogFmtAdd("Selected display IR '%s' was not found in the module list: %s\n", mDisplayIr.c_str(), allModules.c_str());
	}
}

std::vector<std::pair<std::string_view, std::future<bool>>> CUSTOMIR_MANAGER::Login()
{
	std::vector<std::pair<std::string_view, std::future<bool>>> results;
	results.reserve(mModules.size());
	for(auto& ir : mModules)
		results.emplace_back(ir->Name(), std::async(std::launch::async, &CustomIR::Login, &*ir));
	return results;
}

bool CUSTOMIR_MANAGER::IsDisplayIrOnline() const {
	const auto irIt = std::ranges::find(mModules, mDisplayIr, &CustomIR::Name);
	if (irIt == mModules.end()) { return false; }
	return (*irIt)->DidLoginSuccessfully();
}

void CUSTOMIR_MANAGER::SwitchToNextDisplayIr() {
	auto irIt = std::ranges::find(mModules, mDisplayIr, &CustomIR::Name);
	if(irIt != mModules.end())
		irIt++;
	if(irIt == mModules.end())
		irIt = mModules.begin();
	if(irIt != mModules.end())
		mDisplayIr = (*irIt)->Name();
}
void CUSTOMIR_MANAGER::SwitchToPreviousDisplayIr() {
	auto modules = std::views::reverse(mModules);
	auto irIt = std::ranges::find(modules, mDisplayIr, &CustomIR::Name);
	if(irIt != modules.end())
		irIt++;
	if(irIt == modules.end())
		irIt = modules.begin();
	if(irIt != modules.end())
		mDisplayIr = (*irIt)->Name();
}

bool CUSTOMIR_MANAGER::RivalSyncBatch::HasTasks() const {
	return std::ranges::any_of(providers, [](const RivalSyncProvider& p) { return !p.tasks.empty(); });
}

CUSTOMIR_MANAGER::RivalSyncBatch CUSTOMIR_MANAGER::SyncRivals() {
	RivalSyncBatch batch{};
	mRivalPaths.clear();
	mDisplayRivalActive = false;

	for (const auto& ir : mModules) {
		if (!ir->DidLoginSuccessfully()) continue;

		openlr2::IRRivalListResult list{};
		switch (ir->GetRivals(list)) {
		case openlr2::GetStatus::Ok:
			break;
		case openlr2::GetStatus::Retry:
			OverlayNotification("'%s' GetRivals retry ignored\n", ir->Name().c_str());
			continue;
		case openlr2::GetStatus::Fail:
		default:
			if (ir->Name() == mDisplayIr) {
				OverlayNotification("'%s' GetRivals failed - falling back to legacy rival\n", ir->Name().c_str());
			}
			continue;
		}

		RivalSyncProvider provider{};
		provider.providerName = ir->Name();
		provider.listOk = true;
		const std::filesystem::path rivalDirectory = CustomIRRivalDirectory(provider.providerName);
		std::error_code ec;
		std::filesystem::create_directories(rivalDirectory, ec);
		provider.tasks.reserve(list.rivals.size());
		for (const auto& entry : list.rivals) {
			if (entry.id < 1) continue;
			const uint64_t lastUpdateHint = CustomIRRivalLastUpdateHint(rivalDirectory, entry.id);

			provider.tasks.push_back(RivalSyncTask{
				.name = entry.name,
				.result = std::async(std::launch::async, [ir, id = entry.id, lastUpdateHint]() -> std::optional<std::vector<openlr2::IRRivalScore>> {
					std::vector<openlr2::IRRivalScore> scores;
					const auto syncStatus = ir->SyncRivalScores(id, lastUpdateHint, scores);
					if (syncStatus != openlr2::GetStatus::Ok) {
						ErrorLogFmtAdd("SyncRivalScores %s for %s id=%d\n",
							syncStatus == openlr2::GetStatus::Retry ? "retry ignored" : "failed",
							ir->Name().c_str(),
							id);
						return std::nullopt;
					}
					return scores;
				}),
				.id = entry.id,
			});
		}
		batch.providers.push_back(std::move(provider));
	}

	if (batch.providers.empty()) {
		ErrorLogAdd("CustomIR rival sync skipped: no logged-in CustomIR with rivals\n");
	}
	return batch;
}

bool CUSTOMIR_MANAGER::ApplyRivalSyncResults(RivalSyncBatch& sync) {
	mRivalPaths.clear();
	mDisplayRivalActive = false;
	cleanUpOldFutures(mDiscardedRivalSyncFutures);

	bool displayListOk = false;
	int displayCount = 0;
	for (auto& provider : sync.providers) {
		if (!provider.listOk) continue;

		const bool isDisplay = provider.providerName == mDisplayIr;
		if (isDisplay) displayListOk = true;

		const std::filesystem::path rivalDirectory = CustomIRRivalDirectory(provider.providerName);
		int providerCount = 0;
		for (auto& task : provider.tasks) {
			if (!task.result.valid()) continue;

			// Soft skip: do not block on unfinished downloads; park like discarded result-IR futures.
			if (task.result.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
				mDiscardedRivalSyncFutures.push_back(std::move(task.result));
				continue;
			}

			std::optional<std::vector<openlr2::IRRivalScore>> scores = task.result.get();
			if (!scores) continue;

			if (!WriteCustomIRRivalArtifacts(rivalDirectory, task.id, task.name, *scores)) {
				ErrorLogFmtAdd("CustomIR rival write failed for %s id=%d\n", provider.providerName.c_str(), task.id);
				continue;
			}

			const std::filesystem::path rivalPath = rivalDirectory / std::to_string(task.id);
			if (isDisplay) {
				mRivalPaths.emplace_back(task.id, rivalPath);
				++displayCount;
			}
			++providerCount;
			ErrorLogFmtAdd("CustomIR rival ready: %s %d (%s, scores=%zu)\n",
				provider.providerName.c_str(), task.id, task.name.c_str(), scores->size());
		}
		ErrorLogFmtAdd("CustomIR rival sync wrote %d rivals for %s%s\n",
			providerCount, provider.providerName.c_str(), isDisplay ? " (display)" : "");
	}

	mDisplayRivalActive = displayListOk;
	if (displayListOk) {
		ErrorLogFmtAdd("CustomIR rival source active (%d rivals)\n", displayCount);
	}
	return displayListOk;
}

std::string CUSTOMIR_MANAGER::GetWebRankingUrl(const char* songHash) const {
	const auto irIt = std::ranges::find(mModules, mDisplayIr, &CustomIR::Name);
	if (irIt == mModules.end()) { return ""; }
	return (*irIt)->GetWebRankingUrl(songHash);
}

std::optional<openlr2::IRGhostResult> CUSTOMIR_MANAGER::TryGetTargetInfo(const char* songmd5, int mode, int targetPlayerId) {
	const auto irIt = std::ranges::find(mModules, mDisplayIr, &CustomIR::Name);
	if (irIt == mModules.end()) { return std::nullopt; }

	openlr2::GhostMode ghostMode{};
	switch (mode) {
	case 0: ghostMode = openlr2::GhostMode::Target; break;
	case 6: ghostMode = openlr2::GhostMode::Top; break;
	case 7: ghostMode = openlr2::GhostMode::Next; break;
	case 8: ghostMode = openlr2::GhostMode::Average; break;
	default:
		ErrorLogFmtAdd("Invalid ghost mode: %d\n", mode);
		return std::nullopt;
	}

	openlr2::IRGhostResult result{};
	switch ((*irIt)->GetGhost(songmd5, ghostMode, targetPlayerId, result)) {
	case openlr2::GetStatus::Ok:
		if (ghostMode == openlr2::GhostMode::Average && result.averageExscore <= 0) {
			ErrorLogAdd("CustomIR BUG: invalid averageExscore\n");
			return std::nullopt;
		}
		return result;
	case openlr2::GetStatus::Retry:
		OverlayNotification("'%s' failed to get ghost data - ignoring retry\n", (*irIt)->Name().c_str());
		return std::nullopt;
	case openlr2::GetStatus::Fail:
		OverlayNotification("'%s' failed to get ghost data\n", (*irIt)->Name().c_str());
		return std::nullopt;
	}
	ErrorLogAdd("CustomIR BUG: invalid GetGhost return value\n");
	return std::nullopt;
}

struct IRScoreInternal {
	struct SONG {
		std::string hash;
		std::string title;
		std::string subtitle;
		std::string genre;
		std::string artist;
		std::string subartist;
		int maxBPM{};
		int minBPM{};
		int longnote{};
		int random{};
		int judge{};
		int courseStageCount{};
		int courseType{};
	} song{};
	struct SETTINGS {
		int gaugeType{};
		std::array<int, PLAYER_MAX> random{};
		bool autokey{};
		std::array<bool, PLAYER_MAX> assist{};
		bool dpFlip{};
		int hsfix{};
		std::array<int, PLAYER_MAX> randSC{};
		std::array<int, PLAYER_MAX> randFix{};
		int m_softlanding{};
		int m_addmine{};
		int m_addlong{};
		int m_earthquake{};
		int m_tornado{};
		int m_superloop{};
		int m_gambol{};
		int m_char{};
		int m_heartbeat{};
		int m_loudness{};
		int m_addnote{};
		int m_nabeatsu{};
		int m_accel{};
		int m_sincurve{};
		int m_wave{};
		int m_spiral{};
		int m_sidejump{};
		bool m_isExtra{};
		int m_extra{};
		bool m_isLunaris{};
		bool m_gas{};
		int gomiscore{};
		bool disableCurSpeedChange{};
	} settings{};
	struct STATE {
		int player{};
		int keymode{};
		int randomseed{};
		double freqSpeedMultiplier{};
		double song_runtime{};
		char isNosave{};
		char isForceEasy{};
		char isCourse{};
		int courseStageNow{};
		int notes_total{};
	} state{};
	struct JUDGEMENTS {
		unsigned int epg{};
		unsigned int lpg{};
		unsigned int egr{};
		unsigned int lgr{};
		unsigned int egd{};
		unsigned int lgd{};
		unsigned int ebd{};
		unsigned int lbd{};
		unsigned int epr{};
		unsigned int lpr{};
		unsigned int cb{};
		unsigned int fast{};
		unsigned int slow{};
		unsigned int notes_played{};
		unsigned int notes_total{};
	};
	JUDGEMENTS judgements_total{};
	std::array<JUDGEMENTS, 20> judgements_column{};
	unsigned int max_combo{};
	std::array<double, 6> HP{};
	int gaugeType{};
	int moneyscore{};
	int exscore{};
	double rate{};
	int clearType{};
	int inputType{};
	int songPlayLevel{};
	std::string ghostData;
	struct GRAPHDATA {
		std::array<std::array<int, 1000>, 6> hp{};
		std::array<int, 1000> combo{};
		std::array<int, 1000> exscore{};
		std::array<int, 1000> rate{};
	} graphs{};
	int pbClear{};
	int pbClearDb{};
	int pbClearEx{};
	int pbClearSd{};
	int pbClearCount{};
	int pbFailCount{};
	int pbMinBp{};
	int pbRseed{};
	int pbStatGreat{};
	int pbStatPgreat{};
	int pbStatGood{};
	int pbStatBad{};
	int pbStatPoor{};
	int pbStatMaxcombo{};
	int pbTotalNotes{};
	int pbGauge{};
	int pbRandom1{};
	int pbRandom2{-1};
	int pbDpFlip{-1};
	unsigned int pbOptionHistory{};
	bool isNosend{};

	IRScoreInternal(game& game, sqlite3* sql, int player, std::string ghost);
	void MakeScoreV1(IRScoreV1& scoreOut) const;
};

void IRScoreInternal::MakeScoreV1(IRScoreV1& scoreOut) const {
	scoreOut.song.hash = song.hash;
	scoreOut.song.title = song.title;
	scoreOut.song.subtitle = song.subtitle;
	scoreOut.song.genre = song.genre;
	scoreOut.song.artist = song.artist;
	scoreOut.song.subartist = song.subartist;
	scoreOut.song.maxBPM = song.maxBPM;
	scoreOut.song.minBPM = song.minBPM;
	scoreOut.song.longnote = song.longnote;
	scoreOut.song.random = song.random;
	scoreOut.song.judge = song.judge;
	scoreOut.song.courseStageCount = song.courseStageCount;
	scoreOut.song.courseType = song.courseType;

	scoreOut.pbClear = pbClear;
	scoreOut.pbClearDb = pbClearDb;
	scoreOut.pbClearEx = pbClearEx;
	scoreOut.pbClearSd = pbClearSd;
	scoreOut.pbClearCount = pbClearCount;
	scoreOut.pbFailCount = pbFailCount;
	scoreOut.pbMinBp = pbMinBp;
	scoreOut.pbRseed = pbRseed;
	scoreOut.pbStatPgreat = pbStatPgreat;
	scoreOut.pbStatGreat = pbStatGreat;
	scoreOut.pbStatGood = pbStatGood;
	scoreOut.pbStatBad = pbStatBad;
	scoreOut.pbStatPoor = pbStatPoor;
	scoreOut.pbTotalNotes = pbTotalNotes;
	scoreOut.pbStatMaxcombo = pbStatMaxcombo;
	scoreOut.pbGauge = pbGauge;
	scoreOut.pbRandom1 = pbRandom1;
	scoreOut.pbRandom2 = pbRandom2;
	scoreOut.pbDpFlip = pbDpFlip;
	scoreOut.pbOptionHistory = pbOptionHistory;

	scoreOut.isNosend = isNosend;

	scoreOut.settings.gaugeOption = settings.gaugeType;
	for (int p : { PLAYER_1, PLAYER_2})
		scoreOut.settings.random[p] = settings.random[p];
	scoreOut.settings.autokey = (int)settings.autokey;
	for (int p : { PLAYER_1, PLAYER_2})
		scoreOut.settings.assist[p] = settings.assist[p];
	scoreOut.settings.dpflip = settings.dpFlip;
	scoreOut.settings.hsfix = settings.hsfix;
	for (int p : { PLAYER_1, PLAYER_2}) {
		scoreOut.settings.randSC[p] = settings.randSC[p];
		scoreOut.settings.randFix[p] = settings.randFix[p];
	}
	scoreOut.settings.m_softlanding = settings.m_softlanding;
	scoreOut.settings.m_addmine = settings.m_addmine;
	scoreOut.settings.m_addlong = settings.m_addlong;
	scoreOut.settings.m_earthquake = settings.m_earthquake;
	scoreOut.settings.m_tornado = settings.m_tornado;
	scoreOut.settings.m_superloop = settings.m_superloop;
	scoreOut.settings.m_gambol = settings.m_gambol;
	scoreOut.settings.m_char = settings.m_char;
	scoreOut.settings.m_heartbeat = settings.m_heartbeat;
	scoreOut.settings.m_loudness = settings.m_loudness;
	scoreOut.settings.m_addnote = settings.m_addnote;
	scoreOut.settings.m_nabeatsu = settings.m_nabeatsu;
	scoreOut.settings.m_accel = settings.m_accel;
	scoreOut.settings.m_sincurve = settings.m_sincurve;
	scoreOut.settings.m_wave = settings.m_wave;
	scoreOut.settings.m_spiral = settings.m_spiral;
	scoreOut.settings.m_sidejump = settings.m_sidejump;
	scoreOut.settings.is_extra = (int)settings.m_isExtra;
	scoreOut.settings.m_extra = settings.m_extra;
	scoreOut.settings.m_lunaris = (char)settings.m_isLunaris;
	scoreOut.settings.m_gas = settings.m_gas;
	scoreOut.settings.gomiscore = settings.gomiscore;
	scoreOut.settings.disablecurspeedchange = (int)settings.disableCurSpeedChange;

	scoreOut.state.player = state.player;
	scoreOut.state.keymode = state.keymode;
	scoreOut.state.randomseed = state.randomseed;
	scoreOut.state.freqSpeedMultiplier = state.freqSpeedMultiplier;
	scoreOut.state.song_runtime = state.song_runtime;
	scoreOut.state.isNosave = state.isNosave;
	scoreOut.state.isForceEasy = state.isForceEasy;
	scoreOut.state.isCourse = state.isCourse;
	scoreOut.state.courseStageNow = state.courseStageNow;
	scoreOut.state.notes_total = state.notes_total;

	auto judgements_assign = [](IRScoreV1::JUDGEMENTS& out, const IRScoreInternal::JUDGEMENTS& in) {
		out.epg = in.epg;
		out.lpg = in.lpg;
		out.egr = in.egr;
		out.lgr = in.lgr;
		out.egd = in.egd;
		out.lgd = in.lgd;
		out.ebd = in.ebd;
		out.lbd = in.lbd;
		out.epr = in.epr;
		out.lpr = in.lpr;
		out.cb = in.cb;
		out.fast = in.fast;
		out.slow = in.slow;
		out.notes_played = in.notes_played;
		out.notes_total = in.notes_total;
	};
	judgements_assign(scoreOut.judgements_total, judgements_total);
	for (std::size_t i = 0; i < scoreOut.judgements_column.size(); i++) {
		judgements_assign(scoreOut.judgements_column[i], judgements_column[i]);
	}
	scoreOut.max_combo = max_combo;
	scoreOut.HP = HP;
	scoreOut.gaugeType = gaugeType;
	scoreOut.moneyscore = moneyscore;
	scoreOut.exscore = exscore;
	scoreOut.rate = rate;
	scoreOut.clearType = clearType;
	scoreOut.inputType = inputType;

	scoreOut.graphs.hp = graphs.hp;
	scoreOut.graphs.combo = graphs.combo;
	scoreOut.graphs.exscore = graphs.exscore;
	scoreOut.graphs.rate = graphs.rate;
	scoreOut.ghostData = ghostData;
	scoreOut.songPlayLevel = songPlayLevel;
}

static std::optional<openlr2::Gauge> convertOpBestGauge(int d)
{
	switch(d)
	{
	case OPTION_GAUGE_GROOVE: return openlr2::Gauge::Groove;
	case OPTION_GAUGE_HARD: return openlr2::Gauge::Survival;
	case OPTION_GAUGE_DEATH: return openlr2::Gauge::Death;
	case OPTION_GAUGE_EASY: return openlr2::Gauge::Easy;
	case OPTION_GAUGE_PATTACK: return openlr2::Gauge::PAttack;
	case OPTION_GAUGE_GATTACK: return openlr2::Gauge::GAttack;
	default: return std::nullopt;
	}
}

static std::optional<openlr2::Random> convertOpBestRandom(int d)
{
	switch(d)
	{
	case OPTION_RANDOM_OFF: return openlr2::Random::No;
	case OPTION_RANDOM_MIRROR: return openlr2::Random::Mirror;
	case OPTION_RANDOM_RANDOM: return openlr2::Random::Random;
	case OPTION_RANDOM_SRANDOM: return openlr2::Random::SRandom;
	case OPTION_RANDOM_SCATTER: return openlr2::Random::Scatter;
	case OPTION_RANDOM_CONVERGE: return openlr2::Random::Converge;
	default: return std::nullopt;
	}
}

IRScoreInternal::IRScoreInternal(game& game, sqlite3* sql, int _player, std::string ghost)
{
	const SONGDATA& curSong = game.sSelect.bmsList[game.sSelect.cur_song];
	bool courseSong = (game.gameplay.courseType == 0 || game.gameplay.courseType == 2) && game.procSelecter != SCENE_COURSERESULT;
	bool courseScore = game.procSelecter == SCENE_COURSERESULT;
	auto imbueSongData = [this, courseScore](const SONGDATA& songData) {
		song.hash = songData.hash.body;
		song.title = songData.title.body;
		song.subtitle = songData.subtitle.body;
		song.genre = songData.genre.body;
		song.artist = songData.artist.body;
		song.subartist = songData.subartist.body;
		song.maxBPM = songData.maxBPM;
		song.minBPM = songData.minBPM;
		song.longnote = songData.longnote;
		song.random = songData.random;
		song.judge = songData.judge;
		songPlayLevel = songData.level;

		pbClear = songData.mybest.clear;
		pbClearDb = songData.mybest.clear_db;
		pbClearEx = songData.mybest.clear_ex;
		pbClearSd = songData.mybest.clear_sd;
		pbClearCount = songData.mybest.clearcount;
		pbFailCount = songData.mybest.failcount;
		pbMinBp = songData.mybest.minbp;
		pbRseed = songData.mybest.rseed;
		pbStatBad = songData.mybest.stat_bad;
		pbStatGood = songData.mybest.stat_good;
		pbStatGreat = songData.mybest.stat_great;
		pbStatMaxcombo = songData.mybest.stat_maxcombo;
		pbStatPgreat = songData.mybest.stat_pgreat;
		pbStatPoor = songData.mybest.stat_poor;
		pbTotalNotes = songData.mybest.total_notes;
		pbGauge = static_cast<int>(convertOpBestGauge(songData.mybest.op_best % 10)
									   .or_else([&]() -> std::optional<openlr2::Gauge> {
										   ErrorLogFmtAdd("BUG: bad gauge in op_best %d", songData.mybest.op_best);
										   return std::nullopt;
									   })
									   .value_or(openlr2::Gauge::Unknown));
		pbRandom1 = static_cast<int>(convertOpBestRandom((songData.mybest.op_best / 10) % 10)
										 .or_else([&]() -> std::optional<openlr2::Random> {
											 ErrorLogFmtAdd("BUG: bad random 1 in op_best %d", songData.mybest.op_best);
											 return std::nullopt;
										 })
										 .value_or(openlr2::Random::No));
		if(songData.keymode >= 10)
		{
			pbRandom2 =
				static_cast<int>(convertOpBestRandom((songData.mybest.op_best / 100) % 10)
									 .or_else([&]() -> std::optional<openlr2::Random> {
										 ErrorLogFmtAdd("BUG: bad random 2 in op_best %d", songData.mybest.op_best);
										 return std::nullopt;
									 })
									 .value_or(openlr2::Random::No));
			pbDpFlip = (songData.mybest.op_best / 1000) % 10;
		}
		pbOptionHistory = songData.mybest.op_history;

		isNosend |= courseScore && songData.courseIR == 0;
	};
	if (courseSong) {
		SONGDATA songData;
		GetSongData(curSong.courseHash[game.gameplay.courseStageNow].body, &songData, sql, &game.sSelect);
		imbueSongData(songData);
	}
	else {
		song.courseStageCount = curSong.courseStageCount;
		song.courseType = curSong.courseType;
		imbueSongData(curSong);
	}
	gameplay& gameplay = game.gameplay;
	const CONFIG_PLAY& cfg = gameplay.actualPlayConfigCopyForResultIr ? *gameplay.actualPlayConfigCopyForResultIr : game.config.play;
	settings.gaugeType = cfg.gaugeType[_player];
	settings.random[PLAYER_1] = cfg.random[PLAYER_1];
	settings.random[PLAYER_2] = cfg.random[PLAYER_2];
	settings.autokey = cfg.autokey;
	settings.assist[PLAYER_1] = cfg.assist[PLAYER_1];
	settings.assist[PLAYER_2] = cfg.assist[PLAYER_2];
	settings.dpFlip = cfg.dpFlip;
	settings.hsfix = cfg.hsfix;
	settings.randSC[PLAYER_1] = cfg.randSC[PLAYER_1];
	settings.randSC[PLAYER_2] = cfg.randSC[PLAYER_2];
	settings.randFix[PLAYER_1] = cfg.randFix[PLAYER_1];
	settings.randFix[PLAYER_2] = cfg.randFix[PLAYER_2];
	settings.m_softlanding = cfg.m_softlanding;
	settings.m_addmine = cfg.m_addmine;
	settings.m_addlong = cfg.m_addlong;
	settings.m_earthquake = cfg.m_earthquake;
	settings.m_tornado = cfg.m_tornado;
	settings.m_superloop = cfg.m_superloop;
	settings.m_gambol = cfg.m_gambol;
	settings.m_char = cfg.m_char;
	settings.m_heartbeat = cfg.m_heartbeat;
	settings.m_loudness = cfg.m_loudness;
	settings.m_addnote = cfg.m_addnote;
	settings.m_nabeatsu = cfg.m_nabeatsu;
	settings.m_accel = cfg.m_accel;
	settings.m_sincurve = cfg.m_sincurve;
	settings.m_wave = cfg.m_wave;
	settings.m_spiral = cfg.m_spiral;
	settings.m_sidejump = cfg.m_sidejump;
	settings.m_isExtra = cfg.m_isExtra;
	settings.m_extra = cfg.m_extra;
	settings.m_isLunaris = cfg.m_isLunaris;
	settings.m_gas = cfg.m_gas;
	settings.gomiscore = cfg.gomiscore;
	settings.disableCurSpeedChange = cfg.disableCurSpeedChange;

	state.player = _player;
	state.keymode = gameplay.keymode;
	state.randomseed = gameplay.randomseed;
	state.freqSpeedMultiplier = gameplay.freqSpeedMultiplier;
	if (!courseScore) state.song_runtime = gameplay.song_runtime;
	state.isNosave = gameplay.isNosave;
	state.isForceEasy = gameplay.isForceEasy;
	state.isCourse = gameplay.isCourse;
	state.courseStageNow = gameplay.courseStageNow;
	state.notes_total = gameplay.player[_player].totalnotes;

	PLAYERSTATUS& player = gameplay.player[_player];
	auto judgements_assign = [](IRScoreInternal::JUDGEMENTS& out, const EXTENDEDPLAYERSTATS& in) {
		out.epg = in.epg;
		out.lpg = in.lpg;
		out.egr = in.egr;
		out.lgr = in.lgr;
		out.egd = in.egd;
		out.lgd = in.lgd;
		out.ebd = in.ebd;
		out.lbd = in.lbd;
		out.epr = in.epr;
		out.lpr = in.lpr;
		out.cb = in.cb;
		out.fast = in.fast;
		out.slow = in.slow;
		out.notes_played = in.noteCount;
		};
	if (!courseScore) {
		judgements_assign(judgements_total, player.extendedStats);
		judgements_total.notes_total = state.notes_total;
		for (std::size_t i = 0; i < judgements_column.size(); i++) {
			judgements_assign(judgements_column[i], player.extendedColumnStats[i]);
			judgements_column[i].notes_total = gameplay.bmsobj_note[i].count;
		}
	}
	else {
		judgements_assign(judgements_total, player.extendedStatsCourse);
		judgements_total.notes_total = state.notes_total;
		for (std::size_t i = 0; i < judgements_column.size(); i++) {
			judgements_assign(judgements_column[i], player.extendedColumnStatsCourse[i]);
			judgements_column[i].notes_total = gameplay.bmsobj_note[i].count;
		}
	}
	max_combo = player.max_combo;
	HP = player.HP;
	gaugeType = player.gaugeType;
	if (!courseScore) moneyscore = player.score;
	exscore = player.exscore;
	rate = player.rate;
	clearType = player.clearType;
	inputType = DetermineResultPlayDevice(&game.KeyInput);

	if (!courseScore) {
		::GRAPHDATA& statgraph = gameplay.statgraph[_player];

		graphs.hp = statgraph.hp;

		static_assert(sizeof(statgraph.combo) == sizeof(graphs.combo));
		std::ranges::copy(statgraph.combo, graphs.combo.begin());

		static_assert(sizeof(statgraph.exscore) == sizeof(graphs.exscore));
		std::ranges::copy(statgraph.exscore, graphs.exscore.begin());

		static_assert(sizeof(gameplay.rategraph[_player].val) == sizeof(graphs.rate));
		std::ranges::copy(gameplay.rategraph[_player].val, graphs.rate.begin());

		ghostData = std::move(ghost);
		if (ghostData.empty()) {
			ErrorLogAdd("BUG: empty ghost on non-course score\n");
		}
	}
}

std::optional<openlr2::IRRankResult> CUSTOMIR_MANAGER::RestoreCachedRank(const char* songmd5) {
	const auto irIt = std::ranges::find(mModules, mDisplayIr, &CustomIR::Name);
	if (irIt == mModules.end()) { return std::nullopt; }
	const auto ir = *irIt;

	openlr2::IRRankResult out{};
	switch(ir->RestoreCachedRank(songmd5, out)) {
	case openlr2::GetStatus::Ok: return out;
	case openlr2::GetStatus::Retry:
		OverlayNotification("'%s' failed to get result rank - ignoring retry\n", ir->Name().c_str());
		return std::nullopt;
	case openlr2::GetStatus::Fail:
		OverlayNotification("'%s' failed to get result rank\n", ir->Name().c_str());
		return std::nullopt;
	}
	ErrorLogAdd("CustomIR BUG: invalid RestoreCachedRank return value\n");
	return std::nullopt;
}

static std::optional<CUSTOMIR_MANAGER::IRRankResult> ResultIrAsync(std::shared_ptr<CustomIR> ir, IRScoreV1 score) {
	SendScoreWithBlockingRetry(*ir, score);

	std::optional<CUSTOMIR_MANAGER::IRRankResult> out{{openlr2::IRRankResult{}, ir->Name(), score.song.hash}};
	switch (ir->GetResultRank(score.song.hash.c_str(), out->result)) {
	case openlr2::GetStatus::Ok: return out;
	case openlr2::GetStatus::Retry:
		OverlayNotification("'%s' failed to get result rank - ignoring retry\n", ir->Name().c_str());
		return std::nullopt;
	case openlr2::GetStatus::Fail:
		OverlayNotification("'%s' failed to get result rank\n", ir->Name().c_str());
		return std::nullopt;
	}
	ErrorLogAdd("CustomIR BUG: invalid GetResultRank return value\n");
	return std::nullopt;
}
void CUSTOMIR_MANAGER::BeginResultIr(game& game, sqlite3* sql, int player, std::string ghost) {
	if (mModules.empty()) {
		game.gameplay.actualPlayConfigCopyForResultIr.reset();
		return;
	}

	IRScoreInternal internal{ game, sql, player, std::move(ghost) };
	IRScoreV1 scoreV1;
	internal.MakeScoreV1(scoreV1);
	game.gameplay.actualPlayConfigCopyForResultIr.reset();

	SendScoreMultiplexed(
			mSendThreads, scoreV1,
			mModules | std::views::filter([&](const std::shared_ptr<CustomIR> &module) {
				return module->Name() != mDisplayIr;
				}) | std::ranges::to<std::vector>());

	const auto irIt = std::ranges::find(mModules, mDisplayIr, &CustomIR::Name);
	if (irIt == mModules.end()) {
		return;
	}
	if (mResultIrFuture.valid()) {
		mDiscardedResultIrFutures.push_back(std::move(mResultIrFuture));
	}
	cleanUpOldFutures(mDiscardedResultIrFutures);
	mResultIrFuture = std::async(std::launch::async, &ResultIrAsync, *irIt, scoreV1);
}

static void fill_ranking_player_from_customir(RANKINGPLAYER& dest, const openlr2::IRRankPlayer& src, int ranking) {
	dest.name = src.name.c_str();
	dest.comment = src.comment.c_str();
	dest.id = src.id; // TODO: actually has a different meaning, dest.id is LR2ID but src.id is custom IR's user ID
	switch (src.clear) {
	case openlr2::Lamp::NoPlay: dest.clear = 0; break;
	case openlr2::Lamp::Fail: dest.clear = 1; break;
	case openlr2::Lamp::Easy: dest.clear = 2; break;
	case openlr2::Lamp::Groove: dest.clear = 3; break;
	case openlr2::Lamp::Hard: dest.clear = 4; break;
	case openlr2::Lamp::FullCombo: dest.clear = 5; break;
	}
	dest.notes = src.notes;
	dest.combo = src.maxcombo;
	dest.pg = src.pg;
	dest.gr = src.gr;
	dest.gd = src.gd;
	dest.bd = src.bd;
	dest.pr = src.pr;
	dest.minbp = src.minbp;
	dest.playcount = src.playcount;
	dest.ranking = ranking;
	(void)src.timestamp; // TODO
	(void)src.randomLayout; // TODO
	(void)src.randomOption; // TODO
	(void)src.inputType; // TODO
	(void)src.rseed; // TODO
	(void)src.gauge; // TODO
	(void)src.dpflip; // TODO
}

void openlr2::fill_ranking_from_customir(const openlr2::IRRankResult& result, RANKING& rd) {
	rd.Init();

	if (rd.rankingMax < static_cast<int>(result.ranking.size())) {
		rd.ExpandRankingBuffer(static_cast<int>(result.ranking.size()));
	}
	for (auto [to, from, ranking] : std::views::zip(std::span(rd.ranking, rd.rankingMax), result.ranking, std::views::iota(1))) {
		fill_ranking_player_from_customir(to, from, ranking);
	}

	rd.myRanking = result.myRank;
	rd.rankingCount = result.totalPlayer;
	rd.lastupdate = std::to_string(result.lastupdate).c_str();
	rd.totalPlaycount = result.totalPlaycount;
	for (auto [to, from] : std::views::zip(rd.clearPlayers, result.clearPlayers)) {
		to = from;
	}
}

void openlr2::fill_status_from_ranking(const RANKING& rd, bool fail_in_clear_rate, STATUS& best) {
	best.IRranking = rd.myRanking;
	best.IRplayercount = rd.rankingCount;
	if (rd.rankingCount == 0) {
		best.IRclearRate = 0;
	} else {
		if (fail_in_clear_rate) {
			// fail%???? why is it inverted
			best.IRclearRate =
				static_cast<double>(rd.rankingCount + rd.clearPlayers[1] - rd.clearPlayers[0]) / rd.rankingCount;
		} else {
			// clear%
			best.IRclearRate =
				static_cast<double>(rd.clearPlayers[2] + rd.clearPlayers[3] + rd.clearPlayers[4] + rd.clearPlayers[5])
				* 100 / rd.rankingCount;
		}
	}
}
