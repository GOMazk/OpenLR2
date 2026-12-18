#pragma once

#include <string>
#include <vector>

// Shared Arena room/peer types for LAN (arena_lan_*).
// Not part of the CustomIR MethodTable ABI — live under OpenLR2, not the IR DLL.

namespace openlr2 {

struct ArenaPeerScore {
	int poor{};
	int bad{};
	int good{};
	int great{};
	int pgreat{};
	int maxCombo{};
	int score{};
	int currentNotes{};
};

struct ArenaPeer {
	int playerId{};
	std::string username;
	bool isHost{};
	bool ready{};
	std::string selectedHash;
	unsigned option{};
	unsigned gauge{};
	ArenaPeerScore score{};
};

struct ArenaRoomState {
	std::string roomId;
	int hostId{};
	int selfPlayerId{};
	bool connected{};
	bool itemModeEnabled{};
	int randomSeed{};
	std::string chartHash;
	std::string chartTitle;
	std::string chartArtist;
	std::vector<ArenaPeer> players;
};

} // namespace openlr2
