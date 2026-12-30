#include "theme.h"

QString darkTheme() {
    return R"(
    QMainWindow { background: #111315; }
    QWidget { color: #EAEAEA; font-size: 10.5pt; }
    QWidget:disabled { color: #6C737A; }
    QToolBar, QMenuBar { background: #1A1D20; color: #EAEAEA; }
    QStatusBar { background: #1A1D20; color: #A8ADB2; }
    QTabWidget::pane { border: 1px solid #2A2E33; }
    QTabBar::tab { background: #1A1D20; padding: 7px 12px; border: 1px solid #2A2E33; border-bottom: none; }
    QTabBar::tab:selected { background: #23282D; }
    QGroupBox { border: 1px solid #2A2E33; margin-top: 10px; }
    QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 3px; }
    QProgressBar { border: 1px solid #2A2E33; background: #1A1D20; }
    QProgressBar::chunk { background: #00A3FF; }
    QPushButton { background: #1A1D20; border: 1px solid #2A2E33; padding: 7px 12px; border-radius: 4px; }
    QPushButton:hover { background: #23282D; }
    QPlainTextEdit { background: #0F1113; border: 1px solid #2A2E33; }
    QLineEdit, QComboBox, QSpinBox, QDateTimeEdit { background: #0F1113; border: 1px solid #2A2E33; padding: 5px; border-radius: 3px; }
    QCheckBox::indicator, QRadioButton::indicator { width: 14px; height: 14px; }
    QLabel#safeMode { color: #FFD166; }
    QLabel#unsafeMode { background: #8B1A1A; color: #FFFFFF; font-weight: 600; }
)";
}
