#pragma once

#include "arena_types.h"

#include <atomic>
#include <memory>
#include <string>

struct sqlite3;

namespace openlr2::arena_lan {
class LanClient;
}

namespace openlr2::arena {

struct Session {
	Session();
	~Session();

	std::unique_ptr<arena_lan::LanClient> client;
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
	struct {
		std::string text;
		int expireMs{};
	} toast;
};

} // namespace openlr2::arena
