#include "tabs/residue/residue_tab.h"

#include <algorithm>

#include <QCheckBox>
#include <QDir>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "modules/frontend/text.h"
#include "modules/frontend/widgets/progress_row.h"
#include "services/follow_task.h"
#include "services/require_folder.h"
#include "services/services.h"
#include "window/registry.h"

using modules::frontend::sizeText;

ResidueTab::ResidueTab(Services& services)
    : m_services(services)
    , m_folder(new FolderPicker(services.preferences.startFolder()))
    , m_extensions(new QLineEdit(".tmp,.log"))
    , m_days(new QSpinBox())
    , m_emptyFolders(new QCheckBox(tr("&Remove Empty Directories")))
    , m_analyze(new QPushButton(tr("&Analyze")))
    , m_results(new ResultsDisplay()) {
    m_days->setRange(0, 3650);
    m_emptyFolders->setChecked(true);
    auto* apply = new QPushButton(tr("Apply Cleanup"));
    apply->setEnabled(false);
    apply->setToolTip(tr("Off in this version: it takes away files that another program is using. "
                         "See docs/guia/limpieza.md"));
    auto* undo = new QPushButton(tr("Undo Cleanup..."));
    undo->setEnabled(false);
    undo->setToolTip(tr("Off in this version: it overwrites the file that is now in the same place. "
                        "See docs/guia/limpieza.md"));

    auto* options = new QFormLayout();
    options->addRow(tr("&Extensions:"), m_extensions);
    options->addRow(tr("&Older than (days):"), m_days);
    options->addRow(m_emptyFolders);
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(m_analyze);
    buttons->addWidget(apply);
    buttons->addWidget(undo);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_folder);
    layout->addLayout(options);
    layout->addWidget(m_results, 1);
    layout->addLayout(buttons);

    connect(m_analyze, &QPushButton::clicked, this,
            [this] { m_folder->withFolder([this](const QString& folder) { analyze(folder); }); });
}

CleanupOptions ResidueTab::chosenOptions() const {
    CleanupOptions options;
    options.olderThanDays = m_days->value();
    options.removeEmptyDirs = m_emptyFolders->isChecked();
    for (const QString& extension : m_extensions->text().split(',', Qt::SkipEmptyParts))
        options.extensions.push_back(extension.trimmed().toStdString());
    return options;
}

static QStringList describe(CleanupReport& report) {
    // The largest ones first, and only those that somebody may read
    const size_t shown = std::min<size_t>(1000, report.candidates.size());
    const auto end = report.candidates.begin() + static_cast<std::ptrdiff_t>(shown);
    std::partial_sort(report.candidates.begin(), end, report.candidates.end(),
                      [](const CleanupFinding& a, const CleanupFinding& b) { return a.sizeBytes > b.sizeBytes; });

    QStringList lines;
    for (auto found = report.candidates.begin(); found != end; ++found) {
        lines << (found->isDirectory ? ResidueTab::tr("[DIR]  %1 (%2)") : ResidueTab::tr("[FILE] %1 (%2)"))
                     .arg(QString::fromStdString(found->path), sizeText(found->sizeBytes));
    }
    if (shown < report.candidates.size())
        lines << ResidueTab::tr("And %1 more").arg(QLocale().toString(quint64(report.candidates.size() - shown)));
    return lines;
}

void ResidueTab::analyze(const QString& folder) {
    struct Findings {
        QStringList lines;
        quint64 count = 0;
        quint64 bytes = 0;
    };
    m_results->clear();
    Task* task = m_services.tasks.run(
        this,
        [folder = QDir::toNativeSeparators(folder).toStdString(), options = chosenOptions()](TaskControl&) {
            requireFolder(folder);
            CleanupReport report = cleanup_analyze(folder, options);
            return Findings{describe(report), report.candidates.size(), report.totalSize};
        },
        [this](const Findings& findings) {
            m_results->addMessages(findings.lines);
            m_results->progress()->end(tr("Candidates: %1, potential cleanup: %2")
                                           .arg(QLocale().toString(findings.count), sizeText(findings.bytes)));
        });
    followTask(task, m_results->progress(), m_analyze, tr("Analyzing %1").arg(folder));
}

static QString title() { return ResidueTab::tr("Residue Detection"); }

static QWidget* create(Services& services, WindowFrame&) { return new ResidueTab(services); }

static const Registered<TabEntry> registered({"residue", 40, title, create});
