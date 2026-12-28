#ifndef CORE_SAFETY_SAFETY_H
#define CORE_SAFETY_SAFETY_H

#include <atomic>

// Global safety helpers to guarantee non-destructive behavior by default.
// Deletions are DISABLED unless explicitly allowed via environment variable
// DISKSENSE_ALLOW_DELETE=1 (intended for developers/testing only).

namespace safety {

// Returns true if permanent deletions are allowed. Defaults to false.
bool deletion_allowed();

// Returns true if quarantine should be preferred over deleting.
bool prefer_quarantine();

} // namespace safety

#endif // CORE_SAFETY_SAFETY_H
