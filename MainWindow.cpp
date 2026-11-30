#include "mainwindow.h"
#include "rolanwidget.h"
#include "apptheme.h"
#include "appconfig.h"

#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QCoreApplication>
#include <QDir>
#include <QApplication>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QEvent>
#include <QShowEvent>
#include <QCloseEvent>
#include <QSystemTrayIcon>
#include <QStyle>
#include <QIcon>
#include <QFrame>
#include <QColorDialog>
#include <QCursor>
#include <QScreen>
#include <QGuiApplication>
#include <QDialog>
#include <QGroupBox>
#include <QRadioButton>
#include <QCheckBox>
#include <QFont>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QDoubleSpinBox>
#include <QGraphicsDropShadowEffect>
#include <QPainter>
#include <QPaintEvent>
#include <QDateTime>
#include <QDesktopServices>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>
#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif
#endif

MainWindow *MainWindow::s_instance = nullptr;
#ifdef Q_OS_WIN
HHOOK MainWindow::s_mouseHook = NULL;
UINT  MainWindow::s_showMsg = 0;
#endif

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_rolanWidget(nullptr)
    , m_titleBar(nullptr)
    , m_titleLabel(nullptr)
    , m_titleCaption(nullptr)
    , m_btnMenu(nullptr)
    , m_btnMinimize(nullptr)
    , m_btnMaximize(nullptr)
    , m_btnClose(nullptr)
    , m_menuSet(nullptr)
    , m_actAutoStart(nullptr)
    , m_actGlobalHotkey(nullptr)
    , m_actSetHotkey(nullptr)
    , m_actOpenDataDir(nullptr)
    , m_trayIcon(nullptr)
    , m_trayMenu(nullptr)
    , m_forceQuit(false)
    , m_themeColor(AppTheme::defaultAccent())
    , m_centralFrame(nullptr)
    , m_darkMode(false)
    , m_actThemeDark(nullptr)
    , m_actThemeLight(nullptr)
    , m_lastLightColor(AppTheme::defaultAccent())
    , m_hotkeyEnabled(false)
    , m_triggerType(HotkeyTriggerType::MouseMiddle)
    , m_keyModifiers(0)
    , m_key(0)
    , m_hotkeyId(0)
    , m_mouseHookInstalled(false)
    , m_dragging(false)
    , m_dragStart()
    , m_resizeEdges(EdgeNone)
    , m_resizing(false)
    , m_resizeStartGeo()
    , m_resizeStartGlobal()
    , m_showMs(0)
    , m_focusGranted(false)
    , m_hideOnBlur(false)
{
    s_instance = this;

    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowTitle(QString::fromUtf8("CY_Launcher"));
    setWindowIcon(QIcon(QString::fromUtf8(":/images/app_icon.png")));
    setMinimumSize(660, 440);
    resize(880, 600);
    setMouseTracking(true);

#ifdef Q_OS_WIN
    if (s_showMsg == 0)
        s_showMsg = RegisterWindowMessageW(L"CY_LAUNCHER_SHOW_MAIN_WINDOW");
#endif

    applyGlobalStyle();
    setupUi();
    setupTrayIcon();
    setupThemeMenu();

    loadSettings();
    applyThemeColor(m_themeColor);
    updateAutoStartMenu();
    updateHotkeyMenuText();
}

MainWindow::~MainWindow()
{
    unregisterGlobalHotkey();
    s_instance = nullptr;
}

// ------------------------------------------------------------------
// 全局样式：应用级 QSS，保证菜单/对话框/滚动条风格统一
// ------------------------------------------------------------------
void MainWindow::applyGlobalStyle()
{
    if (qApp)
        qApp->setStyleSheet(AppTheme::globalQss());
}

// 标题栏按钮图标：直接用 QPainter 画白色线条字形，
// 避免依赖系统字体是否带 ☰/▢/✕ 等字符（缺字形会显示成空白）。
static QIcon windowButtonIcon(int kind)
{
    QPixmap pm(28, 28);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor(255, 255, 255), 3.0);
    p.setPen(pen);

    switch (kind) {
    case 0:   // 汉堡菜单
        p.drawLine(QPointF(8, 9),  QPointF(20, 9));
        p.drawLine(QPointF(8, 14), QPointF(20, 14));
        p.drawLine(QPointF(8, 19), QPointF(20, 19));
        break;
    case 1:   // 最小化
        p.drawLine(QPointF(8, 14), QPointF(20, 14));
        break;
    case 2:   // 最大化
        p.drawRect(QRectF(8.5, 8.5, 11, 11));
        break;
    case 3:   // 关闭
        p.drawLine(QPointF(9, 9), QPointF(19, 19));
        p.drawLine(QPointF(19, 9), QPointF(9, 19));
        break;
    }
    p.end();

    return QIcon(pm);
}

void MainWindow::setupUi()
{
    // 外层宿主：留出 10px 边距用于绘制窗口投影
    QWidget *host = new QWidget(this);
    host->setObjectName(QString::fromUtf8("HostWidget"));
    host->setStyleSheet(QString::fromUtf8("QWidget#HostWidget { background: transparent; }"));

    QVBoxLayout *hostLayout = new QVBoxLayout(host);
    hostLayout->setContentsMargins(10, 10, 10, 10);
    hostLayout->setSpacing(0);

    m_centralFrame = new QFrame(host);
    m_centralFrame->setObjectName(QString::fromUtf8("CentralWidget"));
    m_centralFrame->setFrameShape(QFrame::NoFrame);
    m_centralFrame->setStyleSheet(AppTheme::windowFrameQss());
    hostLayout->addWidget(m_centralFrame, 1);
    // 注：这里不再用 QGraphicsDropShadowEffect。Qt5.9 下"半透明窗口 + 控件级
    // 阴影特效"组合会让整窗只渲染影像缓存的一小块（表现为启动后看不到窗口），
    // 所以阴影改由 MainWindow::paintEvent 自己画。

    QVBoxLayout *rootLayout = new QVBoxLayout(m_centralFrame);
    rootLayout->setContentsMargins(1, 1, 1, 1);
    rootLayout->setSpacing(0);

    // ---------------- 标题栏 ----------------
    m_titleBar = new QFrame(m_centralFrame);
    m_titleBar->setObjectName(QString::fromUtf8("TitleBar"));
    static_cast<QFrame *>(m_titleBar)->setFrameShape(QFrame::NoFrame);
    m_titleBar->setFixedHeight(42);

    QHBoxLayout *titleLayout = new QHBoxLayout(m_titleBar);
    titleLayout->setContentsMargins(14, 0, 8, 0);
    titleLayout->setSpacing(2);

    m_titleLabel = new QLabel(QString::fromUtf8("CY_Launcher"), m_titleBar);
    m_titleLabel->setObjectName(QString::fromUtf8("TitleLabel"));

    m_titleCaption = new QLabel(QString::fromUtf8("快捷启动 · LY 202608"), m_titleBar);
    m_titleCaption->setObjectName(QString::fromUtf8("TitleCaption"));

    titleLayout->addWidget(m_titleLabel, 0, Qt::AlignVCenter);
    titleLayout->addSpacing(10);
    titleLayout->addWidget(m_titleCaption, 0, Qt::AlignVCenter);
    titleLayout->addStretch(1);

    m_btnMenu = new QPushButton(m_titleBar);
    m_btnMinimize = new QPushButton(m_titleBar);
    m_btnMaximize = new QPushButton(m_titleBar);
    m_btnClose = new QPushButton(m_titleBar);

    m_btnMenu->setIcon(windowButtonIcon(0));
    m_btnMinimize->setIcon(windowButtonIcon(1));
    m_btnMaximize->setIcon(windowButtonIcon(2));
    m_btnClose->setIcon(windowButtonIcon(3));

    QList<QPushButton*> titleButtons;
    titleButtons << m_btnMenu << m_btnMinimize << m_btnMaximize << m_btnClose;
    for (int i = 0; i < titleButtons.size(); ++i) {
        QPushButton *b = titleButtons.at(i);
        b->setFixedSize(32, 28);
        b->setIconSize(QSize(14, 14));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
    }

    titleLayout->addWidget(m_btnMenu);
    titleLayout->addSpacing(4);
    titleLayout->addWidget(m_btnMinimize);
    titleLayout->addWidget(m_btnMaximize);
    titleLayout->addWidget(m_btnClose);

    rootLayout->addWidget(m_titleBar);

    // ---------------- 主菜单 ----------------
    m_menuSet = new QMenu(this);

    QAction *actDataSource = new QAction(QString::fromUtf8("设置数据源..."), this);
    actDataSource->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_O));
    m_menuSet->addAction(actDataSource);

    QAction *actRefresh = new QAction(QString::fromUtf8("刷新列表"), this);
    actRefresh->setShortcut(QKeySequence(Qt::Key_F5));
    m_menuSet->addAction(actRefresh);

    m_actOpenDataDir = new QAction(QString::fromUtf8("打开数据源目录"), this);
    m_menuSet->addAction(m_actOpenDataDir);

    m_menuSet->addSeparator();

    m_actAutoStart = new QAction(QString::fromUtf8("开机启动"), this);
    m_actAutoStart->setCheckable(true);
    m_menuSet->addAction(m_actAutoStart);

    m_menuSet->addSeparator();

    m_actGlobalHotkey = new QAction(QString::fromUtf8("启用全局快捷键"), this);
    m_actGlobalHotkey->setCheckable(true);
    m_menuSet->addAction(m_actGlobalHotkey);

    m_actSetHotkey = new QAction(QString::fromUtf8("设置快捷键..."), this);
    m_menuSet->addAction(m_actSetHotkey);

    m_menuSet->addSeparator();

    QMenu *themeMenu = m_menuSet->addMenu(QString::fromUtf8("主题颜色"));

    // ---- 深色 / 浅色 明暗风格（排在强调色菜单之前）----
    QMenu *styleMenu = new QMenu(QString::fromUtf8("界面风格"), this);
    m_menuSet->insertMenu(themeMenu->menuAction(), styleMenu);


    m_actThemeLight = styleMenu->addAction(QString::fromUtf8("浅色（默认）"));
    m_actThemeLight->setCheckable(true);
    connect(m_actThemeLight, &QAction::triggered, this, [this]() {
        setDarkMode(false);
    });

    m_actThemeDark = styleMenu->addAction(QString::fromUtf8("深色（豆包风）"));
    m_actThemeDark->setCheckable(true);
    connect(m_actThemeDark, &QAction::triggered, this, [this]() {
        setDarkMode(true);
    });

    struct ThemePreset { QString name; QString color; };
    QList<ThemePreset> presets;
    presets << ThemePreset{QString::fromUtf8("深海蓝"), "#1976D2"}
            << ThemePreset{QString::fromUtf8("天青"),   "#2E8BC0"}
            << ThemePreset{QString::fromUtf8("森林绿"), "#3A9D5D"}
            << ThemePreset{QString::fromUtf8("琥珀"),   "#D98324"}
            << ThemePreset{QString::fromUtf8("玫瑰"),   "#D6457A"}
            << ThemePreset{QString::fromUtf8("紫罗兰"), "#7C4DC4"}
            << ThemePreset{QString::fromUtf8("石墨"),   "#4A5866"};

    for (int i = 0; i < presets.size(); ++i) {
        const ThemePreset p = presets.at(i);
        QAction *act = themeMenu->addAction(p.name);
        act->setData(p.color);
        act->setCheckable(true);
        connect(act, &QAction::triggered, this, [this, act]() {
            QColor c(act->data().toString());
            if (c.isValid()) {
                applyThemeColor(c);
                saveThemeColor(c);
                updateThemeMenuChecks();
            }
        });
        m_themePresetActions.append(act);
    }

    themeMenu->addSeparator();
    QAction *actCustom = themeMenu->addAction(QString::fromUtf8("自定义颜色..."));
    connect(actCustom, &QAction::triggered, this, &MainWindow::onThemeCustomColor);

    themeMenu->addSeparator();
    QAction *actSetBgImage = themeMenu->addAction(QString::fromUtf8("背景图片..."));
    QAction *actClearBgImage = themeMenu->addAction(QString::fromUtf8("清除背景图片"));
    QAction *actSetBgOpacity = themeMenu->addAction(QString::fromUtf8("背景透明度..."));
    connect(actSetBgImage, &QAction::triggered, this, &MainWindow::onSetBackgroundImage);
    connect(actClearBgImage, &QAction::triggered, this, &MainWindow::onClearBackgroundImage);
    connect(actSetBgOpacity, &QAction::triggered, this, &MainWindow::onSetBackgroundOpacity);

    m_menuSet->addSeparator();
    QAction *actQuit = m_menuSet->addAction(QString::fromUtf8("退出"));

    // ---------------- 内容区 ----------------
    m_rolanWidget = new RolanWidget(m_centralFrame);
    rootLayout->addWidget(m_rolanWidget, 1);

    setCentralWidget(host);

    connect(actDataSource, &QAction::triggered, this, &MainWindow::onSetDataSource);
    connect(actRefresh, &QAction::triggered, this, &MainWindow::onRefresh);
    connect(m_actOpenDataDir, &QAction::triggered, this, &MainWindow::onOpenDataDir);
    connect(m_actAutoStart, &QAction::toggled, this, &MainWindow::onToggleAutoStart);
    connect(m_actGlobalHotkey, &QAction::toggled, this, &MainWindow::onToggleGlobalHotkey);
    connect(m_actSetHotkey, &QAction::triggered, this, &MainWindow::onSetHotkey);
    connect(actQuit, &QAction::triggered, this, &MainWindow::onQuitApp);

    connect(m_btnMenu, &QPushButton::clicked, this, [this]() {
        m_menuSet->exec(m_btnMenu->mapToGlobal(QPoint(-4, m_btnMenu->height() + 6)));
    });
    connect(m_btnClose, &QPushButton::clicked, this, &MainWindow::onCloseWindow);
    connect(m_btnMinimize, &QPushButton::clicked, this, &MainWindow::onMinimizeWindow);
    connect(m_btnMaximize, &QPushButton::clicked, this, &MainWindow::onToggleMaximize);
}

void MainWindow::setupTrayIcon()
{
    m_trayMenu = new QMenu(this);
    QAction *actShow = m_trayMenu->addAction(QString::fromUtf8("显示主窗口"));
    m_trayMenu->addAction(m_actOpenDataDir);
    m_trayMenu->addSeparator();
    QAction *actQuit = m_trayMenu->addAction(QString::fromUtf8("退出"));

    m_trayIcon = new QSystemTrayIcon(this);
    m_trayIcon->setIcon(QIcon(QString::fromUtf8(":/images/app_icon.png")));
    if (m_trayIcon->icon().isNull())
        m_trayIcon->setIcon(windowIcon());
    if (m_trayIcon->icon().isNull())
        m_trayIcon->setIcon(QApplication::style()->standardIcon(QStyle::SP_ComputerIcon));
    m_trayIcon->setToolTip(QString::fromUtf8("CY_Launcher 快捷启动"));
    m_trayIcon->setContextMenu(m_trayMenu);
    m_trayIcon->show();

    connect(m_trayIcon, &QSystemTrayIcon::activated,
            this, &MainWindow::onTrayActivated);
    connect(actShow, &QAction::triggered, this, [this]() {
        showNormal();
        raise();
        activateWindow();
    });
    connect(actQuit, &QAction::triggered, this, &MainWindow::onQuitApp);
}

// ------------------------------------------------------------------
// 鼠标：标题栏拖动 + 四边/四角缩放
// ------------------------------------------------------------------
void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QMainWindow::mousePressEvent(event);
        return;
    }

    if (!isMaximized()) {
        QRect r = rect();
        int border = 6;
        int edges = EdgeNone;
        if (event->pos().x() <= border)              edges |= EdgeLeft;
        if (event->pos().x() >= r.width() - border)  edges |= EdgeRight;
        if (event->pos().y() <= border)              edges |= EdgeTop;
        if (event->pos().y() >= r.height() - border) edges |= EdgeBottom;
        if (edges != EdgeNone) {
            m_resizeEdges = edges;
            m_resizing = true;
            m_resizeStartGeo = geometry();
            m_resizeStartGlobal = event->globalPos();
            event->accept();
            return;
        }
    }

    if (m_titleBar) {
        QRect titleRect(m_titleBar->mapTo(this, QPoint(0, 0)), m_titleBar->size());
        if (titleRect.contains(event->pos())) {
            m_dragStart = event->globalPos() - frameGeometry().topLeft();
            m_dragging = !isMaximized();
            event->accept();
            return;
        }
    }

    QMainWindow::mousePressEvent(event);
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (m_resizing) {
        QPoint d = event->globalPos() - m_resizeStartGlobal;
        QRect g = m_resizeStartGeo;
        int minW = minimumWidth();
        int minH = minimumHeight();

        if (m_resizeEdges & EdgeLeft)   g.setLeft(g.left() + d.x());
        if (m_resizeEdges & EdgeRight)  g.setRight(g.right() + d.x());
        if (m_resizeEdges & EdgeTop)    g.setTop(g.top() + d.y());
        if (m_resizeEdges & EdgeBottom) g.setBottom(g.bottom() + d.y());

        if (g.width() < minW) {
            if (m_resizeEdges & EdgeLeft) g.setLeft(g.right() - minW + 1);
            else                          g.setRight(g.left() + minW - 1);
        }
        if (g.height() < minH) {
            if (m_resizeEdges & EdgeTop)  g.setTop(g.bottom() - minH + 1);
            else                          g.setBottom(g.top() + minH - 1);
        }
        setGeometry(g);
        event->accept();
        return;
    }

    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPos() - m_dragStart);
        event->accept();
        return;
    }

    if (!isMaximized() && !(event->buttons() & Qt::LeftButton)) {
        QRect r = rect();
        int border = 6;
        bool left   = event->pos().x() <= border;
        bool right  = event->pos().x() >= r.width() - border;
        bool top    = event->pos().y() <= border;
        bool bottom = event->pos().y() >= r.height() - border;

        if ((left && top) || (right && bottom))      setCursor(Qt::SizeFDiagCursor);
        else if ((right && top) || (left && bottom)) setCursor(Qt::SizeBDiagCursor);
        else if (left || right)                      setCursor(Qt::SizeHorCursor);
        else if (top || bottom)                      setCursor(Qt::SizeVerCursor);
        else                                         setCursor(Qt::ArrowCursor);
    }

    QMainWindow::mouseMoveEvent(event);
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    m_resizing = false;
    m_resizeEdges = EdgeNone;
    QMainWindow::mouseReleaseEvent(event);
}

void MainWindow::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QRect card = m_centralFrame
            ? QRect(m_centralFrame->mapTo(this, QPoint(0, 0)), m_centralFrame->size())
            : rect().adjusted(10, 10, -10, -10);

    // 手绘柔和投影：多层极淡圆角描边，越靠外越淡
    painter.setBrush(Qt::NoBrush);
    for (int i = 8; i >= 1; --i) {
        QColor c(24, 39, 58);
        c.setAlpha(6);
        painter.setPen(QPen(c, 1.5));
        painter.drawRoundedRect(card.adjusted(-i, -i + 3, i, i + 3),
                                12 + i, 12 + i);
    }

    QMainWindow::paintEvent(event);
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (m_trayIcon && m_trayIcon->isVisible())
            hide();          // Esc 收起窗口，与呼出快捷键对称
        else
            close();
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

// ------------------------------------------------------------------
// 显示 / 关闭 / 失焦收起
// ------------------------------------------------------------------
void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    m_showMs = QDateTime::currentMSecsSinceEpoch();
    m_focusGranted = isActiveWindow();
    if (m_hotkeyEnabled)
        registerGlobalHotkey();
}

void MainWindow::onCloseWindow()
{
    saveWindowGeometry();
    if (m_trayIcon && m_trayIcon->isVisible())
        hide();
    else
        close();
}

void MainWindow::onMinimizeWindow()
{
    saveWindowGeometry();
    showMinimized();
}

void MainWindow::onTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
        if (isVisible() && !isMinimized())
            hide();
        else {
            showNormal();
            raise();
            activateWindow();
        }
    }
}

void MainWindow::onQuitApp()
{
    m_forceQuit = true;
    saveWindowGeometry();
    saveSettings();
    close();
    QApplication::quit();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveWindowGeometry();
    if (!m_forceQuit && m_trayIcon && m_trayIcon->isVisible()) {
        event->ignore();
        hide();
    } else {
        event->accept();
    }
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange) {
        if (isActiveWindow()) {
            m_focusGranted = true;
        } else if (m_hideOnBlur && isVisible() && !isMinimized()) {
            // 点击外部自动收起（Rolan 式交互），但避开三种误判：
            // 1) 菜单/对话框弹出  2) 启动宽限期  3) 窗口从未拿到过焦点
            QTimer::singleShot(150, this, [this]() {
                if (!isActiveWindow() && isVisible() && !isMinimized()
                    && !QApplication::activePopupWidget()
                    && !QApplication::activeModalWidget()
                    && m_focusGranted
                    && (QDateTime::currentMSecsSinceEpoch() - m_showMs) > 1500) {
                    hide();
                }
            });
        }
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::onToggleMaximize()
{
    if (isMaximized()) showNormal();
    else showMaximized();
}

// ------------------------------------------------------------------
// 配置读写
// ------------------------------------------------------------------
void MainWindow::loadSettings()
{
    QSettings s(Cfg::iniPath(), QSettings::IniFormat);
    s.setIniCodec("UTF-8");

    m_hotkeyEnabled = Cfg::read(s, QString::fromUtf8(Cfg::Key::HotkeyEnabled()), false).toBool();
    // 失焦自动收起：默认关闭（当成普通窗口用，拖文件/切窗口不会突然消失）；
    // 想要 Rolan 那种"点一下就收"的体验，把 settings.ini 里 UI/HideOnBlur 设为 true。
    m_hideOnBlur = Cfg::read(s, "UI/HideOnBlur", false).toBool();
    m_triggerType = (HotkeyTriggerType)Cfg::read(
                s, QString::fromUtf8(Cfg::Key::TriggerType()),
                (int)HotkeyTriggerType::MouseMiddle).toInt();
    m_keyModifiers = Cfg::read(s, QString::fromUtf8(Cfg::Key::HotkeyModifiers()), 0).toInt();
    m_key = Cfg::read(s, QString::fromUtf8(Cfg::Key::HotkeyKey()), 0).toInt();
    m_keyDisplayText = Cfg::read(s, QString::fromUtf8(Cfg::Key::HotkeyDisplay()), QString()).toString();

    if (m_keyDisplayText.isEmpty()
        && m_triggerType == HotkeyTriggerType::Keyboard && m_key != 0) {
        QKeySequence seq(m_keyModifiers + m_key);
        m_keyDisplayText = seq.toString(QKeySequence::NativeText);
    }

    if (m_actGlobalHotkey) {
        m_actGlobalHotkey->blockSignals(true);
        m_actGlobalHotkey->setChecked(m_hotkeyEnabled);
        m_actGlobalHotkey->blockSignals(false);
    }

    QString accent = Cfg::read(s, QString::fromUtf8(Cfg::Key::AccentColor()),
                               QString::fromUtf8(AppTheme::defaultAccent())).toString();
    QColor loadedColor(accent);
    if (loadedColor.isValid())
        m_themeColor = loadedColor;

    // 明暗风格 + 磨砂玻璃（都持久化，重启后保持）
    m_darkMode = Cfg::read(s, QString::fromUtf8(Cfg::Key::DarkMode()), false).toBool();
    AppTheme::setDark(m_darkMode);
    if (m_actThemeDark)  m_actThemeDark->setChecked(m_darkMode);
    if (m_actThemeLight) m_actThemeLight->setChecked(!m_darkMode);

    // 窗口位置：恢复后做一次屏幕内校验，避免换显示器后跑到看不见的地方
    QByteArray geo = s.value(QString::fromUtf8(Cfg::Key::WindowGeometry())).toByteArray();
    if (!geo.isEmpty())
        restoreGeometry(geo);

    QRect frame = frameGeometry();
    bool onScreen = false;
    const QList<QScreen*> screens = QGuiApplication::screens();
    for (int i = 0; i < screens.size(); ++i) {
        if (screens.at(i)->availableGeometry().intersects(frame)) {
            onScreen = true;
            break;
        }
    }
    if (!onScreen && QGuiApplication::primaryScreen()) {
        QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
        move(avail.center() - QPoint(width() / 2, height() / 2));
    }
}

void MainWindow::saveSettings()
{
    QSettings s(Cfg::iniPath(), QSettings::IniFormat);
    s.setIniCodec("UTF-8");
    Cfg::write(s, QString::fromUtf8(Cfg::Key::HotkeyEnabled()), m_hotkeyEnabled);
    Cfg::write(s, QString::fromUtf8(Cfg::Key::TriggerType()), (int)m_triggerType);
    Cfg::write(s, QString::fromUtf8(Cfg::Key::HotkeyModifiers()), m_keyModifiers);
    Cfg::write(s, QString::fromUtf8(Cfg::Key::HotkeyKey()), m_key);
    Cfg::write(s, QString::fromUtf8(Cfg::Key::HotkeyDisplay()), m_keyDisplayText);
    s.sync();
}

void MainWindow::saveWindowGeometry()
{
    if (!isVisible() || isMaximized() || isMinimized())
        return;
    QSettings s(Cfg::iniPath(), QSettings::IniFormat);
    s.setIniCodec("UTF-8");
    s.setValue(QString::fromUtf8(Cfg::Key::WindowGeometry()), saveGeometry());
    s.sync();
}

void MainWindow::saveThemeColor(const QColor &color)
{
    QSettings s(Cfg::iniPath(), QSettings::IniFormat);
    s.setIniCodec("UTF-8");
    Cfg::write(s, QString::fromUtf8(Cfg::Key::AccentColor()), color.name());
    s.sync();
}

void MainWindow::setupThemeMenu()
{
    // 主题菜单在 setupUi 中构建，这里保留空实现以便后续扩展
}

void MainWindow::updateThemeMenuChecks()
{
    for (int i = 0; i < m_themePresetActions.size(); ++i) {
        QAction *act = m_themePresetActions.at(i);
        QColor c(act->data().toString());
        act->setChecked(c == m_themeColor);
    }
}

void MainWindow::updateHotkeyMenuText()
{
    QString desc;
    switch (m_triggerType) {
    case HotkeyTriggerType::None:        desc = QString::fromUtf8("未设置"); break;
    case HotkeyTriggerType::Keyboard:    desc = m_keyDisplayText.isEmpty()
                                              ? QString::fromUtf8("键盘组合键")
                                              : m_keyDisplayText; break;
    case HotkeyTriggerType::MouseMiddle: desc = QString::fromUtf8("鼠标中键"); break;
    case HotkeyTriggerType::MouseSide1:  desc = QString::fromUtf8("鼠标侧键1"); break;
    case HotkeyTriggerType::MouseSide2:  desc = QString::fromUtf8("鼠标侧键2"); break;
    }
    if (m_actGlobalHotkey)
        m_actGlobalHotkey->setText(QString::fromUtf8("启用全局快捷键（%1）").arg(desc));
}

// ------------------------------------------------------------------
// 数据源 / 外观
// ------------------------------------------------------------------
void MainWindow::onSetDataSource()
{
    QString curDir = m_rolanWidget->rootDir();
    QString dir = QFileDialog::getExistingDirectory(
                this, QString::fromUtf8("选择数据源根目录"), curDir);
    if (dir.isEmpty()) return;
    dir = QDir::cleanPath(dir);

    QSettings s(Cfg::iniPath(), QSettings::IniFormat);
    s.setIniCodec("UTF-8");
    Cfg::write(s, QString::fromUtf8(Cfg::Key::DataSource()), dir);
    s.sync();

    m_rolanWidget->setRootDir(dir);
    m_rolanWidget->reloadAllGroups();

    QMessageBox::information(this, QString::fromUtf8("数据源"),
                             QString::fromUtf8("数据源已设置并保存：\n%1").arg(dir));
}

void MainWindow::onRefresh()
{
    m_rolanWidget->reloadAllGroups();
}

void MainWindow::onOpenDataDir()
{
    QString dir = m_rolanWidget->rootDir();
    if (dir.isEmpty() || !QDir(dir).exists()) {
        QMessageBox::warning(this, QString::fromUtf8("打开数据源目录"),
                             QString::fromUtf8("数据源目录不存在，请先在菜单中设置数据源。"));
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void MainWindow::applyThemeColor(const QColor &color)
{
    m_themeColor = color;

    // 全局 QSS 与明暗风格绑定，切换风格时必须重刷一次
    applyGlobalStyle();

    if (m_titleBar)
        m_titleBar->setStyleSheet(AppTheme::titleBarQss(color));
    if (m_titleLabel)
        m_titleLabel->setStyleSheet(AppTheme::titleLabelQss(color));
    if (m_titleCaption)
        m_titleCaption->setStyleSheet(AppTheme::titleCaptionQss(color));
    if (m_btnMenu)
        m_btnMenu->setStyleSheet(AppTheme::titleButtonQss(color));
    if (m_btnMinimize)
        m_btnMinimize->setStyleSheet(AppTheme::titleButtonQss(color));
    if (m_btnMaximize)
        m_btnMaximize->setStyleSheet(AppTheme::titleButtonQss(color));
    if (m_btnClose)
        m_btnClose->setStyleSheet(AppTheme::titleButtonQss(color, true));
    if (m_centralFrame)
        m_centralFrame->setStyleSheet(AppTheme::windowFrameQss());
    if (m_rolanWidget)
        m_rolanWidget->setDarkMode(m_darkMode, color);

    updateThemeMenuChecks();
}

// ------------------------------------------------------------------
// 明暗风格切换：深色 = 豆包风深灰底（纯色，不做系统模糊）
// ------------------------------------------------------------------
void MainWindow::setDarkMode(bool on)
{
    if (on && !m_darkMode) {
        // 记下浅色强调色，回切时恢复（深色有自己更亮的一套蓝）
        m_lastLightColor = m_themeColor.isValid() ? m_themeColor
                                                  : QColor(AppTheme::defaultAccent());
    }

    m_darkMode = on;
    AppTheme::setDark(on);

    if (m_actThemeDark)  m_actThemeDark->setChecked(on);
    if (m_actThemeLight) m_actThemeLight->setChecked(!on);

    QColor accent = on ? QColor(AppTheme::darkAccent())
                       : (m_lastLightColor.isValid() ? m_lastLightColor
                                                     : QColor(AppTheme::defaultAccent()));

    applyThemeColor(accent);
    saveThemeColor(accent);

    QSettings s(Cfg::iniPath(), QSettings::IniFormat);
    s.setIniCodec("UTF-8");
    Cfg::write(s, QString::fromUtf8(Cfg::Key::DarkMode()), on);
    s.sync();

    update();
}

void MainWindow::onThemeCustomColor()
{
    QColor c = QColorDialog::getColor(m_themeColor, this,
                                      QString::fromUtf8("选择主题颜色"));
    if (c.isValid()) {
        applyThemeColor(c);
        saveThemeColor(c);
        updateThemeMenuChecks();
    }
}

void MainWindow::onSetBackgroundImage()
{
    QString path = QFileDialog::getOpenFileName(this,
        QString::fromUtf8("选择背景图片"), QString(),
        QString::fromUtf8("图片文件 (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"));
    if (path.isEmpty()) return;
    m_rolanWidget->setBgImagePath(path);
    m_rolanWidget->saveIconSettings();
    m_rolanWidget->update();
}

void MainWindow::onClearBackgroundImage()
{
    m_rolanWidget->setBgImagePath(QString());
    m_rolanWidget->saveIconSettings();
    m_rolanWidget->update();
}

void MainWindow::onSetBackgroundOpacity()
{
    QDialog dlg(this);
    dlg.setWindowTitle(QString::fromUtf8("设置背景透明度"));
    dlg.setMinimumWidth(360);

    QVBoxLayout *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(18, 18, 18, 14);
    lay->setSpacing(10);

    QLabel *tip = new QLabel(QString::fromUtf8("透明度（0.0 全透明 ~ 1.0 不透明）"), &dlg);
    lay->addWidget(tip);

    QDoubleSpinBox *spin = new QDoubleSpinBox(&dlg);
    spin->setRange(0.0, 1.0);
    spin->setSingleStep(0.05);
    spin->setDecimals(2);
    spin->setValue(m_rolanWidget->bgOpacity());
    lay->addWidget(spin);

    QDialogButtonBox *btns = new QDialogButtonBox(
                QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(btns);

    if (dlg.exec() == QDialog::Accepted) {
        m_rolanWidget->setBgOpacity(spin->value());
        m_rolanWidget->saveIconSettings();
        m_rolanWidget->update();
    }
}

// ------------------------------------------------------------------
// 开机自启
// ------------------------------------------------------------------
bool MainWindow::isAutoStartEnabled()
{
#ifdef Q_OS_WIN
    QSettings s(QString::fromUtf8("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                QSettings::NativeFormat);
    return s.value(QString::fromUtf8("CY_Launcher"), QString()).toString()
           == QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
#else
    return false;
#endif
}

void MainWindow::setAutoStart(bool enable)
{
#ifdef Q_OS_WIN
    QSettings s(QString::fromUtf8("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                QSettings::NativeFormat);
    if (enable) {
        s.setValue(QString::fromUtf8("CY_Launcher"),
                   QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
    } else {
        s.remove(QString::fromUtf8("CY_Launcher"));
    }
#endif
}

void MainWindow::updateAutoStartMenu()
{
    m_actAutoStart->blockSignals(true);
    m_actAutoStart->setChecked(isAutoStartEnabled());
    m_actAutoStart->blockSignals(false);
}

void MainWindow::onToggleAutoStart(bool checked)
{
    setAutoStart(checked);
}

// ------------------------------------------------------------------
// 全局快捷键
// ------------------------------------------------------------------
void MainWindow::onToggleGlobalHotkey(bool checked)
{
    m_hotkeyEnabled = checked;
    saveSettings();
    if (checked) {
        registerGlobalHotkey();
        QString desc;
        switch (m_triggerType) {
        case HotkeyTriggerType::None:        desc = QString::fromUtf8("未设置触发方式"); break;
        case HotkeyTriggerType::Keyboard:    desc = m_keyDisplayText.isEmpty()
                                                  ? QString::fromUtf8("键盘组合键")
                                                  : m_keyDisplayText; break;
        case HotkeyTriggerType::MouseMiddle: desc = QString::fromUtf8("鼠标中键"); break;
        case HotkeyTriggerType::MouseSide1:  desc = QString::fromUtf8("鼠标侧键1"); break;
        case HotkeyTriggerType::MouseSide2:  desc = QString::fromUtf8("鼠标侧键2"); break;
        }
        QMessageBox::information(this, QString::fromUtf8("全局快捷键"),
                                 QString::fromUtf8("已开启全局快捷键：\n%1  显示/隐藏窗口").arg(desc));
    } else {
        unregisterGlobalHotkey();
    }
}

class KeyGrabLineEdit : public QLineEdit
{
public:
    explicit KeyGrabLineEdit(QWidget *parent = nullptr)
        : QLineEdit(parent), m_capturedModifiers(0), m_capturedKey(0)
    {
        setReadOnly(true);
        setPlaceholderText(QString::fromUtf8("请按下键盘组合键（如 Ctrl + Alt + A）"));
        setFocusPolicy(Qt::StrongFocus);
    }

    int modifiers() const { return m_capturedModifiers; }
    int key()       const { return m_capturedKey; }
    QString displayText() const { return m_displayText; }

    void setKey(int mod, int k, const QString &text)
    {
        m_capturedModifiers = mod;
        m_capturedKey = k;
        m_displayText = text;
        setText(text);
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        int mod = 0;
        if (event->modifiers() & Qt::ControlModifier) mod |= Qt::CTRL;
        if (event->modifiers() & Qt::AltModifier)     mod |= Qt::ALT;
        if (event->modifiers() & Qt::ShiftModifier)   mod |= Qt::SHIFT;
        if (event->modifiers() & Qt::MetaModifier)    mod |= Qt::META;

        int k = event->key();
        // 忽略纯修饰键
        if (k == Qt::Key_Control || k == Qt::Key_Alt || k == Qt::Key_Shift
            || k == Qt::Key_Meta || k == Qt::Key_Super_L || k == Qt::Key_Super_R
            || k == Qt::Key_Hyper_L || k == Qt::Key_Hyper_R) {
            m_capturedModifiers = mod;
            m_capturedKey = 0;
            m_displayText = QKeySequence(mod).toString(QKeySequence::NativeText);
            setText(m_displayText);
            return;
        }

        int fullCode = mod | k;
        m_capturedModifiers = mod;
        m_capturedKey = k;
        m_displayText = QKeySequence(fullCode).toString(QKeySequence::NativeText);
        setText(m_displayText);
        event->accept();
    }

private:
    int m_capturedModifiers;
    int m_capturedKey;
    QString m_displayText;
};

class HotkeySettingsDialog : public QDialog
{
public:
    HotkeySettingsDialog(HotkeyTriggerType type, int keyMod, int key,
                         const QString &displayText, QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle(QString::fromUtf8("设置全局快捷键"));
        setMinimumWidth(440);

        QVBoxLayout *root = new QVBoxLayout(this);
        root->setSpacing(12);
        root->setContentsMargins(18, 18, 18, 14);

        QGroupBox *triggerGroup = new QGroupBox(QString::fromUtf8("触发方式"), this);
        QVBoxLayout *tgLayout = new QVBoxLayout(triggerGroup);
        tgLayout->setSpacing(8);
        tgLayout->setContentsMargins(14, 16, 14, 12);

        rbtnMouseMiddle = new QRadioButton(QString::fromUtf8("鼠标中键"), this);
        rbtnMouseSide1  = new QRadioButton(QString::fromUtf8("鼠标侧键1（后退）"), this);
        rbtnMouseSide2  = new QRadioButton(QString::fromUtf8("鼠标侧键2（前进）"), this);
        rbtnKeyboard    = new QRadioButton(QString::fromUtf8("键盘组合键"), this);

        tgLayout->addWidget(rbtnMouseMiddle);
        tgLayout->addWidget(rbtnMouseSide1);
        tgLayout->addWidget(rbtnMouseSide2);
        tgLayout->addWidget(rbtnKeyboard);

        QHBoxLayout *kbRow = new QHBoxLayout();
        kbRow->addSpacing(22);
        QLabel *hint = new QLabel(QString::fromUtf8("按键："), this);
        keyEdit = new KeyGrabLineEdit(this);
        keyEdit->setMinimumHeight(28);
        if (type == HotkeyTriggerType::Keyboard)
            keyEdit->setKey(keyMod, key, displayText);
        kbRow->addWidget(hint);
        kbRow->addWidget(keyEdit, 1);
        tgLayout->addLayout(kbRow);

        switch (type) {
        case HotkeyTriggerType::Keyboard:    rbtnKeyboard->setChecked(true);    break;
        case HotkeyTriggerType::MouseSide1:  rbtnMouseSide1->setChecked(true);  break;
        case HotkeyTriggerType::MouseSide2:  rbtnMouseSide2->setChecked(true);  break;
        default:                             rbtnMouseMiddle->setChecked(true); break;
        }
        connect(rbtnKeyboard, &QRadioButton::toggled, keyEdit,
                [this](bool checked) { keyEdit->setEnabled(checked); });
        keyEdit->setEnabled(rbtnKeyboard->isChecked());

        root->addWidget(triggerGroup);

        QLabel *tip = new QLabel(
            QString::fromUtf8("提示：呼出的窗口会出现在鼠标位置并置于顶层，失去焦点后自动收起到托盘。\n"
                              "注意：选择鼠标中键或侧键后，该按键的原有功能会被全局屏蔽。"), this);
        tip->setWordWrap(true);
        tip->setStyleSheet(AppTheme::isDark()
            ? QString::fromUtf8("color: #9AA2B0; font-size: 8.5pt;")
            : QString::fromUtf8("color: #616B78; font-size: 8.5pt;"));
        root->addWidget(tip);

        QDialogButtonBox *bbox = new QDialogButtonBox(
                    QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(bbox, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(bbox, &QDialogButtonBox::rejected, this, &QDialog::reject);
        root->addWidget(bbox);

        resultType = HotkeyTriggerType::MouseMiddle;
        resultMod = 0;
        resultKey = 0;
    }

    void collectResult()
    {
        if (rbtnKeyboard->isChecked()) {
            resultType = HotkeyTriggerType::Keyboard;
            if (keyEdit->key() == 0) {
                resultMod = 0;
                resultKey = 0;
                resultDisplay.clear();
                return;
            }
            resultMod = keyEdit->modifiers();
            resultKey = keyEdit->key();
            resultDisplay = keyEdit->displayText();
        } else if (rbtnMouseSide1->isChecked()) {
            resultType = HotkeyTriggerType::MouseSide1;
        } else if (rbtnMouseSide2->isChecked()) {
            resultType = HotkeyTriggerType::MouseSide2;
        } else {
            resultType = HotkeyTriggerType::MouseMiddle;
        }
    }

    HotkeyTriggerType resultType;
    int resultMod;
    int resultKey;
    QString resultDisplay;

private:
    QRadioButton *rbtnMouseMiddle;
    QRadioButton *rbtnMouseSide1;
    QRadioButton *rbtnMouseSide2;
    QRadioButton *rbtnKeyboard;
    KeyGrabLineEdit *keyEdit;
};

void MainWindow::onSetHotkey()
{
    HotkeySettingsDialog dlg(m_triggerType, m_keyModifiers, m_key, m_keyDisplayText, this);
    if (dlg.exec() != QDialog::Accepted) return;
    dlg.collectResult();

    bool wasEnabled = m_hotkeyEnabled;
    if (wasEnabled)
        unregisterGlobalHotkey();

    m_triggerType = dlg.resultType;
    m_keyModifiers = dlg.resultMod;
    m_key = dlg.resultKey;
    m_keyDisplayText = dlg.resultDisplay;

    if (m_triggerType == HotkeyTriggerType::Keyboard && m_key == 0) {
        QMessageBox::warning(this, QString::fromUtf8("快捷键"),
                             QString::fromUtf8("键盘组合键设置不完整，已自动切换为鼠标中键。"));
        m_triggerType = HotkeyTriggerType::MouseMiddle;
    }

    saveSettings();
    updateHotkeyMenuText();

    if (wasEnabled)
        registerGlobalHotkey();
}

void MainWindow::toggleWindowVisible()
{
    if (isVisible() && !isMinimized())
        hide();
    else
        showWindowAtCursor();
}

void MainWindow::showWindowAtCursor()
{
    QPoint cursorPos = QCursor::pos();
    if (isMaximized())
        showNormal();

    QSize winSize = size();
    int targetX = cursorPos.x() - winSize.width() / 2;
    int targetY = cursorPos.y() - winSize.height() / 3;

    QScreen *screen = nullptr;
    const QList<QScreen*> screens = QGuiApplication::screens();
    for (int i = 0; i < screens.size(); ++i) {
        if (screens.at(i)->geometry().contains(cursorPos)) {
            screen = screens.at(i);
            break;
        }
    }
    if (!screen && !screens.isEmpty())
        screen = screens.first();
    if (screen) {
        QRect avail = screen->availableGeometry();
        if (targetX < avail.left())   targetX = avail.left();
        if (targetY < avail.top())    targetY = avail.top();
        if (targetX + winSize.width()  > avail.right())
            targetX = avail.right() - winSize.width();
        if (targetY + winSize.height() > avail.bottom())
            targetY = avail.bottom() - winSize.height();
    }

    move(targetX, targetY);

#ifdef Q_OS_WIN
    HWND hwnd = HWND(winId());
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);
#endif
    showNormal();
    raise();
    activateWindow();
#ifdef Q_OS_WIN
    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#endif
}

void MainWindow::onToggleHotkeyWindow()
{
    toggleWindowVisible();
}

// ------------------------------------------------------------------
// 快捷键注册
// ------------------------------------------------------------------
#ifdef Q_OS_WIN
static UINT modifierToWinMod(int qtMod)
{
    UINT m = 0;
    if (qtMod & Qt::CTRL)  m |= MOD_CONTROL;
    if (qtMod & Qt::ALT)   m |= MOD_ALT;
    if (qtMod & Qt::SHIFT) m |= MOD_SHIFT;
    if (qtMod & Qt::META)  m |= MOD_WIN;
    return m;
}

static UINT qtKeyToWinKey(int qtKey)
{
    if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9)
        return (UINT)(qtKey - Qt::Key_0 + '0');
    if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z)
        return (UINT)(qtKey - Qt::Key_A + 'A');
    if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F24)
        return (UINT)(VK_F1 + (qtKey - Qt::Key_F1));
    switch (qtKey) {
    case Qt::Key_Space:     return VK_SPACE;
    case Qt::Key_Return:
    case Qt::Key_Enter:     return VK_RETURN;
    case Qt::Key_Escape:    return VK_ESCAPE;
    case Qt::Key_Tab:       return VK_TAB;
    case Qt::Key_Backspace: return VK_BACK;
    case Qt::Key_Delete:    return VK_DELETE;
    case Qt::Key_Insert:    return VK_INSERT;
    case Qt::Key_Home:      return VK_HOME;
    case Qt::Key_End:       return VK_END;
    case Qt::Key_PageUp:    return VK_PRIOR;
    case Qt::Key_PageDown:  return VK_NEXT;
    case Qt::Key_Up:        return VK_UP;
    case Qt::Key_Down:      return VK_DOWN;
    case Qt::Key_Left:      return VK_LEFT;
    case Qt::Key_Right:     return VK_RIGHT;
    default: break;
    }
    return 0;
}
#endif

void MainWindow::registerGlobalHotkey()
{
#ifdef Q_OS_WIN
    unregisterGlobalHotkey();

    if (m_triggerType == HotkeyTriggerType::None) return;

    if (m_triggerType == HotkeyTriggerType::Keyboard) {
        if (m_key == 0) return;
        UINT winMod = modifierToWinMod(m_keyModifiers);
        UINT winKey = qtKeyToWinKey(m_key);
        if (winKey == 0) {
            QMessageBox::warning(this, QString::fromUtf8("全局快捷键"),
                                 QString::fromUtf8("当前按键不支持作为全局快捷键。"));
            return;
        }
        QString atomName = QString("CY_Launcher_Hotkey_%1_%2").arg(winMod).arg(winKey);
        ATOM atom = GlobalAddAtom((const wchar_t*)atomName.utf16());
        if (atom == 0) {
            QMessageBox::warning(this, QString::fromUtf8("全局快捷键"),
                                 QString::fromUtf8("注册快捷键失败（创建原子失败）。"));
            return;
        }
        m_hotkeyId = (int)atom;
        bool ok = RegisterHotKey(HWND(winId()), m_hotkeyId,
                                 winMod | MOD_NOREPEAT, winKey);
        if (!ok) {
            DWORD err = GetLastError();
            GlobalDeleteAtom(atom);
            m_hotkeyId = 0;
            QMessageBox::warning(this, QString::fromUtf8("全局快捷键"),
                                 QString::fromUtf8("注册快捷键失败（可能已被其他程序占用）。\n错误码：%1").arg(err));
        }
    } else {
        installMouseHook();
    }
#endif
}

void MainWindow::unregisterGlobalHotkey()
{
#ifdef Q_OS_WIN
    uninstallMouseHook();
    if (m_hotkeyId != 0) {
        UnregisterHotKey(HWND(winId()), m_hotkeyId);
        GlobalDeleteAtom((ATOM)m_hotkeyId);
        m_hotkeyId = 0;
    }
#endif
}

void MainWindow::installMouseHook()
{
#ifdef Q_OS_WIN
    if (m_mouseHookInstalled) return;
    s_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouseHookProc,
                                    GetModuleHandle(NULL), 0);
    m_mouseHookInstalled = (s_mouseHook != NULL);
#endif
}

void MainWindow::uninstallMouseHook()
{
#ifdef Q_OS_WIN
    if (s_mouseHook != NULL) {
        UnhookWindowsHookEx(s_mouseHook);
        s_mouseHook = NULL;
    }
    m_mouseHookInstalled = false;
#endif
}

#ifdef Q_OS_WIN
LRESULT CALLBACK MainWindow::mouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && s_instance) {
        bool trigger = false;
        if (s_instance->m_triggerType == HotkeyTriggerType::MouseMiddle
            && wParam == WM_MBUTTONDOWN) {
            trigger = true;
        } else if (wParam == WM_XBUTTONDOWN) {
            PMSLLHOOKSTRUCT phook = (PMSLLHOOKSTRUCT)lParam;
            DWORD mouseData = HIWORD(phook->mouseData);
            if (s_instance->m_triggerType == HotkeyTriggerType::MouseSide1
                && mouseData == XBUTTON1) {
                trigger = true;
            } else if (s_instance->m_triggerType == HotkeyTriggerType::MouseSide2
                       && mouseData == XBUTTON2) {
                trigger = true;
            }
        }
        if (trigger) {
            MainWindow *self = s_instance;
            QMetaObject::invokeMethod(self, "onToggleHotkeyWindow",
                                      Qt::QueuedConnection);
            return 1;   // 屏蔽后续传递，避免浏览器前进/后退等附带动作
        }
    }
    return CallNextHookEx(s_mouseHook, nCode, wParam, lParam);
}
#endif

bool MainWindow::nativeEvent(const QByteArray &eventType, void *message, long *result)
{
#ifdef Q_OS_WIN
    Q_UNUSED(eventType);
    MSG *msg = static_cast<MSG*>(message);
    if (msg->message == WM_HOTKEY && msg->wParam == (WPARAM)m_hotkeyId) {
        toggleWindowVisible();
        *result = 0;
        return true;
    }
    if (s_showMsg != 0 && msg->message == s_showMsg) {
        // 第二个实例请求唤起：显示并带到前台
        if (isVisible() && isActiveWindow())
            hide();
        else
            showWindowAtCursor();
        *result = 0;
        return true;
    }
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
}
