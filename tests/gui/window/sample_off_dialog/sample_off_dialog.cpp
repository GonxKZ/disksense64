#include "window/registry.h"

static QString text() { return "Sample dialog that is off"; }

static QString offReason() { return "Nobody has written it"; }

static const Registered<DialogEntry> registered({.name = "sample_off_dialog",
                                                 .menu = DialogEntry::Menu::Tools,
                                                 .position = 15,
                                                 .text = text,
                                                 .offReason = offReason});
