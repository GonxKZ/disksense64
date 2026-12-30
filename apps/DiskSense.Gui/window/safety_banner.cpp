#include "window/safety_banner.h"

#include "core/safety/safety.h"

SafetyBanner::SafetyBanner(QWidget* parent)
    : QLabel(parent) {
    const bool safe = !safety::deletion_allowed();
    setText(safe ? tr("Safe mode: no file is deleted for good.")
                 : tr("Safe mode is off: files can be deleted for good, because DISKSENSE_ALLOW_DELETE is set."));
    // The theme gives each one its color
    setObjectName(safe ? "safeMode" : "unsafeMode");
    setContentsMargins(8, 4, 8, 4);
}
