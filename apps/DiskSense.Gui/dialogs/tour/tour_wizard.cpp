#include "dialogs/tour/tour_wizard.h"

#include <QLabel>
#include <QVBoxLayout>
#include <QWizardPage>

#include "window/registry.h"

TourWizard::TourWizard(QWidget* parent)
    : QWizard(parent) {
    setWindowTitle(tr("Guided Tour"));
    setOption(QWizard::NoBackButtonOnStartPage);
    resize(640, 420);
    addTextPage(tr("Welcome"),
                tr("Scan Directory, in the toolbar, reads a directory and remembers the files that it finds there. The "
                   "tabs show what they take up. What is grey does not work yet: keep the pointer over it to read "
                   "why."));
    addTextPage(tr("Deduplication"), tr("Here you follow the scans. If you check Live monitor changes, the window goes "
                                        "on noting down the files that appear and disappear in that directory."));
    addTextPage(tr("Residue Detection"), tr("Lists the temporary files, the logs and the empty directories inside the "
                                            "one that you choose, with what they take up."));
    addTextPage(tr("Visualization, Top N Files and Trends"),
                tr("They draw what takes up the space, list the largest files and show how much a directory took up in "
                   "each of its scans."));
    addTextPage(tr("Disk Health and Remote Scan"),
                tr("Disk Health shows what smartctl says about the disks. Remote Scan counts the files of a directory "
                   "of another computer, and connects to it with ssh."));
}

void TourWizard::addTextPage(const QString& title, const QString& text) {
    auto* page = new QWizardPage();
    page->setTitle(title);
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(label);
    addPage(page);
}

static QString text() { return TourWizard::tr("Guided &Tour..."); }

static QDialog* create(Services&, WindowFrame&, QWidget* parent) { return new TourWizard(parent); }

static const Registered<DialogEntry>
    registered({.name = "tour", .menu = DialogEntry::Menu::Help, .position = 10, .text = text, .create = create});
