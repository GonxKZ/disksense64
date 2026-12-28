#ifndef CORE_SAFETY_SAFETY_H
#define CORE_SAFETY_SAFETY_H

// The safety mode. It is on unless somebody turns it off, and while it is on nothing is deleted for good.
// docs/decisiones/0003-modo-seguro-por-defecto.md says why.

namespace safety {

// Whether files can be deleted for good. Only DISKSENSE_ALLOW_DELETE with 1, yes or true allows it, in upper or lower
// case. Any other text does not, and neither does a missing variable. It is read each time.
bool deletion_allowed();

// Whether files have to be kept in a quarantine instead of deleting them: the opposite of the function above.
bool prefer_quarantine();

} // namespace safety

#endif // CORE_SAFETY_SAFETY_H
