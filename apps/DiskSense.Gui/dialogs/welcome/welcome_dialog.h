#ifndef WELCOME_WELCOME_DIALOG_H
#define WELCOME_WELCOME_DIALOG_H

#include <QDialog>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QLabel>
#include <QCheckBox>
#include <QPushButton>
#include <QSettings>

class WelcomeDialog : public QDialog {
    Q_OBJECT
public:
    explicit WelcomeDialog(QWidget* parent=nullptr);
    ~WelcomeDialog() override;

signals:
    void startScanRequested(const QString& path);

private slots:
    void onBrowse();
    void onAccept();

private:
    void loadSettings();
    void saveSettings();

    QLineEdit* m_pathEdit;
    QCheckBox* m_showOnStartupCheck;
    QLabel* m_safetyLabel;
    QPushButton* m_startButton;
    QPushButton* m_cancelButton;
};

#endif // WELCOME_WELCOME_DIALOG_H

