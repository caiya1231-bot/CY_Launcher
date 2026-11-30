#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QAction>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QSystemTrayIcon>
#include <QColor>
#include <QKeySequence>
#include <QRect>
#include <QPoint>

class RolanWidget;
class QLabel;
class QPushButton;
class QMenu;
class QFrame;

#ifdef Q_OS_WIN
#include <windows.h>
#endif

enum class HotkeyTriggerType : int
{
    None         = 0,
    Keyboard     = 1,
    MouseMiddle  = 2,
    MouseSide1   = 3, // XButton1（侧键前，通常是浏览器"后退"）
    MouseSide2   = 4, // XButton2（侧键后，通常是浏览器"前进"）
};

/* 无边框窗口的拖拽缩放方向位 */
enum ResizeEdge
{
    EdgeNone   = 0,
    EdgeLeft   = 1,
    EdgeRight  = 2,
    EdgeTop    = 4,
    EdgeBottom = 8
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    bool nativeEvent(const QByteArray &eventType, void *message, long *result) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private slots:
    void onSetDataSource();
    void onRefresh();
    void onToggleAutoStart(bool checked);
    void onToggleGlobalHotkey(bool checked);
    void onSetHotkey();
    void onCloseWindow();
    void onMinimizeWindow();
    void onToggleMaximize();
    void onToggleHotkeyWindow();
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void onQuitApp();
    void onThemeCustomColor();
    void onSetBackgroundImage();
    void onClearBackgroundImage();
    void onSetBackgroundOpacity();
    void onOpenDataDir();

private:
    RolanWidget *m_rolanWidget;

    // 标题栏
    QWidget     *m_titleBar;
    QLabel      *m_titleLabel;
    QLabel      *m_titleCaption;
    QPushButton *m_btnMenu;
    QPushButton *m_btnMinimize;
    QPushButton *m_btnMaximize;
    QPushButton *m_btnClose;

    // 主菜单
    QMenu   *m_menuSet;
    QAction *m_actAutoStart;
    QAction *m_actGlobalHotkey;
    QAction *m_actSetHotkey;
    QAction *m_actOpenDataDir;

    // 系统托盘
    QSystemTrayIcon *m_trayIcon;
    QMenu           *m_trayMenu;
    bool             m_forceQuit;

    // 主题
    QColor          m_themeColor;
    QFrame         *m_centralFrame;
    QList<QAction*> m_themePresetActions;
    bool            m_darkMode;        // 深色（豆包风格）
    QAction        *m_actThemeDark;
    QAction        *m_actThemeLight;
    QColor          m_lastLightColor;  // 从深色切回浅色时恢复的强调色

    // 全局快捷键
    bool m_hotkeyEnabled;
    HotkeyTriggerType m_triggerType;
    int  m_keyModifiers;   // Qt::KeyboardModifiers
    int  m_key;            // Qt::Key
    QString m_keyDisplayText;

    int  m_hotkeyId;           // RegisterHotKey 返回的原子 ID
    bool m_mouseHookInstalled;

    // 拖动 / 缩放
    bool    m_dragging;
    QPoint  m_dragStart;
    int     m_resizeEdges;
    bool    m_resizing;
    QRect   m_resizeStartGeo;
    QPoint  m_resizeStartGlobal;

    // 启动宽限期：刚显示的一小段时间内不执行"失焦自动隐藏"，
    // 避免窗口还没被用户看见就直接躲进托盘。
    qint64  m_showMs;
    bool    m_focusGranted;
    bool    m_hideOnBlur;   // 失焦是否自动收起（默认 false）

    void setupUi();
    void applyGlobalStyle();
    void loadSettings();
    void saveSettings();
    void saveWindowGeometry();
    void registerGlobalHotkey();
    void unregisterGlobalHotkey();
    void installMouseHook();
    void uninstallMouseHook();
    void updateAutoStartMenu();
    void setupTrayIcon();
    void applyThemeColor(const QColor &color);
    void setDarkMode(bool on);
    void setupThemeMenu();
    void updateThemeMenuChecks();
    void saveThemeColor(const QColor &color);
    void updateHotkeyMenuText();

    void showWindowAtCursor();
    void toggleWindowVisible();

    bool isAutoStartEnabled();
    void setAutoStart(bool enable);

    static MainWindow *s_instance;
#ifdef Q_OS_WIN
    static HHOOK s_mouseHook;
    static UINT  s_showMsg;      // 第二实例唤起本窗口的自定义消息
    static LRESULT CALLBACK mouseHookProc(int nCode, WPARAM wParam, LPARAM lParam);
#endif
};

#endif // MAINWINDOW_H
