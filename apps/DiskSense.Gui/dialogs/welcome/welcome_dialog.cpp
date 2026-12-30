#include "dialogs/welcome/welcome_dialog.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "services/services.h"
#include "window/registry.h"
#include "window/safety_banner.h"
#include "window/window_frame.h"

WelcomeDialog::WelcomeDialog(Preferences& preferences, QWidget* parent)
    : QDialog(parent)
    , m_preferences(preferences)
    , m_folder(new FolderPicker(preferences.startFolder()))
    , m_showsAgain(new QCheckBox(tr("Show this again &when the program starts"))) {
    setWindowTitle(tr("Welcome to DiskSense64"));
    resize(560, 260);

    auto* text = new QLabel(tr("Choose a directory to see what takes up its space. The scan only reads the files."));
    text->setWordWrap(true);
    auto* banner = new SafetyBanner();
    banner->setWordWrap(true);
    m_folder->setFolder(preferences.startFolder());
    m_showsAgain->setChecked(preferences.showsWelcome());
    auto* startButton = new QPushButton(tr("&Start"));
    startButton->setDefault(true);
    auto* cancelButton = new QPushButton(tr("Cancel"));

    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(startButton);
    buttons->addWidget(cancelButton);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(text);
    layout->addWidget(m_folder);
    layout->addWidget(banner);
    layout->addWidget(m_showsAgain);
    layout->addLayout(buttons);

    connect(startButton, &QPushButton::clicked, this,
            [this] { m_folder->withFolder([this](const QString& folder) { start(folder); }); });
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    // Also when the dialog is cancelled, because the box has been read all the same
    connect(m_showsAgain, &QCheckBox::toggled, &preferences, &Preferences::setShowsWelcome);
}

void WelcomeDialog::start(const QString& folder) {
    m_preferences.setStartFolder(folder);
    accept();
    emit startScanRequested(folder);
}

static QDialog* create(Services& services, WindowFrame& window, QWidget* parent) {
    auto* dialog = new WelcomeDialog(services.preferences, parent);
    QObject::connect(dialog, &WelcomeDialog::startScanRequested, parent,
                     [&window](const QString& folder) { window.scan(folder); });
    return dialog;
}

static const Registered<DialogEntry> registered({.name = "welcome", .menu = DialogEntry::Menu::None, .create = create});
