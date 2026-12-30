#include "tabs/remote/remote_tab.h"

#include <QFormLayout>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include "modules/frontend/text.h"
#include "modules/frontend/widgets/progress_row.h"
#include "services/follow_task.h"
#include "services/services.h"
#include "tabs/remote/remote_scan.h"
#include "window/registry.h"

using modules::frontend::sizeText;

RemoteTab::RemoteTab(Services& services)
    : m_services(services)
    , m_host(new QLineEdit())
    , m_path(new QLineEdit())
    , m_read(new QPushButton(tr("&Scan Remote (SSH)")))
    , m_results(new ResultsDisplay()) {
    auto* fields = new QFormLayout();
    fields->addRow(tr("H&ost (user@host):"), m_host);
    fields->addRow(tr("&Path:"), m_path);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(fields);
    layout->addWidget(m_read);
    layout->addWidget(m_results, 1);
    connect(m_read, &QPushButton::clicked, this, &RemoteTab::read);
}

void RemoteTab::read() {
    const QString host = m_host->text().trimmed();
    const QString path = m_path->text().trimmed();
    if (host.isEmpty() || path.isEmpty()) {
        m_results->progress()->end(tr("Write the host and the path first."));
        return;
    }
    m_results->clear();
    Task* task = m_services.tasks.run(
        this, [host, path](TaskControl& control) { return readRemoteFolder(host, path, control); },
        [this](const RemoteFolder& found) {
            m_results->addMessages(found.error.split('\n', Qt::SkipEmptyParts));
            // Without any file, an error does not mean that the folder is empty
            if (found.files > 0 || found.error.isEmpty()) {
                m_results->addMessage(
                    tr("Files: %1, Total size: %2").arg(QLocale().toString(found.files), sizeText(found.bytes)));
            }
            if (!found.error.isEmpty())
                m_results->progress()->end(tr("The folder could not be read whole"));
        });
    followTask(task, m_results->progress(), m_read, tr("Reading %1 in %2").arg(path, host));
}

static QString title() { return RemoteTab::tr("Remote Scan"); }

static QWidget* create(Services& services, WindowFrame&) { return new RemoteTab(services); }

static const Registered<TabEntry> registered({"remote", 100, title, create});
