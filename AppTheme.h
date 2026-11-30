#ifndef APPTHEME_H
#define APPTHEME_H

#include <QString>
#include <QColor>
#include <QCoreApplication>

/*
 * CY_Launcher 视觉样式集中定义。
 * 所有颜色都由“强调色(accent)”派生，保证主题切换时界面整体协调。
 */
namespace AppTheme
{

// ---------------- 颜色工具 ----------------
inline QColor mix(const QColor &a, const QColor &b, qreal t)
{
    // t = 0 -> a, t = 1 -> b
    return QColor(qRound(a.red()   + (b.red()   - a.red())   * t),
                  qRound(a.green() + (b.green() - a.green()) * t),
                  qRound(a.blue()  + (b.blue()  - a.blue())  * t));
}

inline QColor tint(const QColor &c, qreal t)  { return mix(c, QColor(255, 255, 255), t); }
inline QColor shade(const QColor &c, qreal t) { return mix(c, QColor(0, 0, 0), t); }

inline QString hex(const QColor &c) { return c.name(QColor::HexRgb); }

inline QString rgba(const QColor &c, qreal alpha)
{
    return QString("rgba(%1,%2,%3,%4)")
            .arg(c.red()).arg(c.green()).arg(c.blue())
            .arg(QString::number(alpha, 'f', 3));
}

// 在给定底色上应该使用深色还是浅色文字
inline QColor textOn(const QColor &c)
{
    return c.lightness() > 168 ? QColor("#1F2A37") : QColor("#FFFFFF");
}

inline const char *defaultAccent() { return "#1976D2"; }

// ---------------- 深色模式（豆包风格） ----------------
// 全局开关。注意：MinGW 下 inline 函数里的 static 局部变量不会跨编译单元共享
// （实测 MainWindow.cpp 设了 true，rolanwidget.cpp 里仍是 false），所以状态挂在
// QApplication 的动态属性上，保证所有翻译单元读到同一份。
inline bool isDark()
{
    return QCoreApplication::instance()
            && QCoreApplication::instance()->property("cyDarkMode").toBool();
}
inline void setDark(bool on)
{
    if (QCoreApplication::instance())
        QCoreApplication::instance()->setProperty("cyDarkMode", on);
}

inline const char *darkAccent() { return "#4C6FFF"; }   // 豆包蓝

// 深色主题基色（磨砂玻璃叠色时用带 alpha 的写法）
inline QColor darkGlassBase()    { return QColor(26, 26, 30); }    // 窗口底
inline QColor darkGlassPanel()   { return QColor(40, 41, 48); }    // 侧栏/标签条
inline QColor darkGlassCard()    { return QColor(48, 49, 57); }    // 卡片/搜索框
inline QColor darkTextPrimary()  { return QColor("#E7E9EE"); }
inline QColor darkTextSecond()   { return QColor("#A0A6B4"); }


// ---------------- 富文本/字符 ----------------
inline QString glyphMenu()  { return QString::fromUtf8("\u2630"); } // ☰
inline QString glyphMin()   { return QString::fromUtf8("\u2014"); } // —
inline QString glyphMax()   { return QString::fromUtf8("\u25A2"); } // ▢
inline QString glyphClose() { return QString::fromUtf8("\u2715"); } // ✕

// ---------------- 全局（菜单/对话框/滚动条/输入框） ----------------
inline QString globalQss()
{
    const QColor sc(255, 255, 255);
    Q_UNUSED(sc);

    if (isDark()) {
        // 深色：菜单/对话框/输入框全部压成深灰，避免弹出来一片白刺眼
        return QString::fromUtf8(
            "QToolTip { background-color: #2C2D34; color: #EDEFF4;"
            "  border: 1px solid rgba(255,255,255,0.10); padding: 5px 8px; border-radius: 6px; }"

            "QMenu { background-color: #24252B; border: 1px solid rgba(255,255,255,0.10);"
            "  border-radius: 10px; padding: 6px; }"
            "QMenu::item { padding: 7px 26px 7px 16px; color: #E3E6EC; border-radius: 6px; font-size: 9pt; }"
            "QMenu::item:selected { background-color: rgba(76,111,255,0.22); color: #FFFFFF; }"
            "QMenu::item:disabled { color: #6E7480; }"
            "QMenu::separator { height: 1px; background: rgba(255,255,255,0.08); margin: 5px 8px; }"
            "QMenu::indicator { width: 13px; height: 13px; }"

            "QDialog { background-color: #232429; }"
            "QLabel { color: #E3E6EC; }"
            "QGroupBox { border: 1px solid rgba(255,255,255,0.10); border-radius: 8px;"
            "  margin-top: 14px; padding: 12px 10px 8px 10px; font-weight: bold; color: #E3E6EC; }"
            "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; }"
            "QRadioButton, QCheckBox { color: #D3D7DF; spacing: 8px; font-size: 9pt; }"
            "QRadioButton::indicator, QCheckBox::indicator { width: 15px; height: 15px; }"

            "QLineEdit, QSpinBox, QDoubleSpinBox {"
            "  background: #2C2D34; border: 1px solid rgba(255,255,255,0.10); border-radius: 7px;"
            "  padding: 4px 8px; color: #E7E9EE; selection-background-color: rgba(76,111,255,0.55); }"
            "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus {"
            "  border: 1px solid #4C6FFF; background: #33343C; }"

            "QPushButton { background: #2E2F37; border: 1px solid rgba(255,255,255,0.10);"
            "  border-radius: 7px; padding: 5px 16px; color: #E3E6EC; font-size: 9pt; }"
            "QPushButton:hover { background: #383943; }"
            "QPushButton:pressed { background: #2A2B33; }"
            "QPushButton:disabled { color: #6E7480; background: #26272D; }"

            "QScrollBar:vertical { background: transparent; width: 9px; margin: 2px 2px 2px 0; }"
            "QScrollBar::handle:vertical { background: rgba(255,255,255,0.20); min-height: 30px; border-radius: 4px; }"
            "QScrollBar::handle:vertical:hover { background: rgba(255,255,255,0.34); }"
            "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; background: none; border: none; }"
            "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }"
            "QScrollBar:horizontal { background: transparent; height: 9px; margin: 0 2px 2px 2px; }"
            "QScrollBar::handle:horizontal { background: rgba(255,255,255,0.20); min-width: 30px; border-radius: 4px; }"
            "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; background: none; border: none; }"
            "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: none; }"
        );
    }

    return QString::fromUtf8(
        // 提示气泡
        "QToolTip {"
        "  background-color: #25303B; color: #F2F5F8;"
        "  border: none; padding: 5px 8px; border-radius: 4px;"
        "}"

        // 右键菜单
        "QMenu {"
        "  background-color: #FFFFFF;"
        "  border: 1px solid #E2E7EE;"
        "  border-radius: 8px;"
        "  padding: 6px;"
        "}"
        "QMenu::item {"
        "  padding: 7px 26px 7px 16px;"
        "  color: #2B3644;"
        "  border-radius: 6px;"
        "  font-size: 9pt;"
        "}"
        "QMenu::item:selected { background-color: #EAF1FB; color: #12508F; }"
        "QMenu::item:disabled { color: #A7B0BC; }"
        "QMenu::separator { height: 1px; background: #EDF0F5; margin: 5px 8px; }"
        "QMenu::indicator { width: 13px; height: 13px; }"

        // 对话框
        "QDialog { background-color: #FFFFFF; }"
        "QLabel { color: #2B3644; }"
        "QGroupBox {"
        "  border: 1px solid #E4E9F0; border-radius: 8px;"
        "  margin-top: 14px; padding: 12px 10px 8px 10px;"
        "  font-weight: bold; color: #2B3644;"
        "}"
        "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; }"
        "QRadioButton, QCheckBox { color: #2B3644; spacing: 8px; font-size: 9pt; }"
        "QRadioButton::indicator, QCheckBox::indicator { width: 15px; height: 15px; }"

        // 输入类控件
        "QLineEdit, QSpinBox, QDoubleSpinBox {"
        "  background: #F6F8FB; border: 1px solid #DFE5ED; border-radius: 6px;"
        "  padding: 4px 8px; color: #2B3644; selection-background-color: #CFE3FA;"
        "}"
        "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus {"
        "  border: 1px solid #7FB1E8; background: #FFFFFF;"
        "}"

        // 普通按钮
        "QPushButton {"
        "  background: #F2F5F9; border: 1px solid #DFE5ED; border-radius: 6px;"
        "  padding: 5px 16px; color: #2B3644; font-size: 9pt;"
        "}"
        "QPushButton:hover { background: #E9EFF7; }"
        "QPushButton:pressed { background: #DFE7F2; }"
        "QPushButton:disabled { color: #A7B0BC; background: #F5F7FA; }"

        // 滚动条（细、圆角，随强调色）
        "QScrollBar:vertical { background: transparent; width: 9px; margin: 2px 2px 2px 0; }"
        "QScrollBar::handle:vertical { background: rgba(120,134,150,0.42); min-height: 30px; border-radius: 4px; }"
        "QScrollBar::handle:vertical:hover { background: rgba(120,134,150,0.66); }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; background: none; border: none; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }"
        "QScrollBar:horizontal { background: transparent; height: 9px; margin: 0 2px 2px 2px; }"
        "QScrollBar::handle:horizontal { background: rgba(120,134,150,0.42); min-width: 30px; border-radius: 4px; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; background: none; border: none; }"
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: none; }"
    );
}

// ---------------- 窗口主体 ----------------
inline QString windowFrameQss()
{
    if (isDark()) {
        // 纯深色底（不透明，不用系统模糊，避免半透明窗口 + DWM 的渲染怪问题）
        return QString::fromUtf8(
            "QFrame#CentralWidget {"
            "  background-color: #1B1B1F;"
            "  border: 1px solid rgba(255,255,255,0.08);"
            "  border-radius: 12px;"
            "}"
        );
    }
    return QString::fromUtf8(
        "QFrame#CentralWidget {"
        "  background-color: #FFFFFF;"
        "  border: 1px solid #D8DFE8;"
        "  border-radius: 12px;"
        "}"
    );
}

inline QString titleBarQss(const QColor &accent)
{
    if (isDark()) {
        // 标题栏：比窗口底略亮一档，带一点高光过渡
        return QString::fromUtf8(
            "QFrame#TitleBar {"
            "  border: none;"
            "  border-top-left-radius: 12px;"
            "  border-top-right-radius: 12px;"
            "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
            "      stop:0 #2C2D34,"
            "      stop:0.55 #25262B,"
            "      stop:1 #202126);"
            "}"
        );
    }
    return QString::fromUtf8(
        "QFrame#TitleBar {"
        "  border: none;"
        "  border-top-left-radius: 12px;"
        "  border-top-right-radius: 12px;"
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        "      stop:0 %1, stop:1 %2);"
        "}"
    ).arg(hex(tint(accent, 0.06)), hex(shade(accent, 0.10)));
}

inline QString titleLabelQss(const QColor &accent)
{
    if (isDark())
        return QString::fromUtf8("color: #F2F4F8; font-size: 11pt; font-weight: bold;");
    QColor text = textOn(shade(accent, 0.10));
    return QString::fromUtf8(
        "color: %1; font-size: 11pt; font-weight: bold;"
    ).arg(hex(text));
}

inline QString titleCaptionQss(const QColor &accent)
{
    if (isDark())
        return QString::fromUtf8("color: rgba(232,236,244,0.55); font-size: 8pt;");
    QColor text = textOn(shade(accent, 0.10));
    QColor sub = text;
    sub.setAlpha(150);
    return QString::fromUtf8("color: %1; font-size: 8pt;").arg(rgba(text, 0.62));
}

inline QString titleButtonQss(const QColor &accent, bool isClose = false)
{
    if (isDark()) {
        QString hover = isClose ? QString("#E5484D")
                                : QString("rgba(255,255,255,0.14)");
        return QString::fromUtf8(
            "QPushButton { background: transparent; border: none; color: #EDEFF4;"
            "  font-size: 11pt; border-radius: 6px; }"
            "QPushButton:hover { background-color: %1; color: #FFFFFF; }"
            "QPushButton:pressed { background-color: rgba(0,0,0,0.28); }"
        ).arg(hover);
    }
    QColor text = textOn(shade(accent, 0.10));
    QString hover = isClose ? QString("#E5484D") : rgba(QColor(255, 255, 255), 0.55);
    QString hoverText = isClose ? QString("#FFFFFF") : hex(text);
    return QString::fromUtf8(
        "QPushButton {"
        "  background: transparent; border: none; color: %1;"
        "  font-size: %3; border-radius: 6px;"
        "}"
        "QPushButton:hover { background-color: %2; color: %4; }"
        "QPushButton:pressed { background-color: rgba(0,0,0,0.12); }"
    ).arg(hex(text))
     .arg(hover)
     .arg(isClose ? QString("11pt") : QString("11pt"))
     .arg(hoverText);
}

// ---------------- 侧栏 / 标签 / 网格 ----------------
inline QString sidebarPanelQss(const QColor &accent)
{
    if (isDark()) {
        return QString::fromUtf8(
            "QFrame#SideBar {"
            "  background-color: #232429;"
            "  border: none;"
            "  border-bottom-left-radius: 12px;"
            "}"
        );
    }
    return QString::fromUtf8(
        "QFrame#SideBar {"
        "  background: %1;"
        "  border: none;"
        "  border-bottom-left-radius: 12px;"
        "}"
    ).arg(hex(tint(accent, 0.88)));
}

inline QString sidebarListQss(const QColor &accent)
{
    if (isDark()) {
        return QString::fromUtf8(
            "QListWidget[sideList=\"true\"] {"
            "  background: transparent; border: none; outline: none;"
            "  font-size: 9pt; color: #C9CFDA;"
            "}"
            "QListWidget[sideList=\"true\"]::item {"
            "  padding: 7px 8px; margin: 2px 3px; border-radius: 8px;"
            "  border: none; color: #C9CFDA;"
            "}"
            "QListWidget[sideList=\"true\"]::item:hover { background: #34353D; }"
            "QListWidget[sideList=\"true\"]::item:selected {"
            "  background: %1; color: #FFFFFF;"
            "}"
        ).arg(hex(accent));
    }
    QColor hoverBg = tint(accent, 0.70);
    QColor selText  = textOn(accent);
    return QString::fromUtf8(
        "QListWidget[sideList=\"true\"] {"
        "  background: transparent; border: none; outline: none;"
        "  font-size: 9pt; color: #33414F;"
        "}"
        "QListWidget[sideList=\"true\"]::item {"
        "  padding: 7px 8px;"
        "  margin: 2px 3px;"
        "  border-radius: 7px;"
        "  border: none;"
        "  color: #33414F;"
        "}"
        "QListWidget[sideList=\"true\"]::item:hover { background: %1; }"
        "QListWidget[sideList=\"true\"]::item:selected {"
        "  background: %2; color: %3;"
        "}"
    ).arg(hex(hoverBg), hex(accent), hex(selText));
}

inline QString showAllCheckQss(const QColor &accent)
{
    if (isDark()) {
        return QString::fromUtf8(
            "QCheckBox#showAllCheck {"
            "  color: #C9CFDA; font-size: 8pt;"
            "  background: #2C2D34;"
            "  border: none; border-radius: 8px;"
            "  padding: 5px 4px; margin: 4px 2px;"
            "}"
            "QCheckBox#showAllCheck:hover { background: #35363F; }"
            "QCheckBox#showAllCheck:checked { color: #FFFFFF; background: %1; }"
        ).arg(hex(accent));
    }
    return QString::fromUtf8(
        "QCheckBox#showAllCheck {"
        "  color: #3A4757; font-size: 8pt;"
        "  background: rgba(255,255,255,0.55);"
        "  border: none; border-radius: 7px;"
        "  padding: 5px 4px; margin: 4px 2px;"
        "}"
        "QCheckBox#showAllCheck:hover { background: rgba(255,255,255,0.85); }"
        "QCheckBox#showAllCheck:checked {"
        "  color: #FFFFFF; background: %1;"
        "}"
    ).arg(hex(accent));
}

inline QString tabStripQss(const QColor &accent)
{
    if (isDark())
        return QString::fromUtf8("QFrame#TabStrip { background-color: #26272E; border: none; }");
    return QString::fromUtf8(
        "QFrame#TabStrip {"
        "  background: %1;"
        "  border: none;"
        "}"
    ).arg(hex(tint(accent, 0.86)));
}

inline QString tabBarQss(const QColor &accent)
{
    if (isDark()) {
        return QString::fromUtf8(
            "QTabBar { background: transparent; border: none; }"
            "QTabBar::tab {"
            "  background: transparent; border: none; color: #AFB6C4;"
            "  border-radius: 10px; padding: 4px 12px; margin: 4px 3px; font-size: 8.5pt;"
            "}"
            "QTabBar::tab:selected {"
            "  background: #383A44; color: #FFFFFF;"
            "}"
            "QTabBar::tab:hover:!selected { background: #2C2D34; }"
            "QTabBar::scroller { width: 0px; }"
        );
    }
    QColor hoverBg = tint(accent, 0.72);
    QColor selText = shade(accent, 0.18);
    return QString::fromUtf8(
        "QTabBar { background: transparent; border: none; }"
        "QTabBar::tab {"
        "  background: transparent; border: none;"
        "  color: #3A4757;"
        "  border-radius: 10px;"
        "  padding: 4px 12px;"
        "  margin: 4px 3px;"
        "  font-size: 8.5pt;"
        "}"
        "QTabBar::tab:selected {"
        "  background: #FFFFFF; color: %1;"
        "}"
        "QTabBar::tab:hover:!selected { background: %2; }"
        "QTabBar::scroller { width: 0px; }"
    ).arg(hex(selText), hex(hoverBg));
}

inline QString searchQss(const QColor &accent)
{
    if (isDark()) {
        return QString::fromUtf8(
            "QLineEdit#searchBox {"
            "  background: #2B2C33;"
            "  border: 1px solid #3A3C46;"
            "  border-radius: 15px; padding: 5px 14px;"
            "  color: #E7E9EE; font-size: 9pt;"
            "  selection-background-color: rgba(76,111,255,0.45);"
            "}"
            "QLineEdit#searchBox:hover { background: #32333C; }"
            "QLineEdit#searchBox:focus {"
            "  background: #35363F; border: 1px solid %1;"
            "}"
        ).arg(hex(accent));
    }
    return QString::fromUtf8(
        "QLineEdit#searchBox {"
        "  background: #F5F7FA;"
        "  border: 1px solid #E5EAF1;"
        "  border-radius: 15px;"
        "  padding: 5px 14px;"
        "  color: #33414F; font-size: 9pt;"
        "  selection-background-color: #CFE3FA;"
        "}"
        "QLineEdit#searchBox:hover { background: #EDF1F6; }"
        "QLineEdit#searchBox:focus {"
        "  background: #FFFFFF; border: 1px solid %1;"
        "}"
    ).arg(hex(accent));
}

inline QString gridQss()
{
    return QString::fromUtf8(
        "QListWidget#iconGrid {"
        "  background: transparent; border: none; outline: none;"
        "}"
        "QListWidget#iconGrid::item { border: none; padding: 0px; }"
        "QListWidget#iconGrid::item:selected { background: transparent; }"
        "QWidget#RightPanel { background: transparent; }"
    );
}

} // namespace AppTheme

#endif // APPTHEME_H


