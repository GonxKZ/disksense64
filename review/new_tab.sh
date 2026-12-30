#!/usr/bin/env bash
# Adds a tab as docs/guia/ventana.md says, and pastes the command that the check gives
set -euo pipefail
tab=apps/DiskSense.Gui/tabs/notes
mkdir -p $tab tests/gui/notes
echo 'disksense_add_window_folder(SOURCES notes_tab.cpp LIBRARIES gui_services)' > $tab/CMakeLists.txt
cat > $tab/notes_tab.cpp <<'E'
#include <QCoreApplication>
#include <QLabel>
#include <QWidget>

#include "window/registry.h"

struct NotesTab {
    Q_DECLARE_TR_FUNCTIONS(NotesTab)
};

static QString title() { return NotesTab::tr("My notes"); }

static QWidget* create(Services&, WindowFrame&) { return new QLabel(NotesTab::tr("What to do")); }

static const Registered<TabEntry> registered({"notes", 85, title, create});
E
echo 'disksense_add_test(test_notes SOURCES test_notes.cpp LIBRARIES gui_support)' > tests/gui/notes/CMakeLists.txt
cat > tests/gui/notes/test_notes.cpp <<'E'
#include <doctest/doctest.h>

#include "tests/gui/support/page_check.h"

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    CHECK(test_support::checkTab("notes").problems == "");
}
E
cmake --build --preset gui > build/new-tab.txt 2>&1 || { tail -30 build/new-tab.txt; exit 1; }
echo '--- without its Spanish'
ctest --preset gui -R '^(translations_gui_notes|test_notes)$' > build/new-tab-test.txt 2>&1 && echo 'nothing complains'
grep -vE '^ *$' build/new-tab-test.txt | cut -c1-1500 | tail -45
command=$(grep -m1 'lupdate' build/new-tab-test.txt)
echo '--- the command, pasted'
sh -c "$command"; cat $tab/notes_es.ts
sed -i '0,/<translation type="unfinished"><\/translation>/s//<translation>Mis notas<\/translation>/; s/<translation type="unfinished"><\/translation>/<translation>Qué hacer<\/translation>/' $tab/notes_es.ts
echo '--- translated'
cmake --build --preset gui > build/new-tab.txt 2>&1
ctest --preset gui --parallel 4 | tail -6
git status --short
rm -r $tab tests/gui/notes
