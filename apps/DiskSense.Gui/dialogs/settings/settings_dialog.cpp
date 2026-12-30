#include "dialogs/settings/settings_dialog.h"

#include <algorithm>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "modules/frontend/widgets/wrapped_label.h"
#include "platform/i18n.h"
#include "services/services.h"
#include "window/registry.h"

static QSpinBox* createSizeBox() {
    auto* box = new QSpinBox();
    box->setRange(0, 1024 * 1024 * 1024); // 1 TB
    box->setSuffix(SettingsDialog::tr(" KB"));
    box->setGroupSeparatorShown(true);
    box->setSpecialValueText(SettingsDialog::tr("No limit"));
    return box;
}

SettingsDialog::SettingsDialog(Preferences& preferences, QWidget* parent)
    : QDialog(parent)
    , m_preferences(preferences)
    , m_language(new QComboBox())
    , m_startFolder(new FolderPicker(preferences.startFolder()))
    , m_excludedFolders(new QListWidget())
    , m_fileTypes(new QLineEdit())
    , m_minSize(createSizeBox())
    , m_maxSize(createSizeBox())
    , m_problem(createWrappedLabel()) {
    setWindowTitle(tr("Settings"));
    resize(600, 480);

    for (const I18nManager::LanguageInfo& language : I18nManager::availableLanguages())
        m_language->addItem(language.name, language.code);
    m_language->setCurrentIndex(std::max(0, m_language->findData(preferences.language())));
    m_language->setToolTip(tr("It changes when the program starts again"));
    m_startFolder->setFolder(preferences.startFolder());
    m_fileTypes->setPlaceholderText(tr("All of them. For example: .jpg, .png"));
    m_problem->hide();
    auto* buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults);

    auto* general = new QFormLayout();
    general->addRow(tr("&Language:"), m_language);
    auto* scans = new QGroupBox(tr("Files that a scan takes in"));
    auto* filters = new QFormLayout(scans);
    filters->addRow(tr("&Excluded directories:"), createExcludedFolders());
    filters->addRow(tr("File &types:"), m_fileTypes);
    filters->addRow(tr("Mi&nimum size:"), m_minSize);
    filters->addRow(tr("Ma&ximum size:"), m_maxSize);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(general);
    layout->addWidget(m_startFolder);
    layout->addWidget(scans, 1);
    layout->addWidget(m_problem);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, [this] { fill({}); });
    connect(&preferences, &Preferences::notSaved, this, &SettingsDialog::complain);
    fill(preferences.scanFilters());
}

QWidget* SettingsDialog::createExcludedFolders() {
    m_excludedFolders->setAccessibleName(tr("Excluded directories"));
    auto* add = new QPushButton(tr("&Add..."));
    auto* remove = new QPushButton(tr("&Remove"));
    connect(add, &QPushButton::clicked, this, [this] {
        askForFolder(this, m_startFolder->folder(), [this](const QString& folder) {
            if (m_excludedFolders->findItems(folder, Qt::MatchExactly).isEmpty())
                m_excludedFolders->addItem(folder);
        });
    });
    connect(remove, &QPushButton::clicked, this, [this] { delete m_excludedFolders->currentItem(); });

    auto* box = new QWidget();
    auto* buttons = new QVBoxLayout();
    buttons->addWidget(add);
    buttons->addWidget(remove);
    buttons->addStretch();
    auto* layout = new QHBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_excludedFolders, 1);
    layout->addLayout(buttons);
    return box;
}

void SettingsDialog::fill(const ScanFilters& filters) {
    m_excludedFolders->clear();
    m_excludedFolders->addItems(filters.excludedFolders);
    m_fileTypes->setText(filters.fileTypes.join(", "));
    m_minSize->setValue(static_cast<int>(filters.minFileSize / 1024));
    m_maxSize->setValue(static_cast<int>(filters.maxFileSize / 1024));
}

void SettingsDialog::complain(const QString& problem) {
    m_problem->setText(problem);
    m_problem->show();
}

std::optional<ScanFilters> SettingsDialog::chosenFilters() {
    ScanFilters filters;
    for (int row = 0; row < m_excludedFolders->count(); ++row)
        filters.excludedFolders << m_excludedFolders->item(row)->text();
    for (const QString& text : m_fileTypes->text().split(',', Qt::SkipEmptyParts)) {
        const QString type = Preferences::fileType(text);
        if (type.isEmpty()) {
            complain(tr("%1 is not a type of file. Write only its ending, such as .jpg").arg(text.trimmed()));
            return std::nullopt;
        }
        filters.fileTypes << type;
    }
    filters.minFileSize = static_cast<quint64>(m_minSize->value()) * 1024;
    filters.maxFileSize = static_cast<quint64>(m_maxSize->value()) * 1024;
    if (filters.maxFileSize > 0 && filters.maxFileSize < filters.minFileSize) {
        complain(tr("The maximum size is smaller than the minimum one, so no file would be in the scan."));
        return std::nullopt;
    }
    return filters;
}

void SettingsDialog::accept() {
    const std::optional<ScanFilters> filters = chosenFilters();
    if (!filters)
        return;
    const QString startFolder = m_startFolder->folder();
    if (m_preferences.setScanFilters(*filters) && m_preferences.setLanguage(m_language->currentData().toString()) &&
        (startFolder.isEmpty() || m_preferences.setStartFolder(startFolder)))
        QDialog::accept();
}

static QString text() { return SettingsDialog::tr("Se&ttings..."); }

static QDialog* create(Services& services, WindowFrame&, QWidget* parent) {
    return new SettingsDialog(services.preferences, parent);
}

static const Registered<DialogEntry> registered({.name = "settings",
                                                 .menu = DialogEntry::Menu::File,
                                                 .position = 20,
                                                 .text = text,
                                                 .shortcut = "Ctrl+,",
                                                 .create = create});
