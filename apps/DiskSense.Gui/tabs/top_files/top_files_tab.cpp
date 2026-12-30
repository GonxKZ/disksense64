#include "tabs/top_files/top_files_tab.h"

#include <algorithm>
#include <vector>

#include <QDir>
#include <QDirIterator>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLocale>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "modules/frontend/text.h"
#include "services/follow_task.h"
#include "services/require_folder.h"
#include "services/services.h"
#include "window/registry.h"

using modules::frontend::printable;
using modules::frontend::sizeText;

namespace {

struct LargeFile {
    quint64 size = 0;
    QString path;
};

struct TopFiles {
    std::vector<LargeFile> files; // From the largest to the smallest
    quint64 seen = 0;             // How many files there are in the folder
};

} // namespace

// With a heap that has the smallest one on top, there is no need to keep in memory more files than those that are shown
static TopFiles findTopFiles(const QString& folder, size_t limit, TaskControl& control) {
    requireFolder(QDir(folder).filesystemPath());
    const auto larger = [](const LargeFile& a, const LargeFile& b) { return a.size > b.size; };
    TopFiles top;
    QDirIterator it(folder, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext() && !control.cancelled()) {
        const QFileInfo file = it.nextFileInfo();
        top.files.push_back({static_cast<quint64>(file.size()), file.absoluteFilePath()});
        std::push_heap(top.files.begin(), top.files.end(), larger);
        if (top.files.size() > limit) {
            std::pop_heap(top.files.begin(), top.files.end(), larger);
            top.files.pop_back();
        }
        ++top.seen;
    }
    std::sort_heap(top.files.begin(), top.files.end(), larger);
    return top;
}

TopFilesTab::TopFilesTab(Services& services)
    : m_services(services)
    , m_folder(new FolderPicker(services.preferences.startFolder()))
    , m_analyze(new QPushButton(tr("&Analyze Top Files")))
    , m_files(new QTableWidget(0, 3))
    , m_progress(new ProgressRow()) {
    m_files->setAccessibleName(tr("Largest files"));
    m_files->setHorizontalHeaderLabels({tr("Size"), tr("Path"), tr("Name")});
    // The path is the longest, and it ends with the name
    m_files->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_files->setColumnWidth(2, 250);
    m_files->setTextElideMode(Qt::ElideMiddle);
    m_files->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_files->setEditTriggers(QAbstractItemView::NoEditTriggers);
    // The tabulator goes to the next control, and the arrows move inside the table
    m_files->setTabKeyNavigation(false);

    auto* controls = new QHBoxLayout();
    controls->addWidget(m_folder, 1);
    controls->addWidget(m_analyze);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(controls);
    layout->addWidget(m_files, 1);
    layout->addWidget(m_progress);

    connect(m_analyze, &QPushButton::clicked, this,
            [this] { m_folder->withFolder([this](const QString& folder) { analyze(folder); }); });
}

void TopFilesTab::analyze(const QString& folder) {
    m_files->setRowCount(0);
    Task* task = m_services.tasks.run(
        this, [folder](TaskControl& control) { return findTopFiles(folder, 1000, control); },
        [this](const TopFiles& top) {
            m_files->setRowCount(static_cast<int>(top.files.size()));
            int row = 0;
            for (const LargeFile& file : top.files) {
                m_files->setItem(row, 0, new QTableWidgetItem(sizeText(file.size)));
                m_files->setItem(row, 1, new QTableWidgetItem(printable(file.path)));
                m_files->setItem(row, 2, new QTableWidgetItem(printable(QFileInfo(file.path).fileName())));
                ++row;
            }
            m_progress->end(tr("Largest files: %1 of %2")
                                .arg(QLocale().toString(quint64(top.files.size())), QLocale().toString(top.seen)));
        });
    followTask(task, m_progress, m_analyze, tr("Reading %1").arg(folder));
}

static QString title() { return TopFilesTab::tr("Top N Files"); }

static QWidget* create(Services& services, WindowFrame&) { return new TopFilesTab(services); }

static const Registered<TabEntry> registered({"top_files", 80, title, create});
