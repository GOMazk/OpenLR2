#include "arena_backend.h"

namespace openlr2::arena_backend {

Backend& Active() {
	return Lan();
}

} // namespace openlr2::arena_backend
