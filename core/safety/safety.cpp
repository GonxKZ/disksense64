#include "safety.h"
#include <cstdlib>

namespace safety {

static bool read_env_flag(const char* name) {
    const char* v = std::getenv(name);
    if (!v)
        return false;
    return (v[0] == '1' || v[0] == 'y' || v[0] == 'Y' || v[0] == 't' || v[0] == 'T');
}

bool deletion_allowed() {
    // Read environment each call to allow testing and runtime control.
    return read_env_flag("DISKSENSE_ALLOW_DELETE");
}

bool prefer_quarantine() {
    // Prefer quarantine whenever deletions are not allowed.
    return !deletion_allowed();
}

} // namespace safety
