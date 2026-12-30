#include "window/mainwindow.h"

#include <QAction>
#include <QDialog>
#include <QEvent>
#include <QMenuBar>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QVBoxLayout>

#include "modules/frontend/widgets/folder_picker.h"
#include "services/scan_text.h"
#include "services/services.h"
#include "window/safety_banner.h"

MainWindow::MainWindow(Services& services, QWidget* parent)
    : QMainWindow(parent)
    , m_services(services)
    , m_tabs(new QTabWidget()) {
    setWindowTitle("DiskSense64");
    resize(1200, 800);

    auto* content = new QWidget();
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new SafetyBanner());
    layout->addWidget(m_tabs, 1);
    setCentralWidget(content);

    addMenus();
    addTabs();
    showScans();
}

void MainWindow::showTab(const QString& name) { m_tabs->setCurrentWidget(m_tabs->findChild<QWidget*>(name)); }

void MainWindow::openDialog(const QString& name) {
    for (const DialogEntry& entry : Registered<DialogEntry>::all()) {
        if (name != entry.name || entry.offReason)
            continue;
        QDialog* dialog = entry.create(m_services, *this, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->open();
    }
}

void MainWindow::scan(const QString& folder) {
    if (!m_services.scan.start({.folder = folder, .requester = {}}))
        showMessage(tr("Another scan is in progress. Cancel it or wait until it ends."));
}

void MainWindow::showMessage(const QString& text) { statusBar()->showMessage(text); }

bool MainWindow::event(QEvent* event) {
    // Each entry of a menu asks to show its help at the bottom. None has it, so all they would do is to take away the
    // message that says how the last scan has ended
    return event->type() == QEvent::StatusTip || QMainWindow::event(event);
}

void MainWindow::addMenus() {
    QMenu* file = menuBar()->addMenu(tr("&File"));
    QToolBar* toolBar = addToolBar(tr("Scan"));

    QAction* scanFolder = file->addAction(tr("&Scan Directory..."), QKeySequence::Open, this, [this] {
        askForFolder(this, m_services.preferences.startFolder(), [this](const QString& folder) { scan(folder); });
    });
    toolBar->addAction(scanFolder);

    QAction* cancel = file->addAction(tr("&Cancel Scan"), &m_services.scan, &ScanService::cancel);
    toolBar->addAction(cancel);
    const auto showWhetherItCanBeCancelled = [this, cancel] {
        cancel->setEnabled(m_services.scan.state() == ScanService::State::Scanning);
    };
    connect(&m_services.scan, &ScanService::stateChanged, this, showWhetherItCanBeCancelled);
    showWhetherItCanBeCancelled();

    file->addSeparator();
    addDialogs(file, DialogEntry::Menu::File);
    file->addSeparator();
    file->addAction(tr("E&xit"), QKeySequence::Quit, this, &QWidget::close);

    addDialogs(menuBar()->addMenu(tr("&Tools")), DialogEntry::Menu::Tools);
    addDialogs(menuBar()->addMenu(tr("&Help")), DialogEntry::Menu::Help);
}

void MainWindow::addDialogs(QMenu* menu, DialogEntry::Menu which) {
    menu->setToolTipsVisible(true);
    for (const DialogEntry& entry : Registered<DialogEntry>::all()) {
        if (entry.menu != which)
            continue;
        QAction* action = menu->addAction(entry.text(), this, [this, entry] { openDialog(entry.name); });
        action->setObjectName(entry.name);
        action->setShortcut(QKeySequence(entry.shortcut));
        if (entry.offReason) {
            action->setEnabled(false);
            action->setToolTip(entry.offReason());
        }
    }
}

void MainWindow::addTabs() {
    for (const TabEntry& entry : Registered<TabEntry>::all()) {
        QWidget* tab = entry.create(m_services, *this);
        tab->setObjectName(entry.name);
        m_tabs->addTab(tab, entry.title());
    }
}

void MainWindow::showScans() {
    const ScanService& scan = m_services.scan;
    connect(&scan, &ScanService::progressed, this, [this](quint64 files, quint64 bytes) {
        showMessage(m_services.scan.state() == ScanService::State::Cancelling ? tr("Cancelling the scan...")
                                                                              : progressText(files, bytes));
    });
    connect(&scan, &ScanService::finished, this,
            [this](const ScanSummary& summary) { showMessage(summaryText(summary)); });
}
