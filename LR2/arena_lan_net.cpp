#include "arena_lan_net.h"

namespace openlr2::arena_lan {

int AddressMap::ToPlayerId(const Address& a) {
	if (a.host.empty()) return 0;
	std::lock_guard lock(mu_);
	auto it = addrToId_.find(a);
	if (it != addrToId_.end()) return it->second;
	const size_t h = std::hash<Address>{}(a);
	int id = static_cast<int>(h & 0x7fffffff);
	if (id == 0) id = 1;
	while (idToAddr_.count(id) != 0 && !(idToAddr_[id] == a)) {
		++id;
		if (id <= 0) id = 1;
	}
	addrToId_[a] = id;
	idToAddr_[id] = a;
	return id;
}

Address AddressMap::ToAddress(int playerId) const {
	std::lock_guard lock(mu_);
	auto it = idToAddr_.find(playerId);
	if (it == idToAddr_.end()) return {};
	return it->second;
}

void AddressMap::Remember(const Address& a) {
	(void)ToPlayerId(a);
}

void AddressMap::Clear() {
	std::lock_guard lock(mu_);
	idToAddr_.clear();
	addrToId_.clear();
}

} // namespace openlr2::arena_lan
