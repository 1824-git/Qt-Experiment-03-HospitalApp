#ifndef THEME_H
#define THEME_H

#include <QString>

// 全局样式表：统一配色与控件外观（深蓝 + 白色卡片 + 浅灰背景）。
// 放在一个头文件里便于集中维护；MainWindow 启动时调用 qApp->setStyleSheet(appStyleSheet())。
inline QString appStyleSheet()
{
    return QStringLiteral(R"QSS(
QWidget {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "SimHei";
    font-size: 13px;
    color: #2C3E50;
}

QMainWindow, QDialog, #PageRoot {
    background: #F4F7FB;
}

QFrame#Card, QWidget#Card {
    background: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 10px;
}

QFrame#HeaderBar {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #1F4E79, stop:1 #2A6FA8);
    border: none;
}

QLabel#AppTitle {
    font-size: 24px;
    font-weight: bold;
    color: #1F4E79;
}
QLabel#AppSubtitle {
    font-size: 13px;
    color: #64748B;
}
QLabel#SectionTitle {
    font-size: 15px;
    font-weight: bold;
    color: #1F4E79;
}
QLabel#FieldLabel {
    color: #475569;
}
QLabel#ErrorText {
    color: #D32F2F;
    font-size: 12px;
}
QLabel#OkText {
    color: #2E7D32;
    font-size: 12px;
}
QLabel#HintText {
    color: #7B8794;
    font-size: 12px;
}
QLabel#StudentTag {
    color: #EAF2FA;
    font-size: 12px;
}
QLabel#WhiteTitle {
    color: #FFFFFF;
    font-size: 15px;
    font-weight: bold;
}
QLabel#WhiteSub {
    color: #CFE2F3;
    font-size: 12px;
}
QLabel#CardTitle {
    font-size: 16px;
    font-weight: bold;
    color: #1F4E79;
}
QLabel#CardText {
    font-size: 12px;
    color: #64748B;
}
QLabel#CountLabel {
    color: #475569;
    font-size: 12px;
}
QLabel#EmptyState {
    color: #94A3B8;
    font-size: 14px;
}

QPushButton {
    background: #FFFFFF;
    border: 1px solid #CBD5E1;
    border-radius: 6px;
    padding: 7px 16px;
    color: #334155;
}
QPushButton:hover {
    border-color: #90A4AE;
    background: #F8FAFC;
}
QPushButton:pressed {
    background: #EDF2F7;
}
QPushButton:disabled {
    color: #A0AEC0;
    border-color: #E2E8F0;
    background: #F7FAFC;
}

QPushButton#Primary {
    background: #1E88E5;
    border: 1px solid #1E88E5;
    color: #FFFFFF;
    font-weight: bold;
    padding: 8px 20px;
}
QPushButton#Primary:hover   { background: #1976D2; border-color: #1976D2; }
QPushButton#Primary:pressed { background: #1565C0; }
QPushButton#Primary:disabled { background: #B0BEC5; border-color: #B0BEC5; color: #ECEFF1; }

QPushButton#Danger {
    background: #FFFFFF;
    border: 1px solid #EF9A9A;
    color: #C62828;
}
QPushButton#Danger:hover { background: #FFEBEE; }

QPushButton#NavCard {
    background: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 10px;
    text-align: left;
    padding: 16px 18px;
    font-size: 15px;
    font-weight: bold;
    color: #1F4E79;
}
QPushButton#NavCard:hover {
    border: 1px solid #1E88E5;
    background: #F5FAFF;
}

QPushButton#ToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 6px;
    color: #EAF2FA;
    padding: 5px 12px;
}
QPushButton#ToolButton:hover {
    background: rgba(255, 255, 255, 0.16);
    border-color: rgba(255, 255, 255, 0.28);
}
QPushButton#ToolButton:checked {
    background: rgba(255, 255, 255, 0.24);
}

QLineEdit, QComboBox, QDateEdit, QSpinBox, QDoubleSpinBox {
    background: #FFFFFF;
    border: 1px solid #CBD5E1;
    border-radius: 6px;
    padding: 6px 8px;
    min-height: 20px;
    selection-background-color: #BBDEFB;
    selection-color: #0D47A1;
}
QLineEdit:focus, QComboBox:focus, QDateEdit:focus,
QSpinBox:focus, QDoubleSpinBox:focus {
    border: 1px solid #1E88E5;
}
QLineEdit:disabled, QComboBox:disabled, QDateEdit:disabled {
    background: #F1F5F9;
    color: #94A3B8;
}
QLineEdit#SearchBox {
    padding-left: 10px;
}
QComboBox::drop-down, QDateEdit::drop-down {
    border: none;
    width: 20px;
}
QComboBox QAbstractItemView {
    background: #FFFFFF;
    border: 1px solid #CBD5E1;
    selection-background-color: #E3F2FD;
    selection-color: #0D47A1;
    outline: none;
}
QCheckBox { color: #475569; spacing: 6px; }

QTableView {
    background: #FFFFFF;
    alternate-background-color: #F8FAFC;
    gridline-color: #E9EEF4;
    border: 1px solid #E2E8F0;
    border-radius: 8px;
    selection-background-color: #E3F2FD;
    selection-color: #0D47A1;
}
QTableView::item {
    padding: 3px 4px;
}
QHeaderView::section {
    background: #EAF2FA;
    color: #1F4E79;
    font-weight: bold;
    border: none;
    border-right: 1px solid #DCE6F2;
    border-bottom: 1px solid #DCE6F2;
    padding: 7px 6px;
}
QTableCornerButton::section {
    background: #EAF2FA;
    border: none;
}

QToolBar {
    background: #1F4E79;
    border: none;
    spacing: 6px;
    padding: 5px 10px;
}
QToolBar QLabel {
    color: #EAF2FA;
    padding-left: 10px;
    padding-right: 4px;
}
QStatusBar {
    background: #FFFFFF;
    border-top: 1px solid #E2E8F0;
    color: #64748B;
}
QStatusBar QLabel {
    color: #64748B;
    font-size: 12px;
}

QMessageBox {
    background: #FFFFFF;
}
QMessageBox QLabel {
    color: #2C3E50;
}

QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: #CBD5E1;
    border-radius: 5px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover { background: #94A3B8; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background: #CBD5E1;
    border-radius: 5px;
    min-width: 28px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

QToolTip {
    background: #263238;
    color: #FFFFFF;
    border: none;
    padding: 4px 8px;
}
)QSS");
}

#endif // THEME_H
