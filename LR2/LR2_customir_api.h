#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#ifdef _WIN32
#define OLR2_IR_API __cdecl
#define OLR2_IR_EXPORT __declspec(dllexport)
#else
#define OLR2_IR_API
#define OLR2_IR_EXPORT
#endif // _WIN32

// #consumed
// You will push instances of such structs into OpenLR2-provided vectors.
// This implies that your and OpenLR2's memory allocators are compatible.

// #no-instantiate
// You may not instantiate instances of this struct.
// We may add new fields over time.
// Before accessing variables placed after the 'structSize' member, check that their offset + size lies within
// 'structSize'.
// Example:
// ```cpp
// static SendScoreStatus OLR2_IR_API SendScoreV1(const IRScoreV1& score)
// {
//   // replace songPlayLevel with whatever last member variable of the struct you are using
//   if(score.structSize < offsetof(IRScoreV1, songPlayLevel) + sizeof(decltype(IRScoreV1::songPlayLevel)))
//     return SendScoreStatus::Fail; // game version too old
//   // ...
// }
// ```

// #no-instantiate
struct IRScoreV1 {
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
		int gaugeOption{};
		std::array<int, 2> random{};
		int autokey{};
		std::array<int, 2> assist{};
		int dpflip{};
		int hsfix{};
		std::array<int, 2> randSC{};
		std::array<int, 2> randFix{};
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
		int is_extra{};
		int m_extra{};
		char m_lunaris{};
		bool m_gas{};
		int gomiscore{};
		int disablecurspeedchange{};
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
	int gaugeType{}; // NOT \ref openlr2::Gauge
	int moneyscore{};
	int exscore{};
	double rate{};
	int clearType{}; // \ref openlr2::Lamp
	int inputType{}; // NOT \ref openlr2::InputType
	struct GRAPHDATA {
		std::array<std::array<int, 1000>, 6> hp{};
		std::array<int, 1000> combo{};
		std::array<int, 1000> exscore{};
		std::array<int, 1000> rate{};
	} graphs{};
	// In LR2 ghost format. May not be present in some cases, e.g. course scores. Example: E@3ZZ.
	std::string ghostData;
	// Chart level at play time (SONGDATA::level). 0 if unknown or not applicable.
	int songPlayLevel{};
	int pbClear{}; // \ref openlr2::Lamp
	size_t structSize{sizeof(IRScoreV1)};
	// Intentionally skipped 'mybest' fields:
	// IR.* -> these don't even belong to 'mybest'
	// playcount -> use clearcount + failcount
	// rank -> use (pgreat * 2 + great) * 9 / (notes_total * 2)
	// complete -> why? (whether or not all notes were played)
	// rate -> use (pgreat * 2 + great) / (notes_played * 2) * 100 (and you get better precision too)
	// stat_exscore -> use pgreat * 2 + great
	// stat_score -> why? (moneyscore)
	int pbClearDb{}; // Double-battle \ref openlr2::Lamp
	int pbClearEx{}; // Extra \ref openlr2::Lamp
	int pbClearSd{}; // SP-to-DP and 9-to-7 \ref openlr2::Lamp
	int pbClearCount{};
	int pbFailCount{};
	int pbMinBp{};
	int pbRseed{};
	int pbStatPgreat{};
	int pbStatGreat{};
	int pbStatGood{};
	int pbStatBad{};
	int pbStatPoor{};
	int pbTotalNotes{};
	int pbStatMaxcombo{};
	int pbGauge{};	   // op_best extracted into \ref Gauge
	int pbRandom1{};   // op_best extracted into \ref Random
	int pbRandom2{-1}; // -1 if not DP, op_best extracted into \ref Random
	int pbDpFlip{-1};  // -1 if not DP, 0 or 1 otherwise // op_best extracted
	// Packed set of bits
	//
	// Clear options
	//   Groove          0x00000001U
	//   Survival        0x00000002U
	//   Sudden Death    0x00000004U
	//   Easy            0x00000008U
	//   Perfect Attack  0x00000010U
	//   Good Attack     0x00000020U
	//
	// Modifiers
	//   Normal          0x00000100U
	//   Mirror          0x00000200U
	//   Random          0x00000400U
	//   S-Random        0x00000800U
	//   Scatter         0x00001000U
	//   Converge        0x00002000U
	//
	// Effects
	//   No Effect       0x00010000U
	//   Hidden          0x00020000U
	//   Sudden          0x00040000U
	//   Hidden + Sudden 0x00080000U
	//
	// Modes
	//   Auto Scratch    0x01000000U
	//   Extra Mode      0x02000000U
	//   Double Battle   0x04000000U
	//   SP to DP        0x08000000U
	uint32_t pbOptionHistory{};
	bool isNosend{}; // Explicitly an offline score
	bool _reserved1{};
	bool _reserved2{};
	bool _reserved3{};
};

enum class SendScoreStatus: int {
	Ok = 0,
	Retry,
	Fail,
};

namespace openlr2 {

enum class Gauge : int {
	Unknown,
	Groove,
	Survival,
	Death,
	Easy,
	PAttack,
	GAttack,
};

enum class InputType : int {
	Unknown = 0,
	Keyboard,
	Controller,
	Midi,
};

enum class GhostMode : int {
	Target = 0,
	Top,
	Next,
	Average,
};

enum class Lamp : int {
	NoPlay = 0,
	Fail,
	Easy,
	Groove,
	Hard,
	FullCombo,
};

enum class Random : int {
	No = 0,
	Mirror,
	Random,
	SRandom,
	Scatter, // AKA H-Random
	Converge, // AKA All-Scratch
};

// #no-instantiate
struct IRGhostResult {
	std::string displayName;
	std::string ghostData; // \ref IRScoreV1::ghostData
	// P1 and P2 random layouts.
	// Should be 0 if the layout is not known, or the corresponding \ref randomOption is not noran, mirror, or random.
	// Examples: 1234567 54321 135792468.
	std::array<int, 2> randomLayout{};
	std::array<Random, 2> randomOption{};
	Gauge gauge{Gauge::Unknown};
	// LR2 rseed. If not known, the layout from \ref randomLayout can be used instead.
	// -1 if unknown, 0-0x7ffe otherwise.
	int rseed{-1};
	bool dpflip{};
	bool reserved1{};
	bool reserved2{};
	bool reserved3{};
	int averageExscore{}; // Only used if \ref GhostMode == \ref GhostMode::Average.
	size_t structSize{sizeof(IRGhostResult)};
};

// #consumed
struct IRRankPlayer {
	std::string name; // Display name of the user
	std::string comment; // User-defined comment of the score
	uint64_t timestamp{}; // Seconds since Unix Epoch or 0 if unknown
	// P1 and P2 random layouts.
	// Should be 0 if the layout is not known, or the corresponding \ref randomOption is not noran, mirror, or random.
	// Examples: 1234567 54321 135792468.
	std::array<int, 2> randomLayout{};
	std::array<Random, 2> randomOption{};
	InputType inputType{InputType::Unknown};
	int id{}; // Numeric ID of the user
	int playcount{};
	Lamp clear{};
	int notes{}; // Amount of notes in the chart (TODO: allow 0 for such case?) or chart variation if the chart is affected by #RANDOM
	int maxcombo{};
	int pg{};
	int gr{};
	int gd{};
	int bd{};
	int pr{};
	int minbp{};
	Gauge gauge{Gauge::Unknown};
	// LR2 rseed. If not known, the layout from \ref randomLayout can be used instead.
	// -1 if unknown, 0-0x7ffe otherwise.
	int rseed{-1};
	bool dpflip{};
	bool reserved1{};
	bool reserved2{};
	bool reserved3{};
	uint64_t reserved4{};
	uint64_t reserved5{};
	uint64_t reserved6{};
	uint64_t reserved7{};
};

// #no-instantiate
struct IRRankResult {
	// The leaderboard. Top X players, usually 999.
	// Must be sorted by exscore in descending order.
	std::vector<IRRankPlayer> ranking;
	std::array<int, 6> clearPlayers{};
	// Seconds since Unix Epoch.
	// When the data was fetched, can be used to display how fresh the data is.
	uint64_t lastupdate{};
	// Current player's position in the leaderboard. Separate parameter since it may be outside of \ref ranking.
	int myRank{};
	int reserved{};
	int totalPlayer{};
	int totalPlaycount{};
	size_t structSize{sizeof(IRRankResult)};
};

enum class GetStatus: int {
	Ok = 0,
	Retry,
	Fail,
};

// #consumed
struct IRRivalInfo {
	int id{};
	std::string name;
};

// #no-instantiate
struct IRRivalListResult {
	std::vector<IRRivalInfo> rivals;
	uint64_t fetched_at{};
	size_t structSize{sizeof(IRRivalListResult)};
};

// #consumed
// One rival score row. Field names match legacy LR2IR XML / Stellaverse JSON.
struct IRRivalScore {
	std::string hash;
	int clear{};
	int notes{};
	int combo{};
	int pg{};
	int gr{};
	int gd{};
	int bd{};
	int pr{};
	int minbp{};
	int option{};
	uint64_t lastupdate{};
};

} // namespace openlr2

// #no-instantiate
struct MethodTable {
	// Mandatory method. Module name must be unique among loaded modules.
	const char*(OLR2_IR_API* GetName)() = nullptr;
	// Maybe parse some configuration file there, and perform URL request to your IR for login.
	// This method is ran at game initialization synchronously.
	// Can be used for general initialization.
	bool(OLR2_IR_API* LoginV1)() = nullptr;
	// Ran on its own thread at score result, both for normal plays and courses.
	// This is called even with scores that wouldn't be sent to LR2IR or saved to the score.db, it's up to the module to
	// filter them.
	// For soft errors, SendScore should return SendScoreStatus::Retry. The game will retry calling a sensible amount
	// times with a backoff then.
	SendScoreStatus(OLR2_IR_API* SendScoreV1)(const IRScoreV1& score) = nullptr;
	// Called from score result after SendScore completes.
	// The game awaits on this to complete before it lets the user out of result.
	// Make sure to save the fetched result somewhere, so that RestoreCachedRank can then load it.
	// Replace with HTTP + mandatory cache write.
	openlr2::GetStatus(OLR2_IR_API* GetResultRank)(const char* songHash, int reserved, openlr2::IRRankResult& out) = nullptr;
	// Called from song select when scrolling past 'songHash' song.
	// Loads the leaderboard from where GetResultRank saved it.
	// Do not perform HTTP here.
	// Replace with cache read.
	openlr2::GetStatus(OLR2_IR_API* RestoreCachedRank)(const char* songHash, int reserved, openlr2::IRRankResult& out) = nullptr;
	// This is called synchronously when play is entered to retrieve the ghost data for the play.
	openlr2::GetStatus(OLR2_IR_API* GetGhost)(const char* songHash, openlr2::GhostMode mode, int targetPlayerId, openlr2::IRGhostResult& out) = nullptr;
	[[deprecated("Use GetWebRankingUrl instead")]] const char* webRankingUrlTemplate = nullptr;
	// This is called synchronously when F5 or the IR button is pressed in song-select.
	// \retval "" - error or inapplicable.
	std::string(OLR2_IR_API* GetWebRankingUrl)(char const* songHash) = nullptr;
	// Called synchronously during startup rival sync (same window as legacy LR2IR_GetRivalInfo).
	// nullptr = module does not support CustomIR rivals.
	openlr2::GetStatus(OLR2_IR_API* GetRivals)(openlr2::IRRivalListResult& out) = nullptr;
	// Called per rival after GetRivals.
	// lastUpdateHint: optional; OpenLR2 passes max r_lastupdate from its rival DB when available.
	// The module may use it only to skip HTTP / read its private cache.
	// On Ok: out is a complete snapshot of that rival's scores. OpenLR2 writes .db and .lr2folder.
	openlr2::GetStatus(OLR2_IR_API* SyncRivalScores)(int rivalId, uint64_t lastUpdateHint, std::vector<openlr2::IRRivalScore>& out) = nullptr;
	size_t structSize{sizeof(MethodTable)};
};
