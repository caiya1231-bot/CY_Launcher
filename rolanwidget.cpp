#include "rolanwidget.h"
#include "groupconfig.h"
#include "filescanner.h"
#include "iconprovider.h"
#include "indexstore.h"
#include "appconfig.h"
#include "apptheme.h"

#include <QFile>
#include <QTextStream>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QApplication>
#include <QStyle>
#include <QMessageBox>
#include <QProcess>
#include <QDesktopServices>
#include <QTabBar>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QShortcut>
#include <QSettings>
#include <QFile>
#include <QInputDialog>
#include <QClipboard>
#include <QFont>
#include <QPainter>
#include <QPixmap>
#include <QDateTime>
#include <algorithm>
#include <QtConcurrent>

const QString RolanWidget::CAT_ALL_MARK = QString::fromUtf8("__ALL__");

RolanWidget::RolanWidget(QWidget *parent)
    : QWidget(parent)
    , m_groupList(nullptr)
    , m_showAllCheck(nullptr)
    , m_leftPanel(nullptr)
    , m_rightPanel(nullptr)
    , m_tabStrip(nullptr)
    , m_categoryList(nullptr)
    , m_tabBar(nullptr)
    , m_searchBox(nullptr)
    , m_rootMode(false)
    , m_loading(true)
    , m_iconGrid(nullptr)
    , m_iconDelegate(nullptr)
    , m_orderSaveTimer(nullptr)
    , m_scanWatcher(nullptr)
    , m_tabsWatcher(nullptr)
    , m_scanGen(0)
    , m_iconFillTimer(nullptr)
    , m_iconFillBusy(false)
    , m_iconFillWatcher(nullptr)
    , m_refreshWatcher(nullptr)
    , m_refreshTimer(nullptr)
    , m_refreshDone(0)
    , m_refreshPending(false)
    , m_viewStale(false)
    , m_singleClickLaunch(true)
    , m_lastActivity(0)
    , m_iconSize(48)
    , m_gridWidth(108)
    , m_gridHeight(118)
    , m_showAll(false)
    , m_accent(QString::fromUtf8(AppTheme::defaultAccent()))
    , m_bgOpacity(0.5)
{
    loadSettings();
    m_lastActivity = QDateTime::currentMSecsSinceEpoch();
    setAcceptDrops(true);
    setupUi();

    m_scanWatcher = new QFutureWatcher<QStringList>(this);
    connect(m_scanWatcher, &QFutureWatcher<QStringList>::finished,
            this, &RolanWidget::onScanFinished);

    m_tabsWatcher = new QFutureWatcher<QStringList>(this);
    connect(m_tabsWatcher, &QFutureWatcher<QStringList>::finished,
            this, &RolanWidget::onTabsScanFinished);

    m_iconFillTimer = new QTimer(this);
    m_iconFillTimer->setInterval(15);
    connect(m_iconFillTimer, &QTimer::timeout, this, &RolanWidget::fillIconsStep);

    m_iconFillWatcher = new QFutureWatcher<IconFillResult>(this);
    connect(m_iconFillWatcher, &QFutureWatcher<IconFillResult>::finished,
            this, &RolanWidget::onIconFillFinished);

    // 空闲后台刷新索引：一段时间没人操作才动，别跟用户抢网络盘
    m_refreshWatcher = new QFutureWatcher<QPair<QString, IndexStore::DirEntry> >(this);
    connect(m_refreshWatcher, &QFutureWatcher<QPair<QString, IndexStore::DirEntry> >::finished,
            this, &RolanWidget::onRefreshFinished);

    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setInterval(400);
    connect(m_refreshTimer, &QTimer::timeout, this, &RolanWidget::onRefreshTick);

    // 启动先读本地索引（毫秒级），界面立刻有东西
    m_index.load(m_rootDir);

    // 数据源可能在网络盘，扫描要好几秒；先让窗口显示出来再加载，
    // 否则"启动后什么都没有/像没反应"的体感缺陷会复现。
    QTimer::singleShot(0, this, [this]() {
        m_loading = true;
        reloadAllGroups();
        update();
    });
}

void RolanWidget::loadSettings()
{
    QSettings s(Cfg::iniPath(), QSettings::IniFormat);
    s.setIniCodec("UTF-8");

    m_rootDir = Cfg::read(s, QString::fromUtf8(Cfg::Key::DataSource()), QString())
            .toString().trimmed();

    if (m_rootDir.isEmpty() || !QDir(m_rootDir).exists()) {
        m_rootDir = QCoreApplication::applicationDirPath()
                    + QDir::separator() + QString::fromUtf8("Shortcuts");
        QDir().mkpath(m_rootDir);
    }

    m_iconSize    = Cfg::read(s, QString::fromUtf8(Cfg::Key::IconSize()), 48).toInt();
    m_gridWidth   = Cfg::read(s, QString::fromUtf8(Cfg::Key::GridWidth()), 108).toInt();
    m_gridHeight  = Cfg::read(s, QString::fromUtf8(Cfg::Key::GridHeight()), 118).toInt();
    m_bgImagePath = Cfg::read(s, QString::fromUtf8(Cfg::Key::BackgroundImage()), QString()).toString();
    m_bgOpacity   = Cfg::read(s, QString::fromUtf8(Cfg::Key::BackgroundOpacity()), 0.5).toDouble();
    m_singleClickLaunch = Cfg::read(s, QString::fromUtf8(Cfg::Key::SingleClickLaunch()), true).toBool();

    if (m_gridWidth < m_iconSize + 12)  m_gridWidth = m_iconSize + 12;
    if (m_gridHeight < m_iconSize + 22) m_gridHeight = m_iconSize + 22;
}

void RolanWidget::saveIconSettings()
{
    QSettings s(Cfg::iniPath(), QSettings::IniFormat);
    s.setIniCodec("UTF-8");
    Cfg::write(s, QString::fromUtf8(Cfg::Key::IconSize()), m_iconSize);
    Cfg::write(s, QString::fromUtf8(Cfg::Key::GridWidth()), m_gridWidth);
    Cfg::write(s, QString::fromUtf8(Cfg::Key::GridHeight()), m_gridHeight);
    Cfg::write(s, QString::fromUtf8(Cfg::Key::BackgroundImage()), m_bgImagePath);
    Cfg::write(s, QString::fromUtf8(Cfg::Key::BackgroundOpacity()), m_bgOpacity);
    s.sync();
}

void RolanWidget::applyIconSettings()
{
    if (!m_iconGrid) return;
    m_iconGrid->setIconSize(QSize(m_iconSize, m_iconSize));
    m_iconGrid->setGridSize(QSize(m_gridWidth, m_gridHeight));
    if (m_iconDelegate) {
        m_iconDelegate->setItemSize(QSize(m_gridWidth, m_gridHeight));
        m_iconDelegate->setAccentColor(m_accent);
    }
    m_iconGrid->viewport()->update();
}

void RolanWidget::applyIconMetrics(int iconSize)
{
    // 图标越大格子同步放大，保证名称两行不被裁切
    switch (iconSize) {
    case 32: m_iconSize = 32; m_gridWidth = 72;  m_gridHeight = 92;  break;
    case 48: m_iconSize = 48; m_gridWidth = 108; m_gridHeight = 118; break;
    case 64: m_iconSize = 64; m_gridWidth = 112; m_gridHeight = 134; break;
    default: m_iconSize = 96; m_gridWidth = 148; m_gridHeight = 176; break;
    }

    saveIconSettings();
    applyIconSettings();
    loadIconsForCurrent();
}

void RolanWidget::setupUi()
{
    setObjectName(QString::fromUtf8("RolanWidget"));

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // ---------- 顶部大类标签条 ----------
    // 用 QFrame 而不是 QWidget：QFrame 原生支持 QSS 背景（含圆角），
    // 纯 QWidget 在重设样式后经常不刷新底色。
    m_tabStrip = new QFrame(this);
    static_cast<QFrame *>(m_tabStrip)->setFrameShape(QFrame::NoFrame);
    m_tabStrip->setObjectName(QString::fromUtf8("TabStrip"));
    m_tabStrip->setStyleSheet(AppTheme::tabStripQss(m_accent));

    QHBoxLayout *tabLayout = new QHBoxLayout(m_tabStrip);
    tabLayout->setContentsMargins(8, 3, 8, 3);
    tabLayout->setSpacing(0);

    m_tabBar = new QTabBar(m_tabStrip);
    m_tabBar->setDrawBase(false);
    m_tabBar->setExpanding(false);
    m_tabBar->setTabsClosable(false);
    m_tabBar->setMovable(false);
    m_tabBar->setFocusPolicy(Qt::NoFocus);
    m_tabBar->setUsesScrollButtons(true);
    m_tabBar->setElideMode(Qt::ElideRight);
    m_tabBar->setStyleSheet(AppTheme::tabBarQss(m_accent));
    tabLayout->addWidget(m_tabBar, 1);

    mainLayout->addWidget(m_tabStrip);

    // ---------- 主体 ----------
    QHBoxLayout *bodyLayout = new QHBoxLayout();
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    m_leftPanel = new QFrame(this);
    m_leftPanel->setObjectName(QString::fromUtf8("SideBar"));
    static_cast<QFrame *>(m_leftPanel)->setFrameShape(QFrame::NoFrame);
    m_leftPanel->setFixedWidth(132);
    m_leftPanel->setStyleSheet(AppTheme::sidebarPanelQss(m_accent));

    QVBoxLayout *leftLayout = new QVBoxLayout(m_leftPanel);
    leftLayout->setContentsMargins(6, 8, 6, 8);
    leftLayout->setSpacing(4);

    m_groupList = new QListWidget(m_leftPanel);
    m_groupList->setProperty("sideList", true);
    m_groupList->setSpacing(1);
    m_groupList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_groupList->setFocusPolicy(Qt::NoFocus);
    m_groupList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_groupList->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_groupList->setFont(QFont(QString::fromUtf8("Microsoft YaHei"), 9));
    m_groupList->setWordWrap(true);
    m_groupList->setStyleSheet(AppTheme::sidebarListQss(m_accent));
    leftLayout->addWidget(m_groupList, 1);

    m_showAllCheck = new QCheckBox(QString::fromUtf8("显示已屏蔽"), m_leftPanel);
    m_showAllCheck->setObjectName(QString::fromUtf8("showAllCheck"));
    m_showAllCheck->setCursor(Qt::PointingHandCursor);
    m_showAllCheck->setStyleSheet(AppTheme::showAllCheckQss(m_accent));
    leftLayout->addWidget(m_showAllCheck);

    m_categoryList = new QListWidget(m_leftPanel);
    m_categoryList->setProperty("sideList", true);
    m_categoryList->setSpacing(1);
    m_categoryList->setFocusPolicy(Qt::NoFocus);
    m_categoryList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_categoryList->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_categoryList->setFont(QFont(QString::fromUtf8("Microsoft YaHei"), 9));
    m_categoryList->setStyleSheet(AppTheme::sidebarListQss(m_accent));
    m_categoryList->setVisible(false);
    leftLayout->addWidget(m_categoryList, 1);

    bodyLayout->addWidget(m_leftPanel);

    // ---------- 右侧 ----------
    m_rightPanel = new QWidget(this);
    m_rightPanel->setObjectName(QString::fromUtf8("RightPanel"));

    QVBoxLayout *rightLayout = new QVBoxLayout(m_rightPanel);
    rightLayout->setContentsMargins(12, 10, 8, 10);
    rightLayout->setSpacing(8);

    m_searchBox = new QLineEdit(m_rightPanel);
    m_searchBox->setObjectName(QString::fromUtf8("searchBox"));
    m_searchBox->setPlaceholderText(QString::fromUtf8("搜索程序名称（Ctrl+F）"));
    m_searchBox->setClearButtonEnabled(true);
    m_searchBox->setFixedHeight(30);
    m_searchBox->setStyleSheet(AppTheme::searchQss(m_accent));
    rightLayout->addWidget(m_searchBox);

    m_iconGrid = new IconListWidget(m_rightPanel);
    m_iconGrid->setObjectName(QString::fromUtf8("iconGrid"));
    m_iconGrid->setViewMode(QListView::IconMode);
    m_iconGrid->setResizeMode(QListView::Adjust);
    m_iconGrid->setMovement(QListView::Snap);
    m_iconGrid->setSpacing(2);
    m_iconGrid->setIconSize(QSize(m_iconSize, m_iconSize));
    m_iconGrid->setGridSize(QSize(m_gridWidth, m_gridHeight));
    m_iconGrid->setUniformItemSizes(true);
    m_iconGrid->setWordWrap(false);
    m_iconGrid->setSelectionMode(QAbstractItemView::SingleSelection);
    m_iconGrid->setSortingEnabled(false);
    m_iconGrid->setContextMenuPolicy(Qt::CustomContextMenu);
    m_iconGrid->setFocusPolicy(Qt::StrongFocus);
    m_iconGrid->setFont(QFont(QString::fromUtf8("Microsoft YaHei"), 8));
    m_iconGrid->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    // 原来设为 AlwaysOff，图标一多就滚不动；改为按需显示细滚动条
    m_iconGrid->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_iconGrid->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_iconGrid->setMouseTracking(true);
    m_iconGrid->setStyleSheet(AppTheme::gridQss());

    m_iconDelegate = new IconDelegate(this);
    m_iconDelegate->setItemSize(QSize(m_gridWidth, m_gridHeight));
    m_iconDelegate->setAccentColor(m_accent);
    m_iconGrid->setItemDelegate(m_iconDelegate);

    rightLayout->addWidget(m_iconGrid, 1);

    bodyLayout->addWidget(m_rightPanel, 1);

    mainLayout->addLayout(bodyLayout, 1);

    // ---------- 信号 ----------
    connect(m_showAllCheck, &QCheckBox::toggled, this, &RolanWidget::onShowAllToggled);
    connect(m_tabBar, &QTabBar::currentChanged, this, &RolanWidget::onTabChanged);
    connect(m_groupList, &QListWidget::currentItemChanged,
            this, &RolanWidget::onGroupCurrentChanged);
    connect(m_groupList, &QListWidget::customContextMenuRequested,
            this, &RolanWidget::onGroupContextMenu);
    connect(m_categoryList, &QListWidget::currentItemChanged,
            this, &RolanWidget::onCategoryCurrentChanged);
    // activated：双击或回车都会触发，且只会触发一次
    connect(m_iconGrid, &QListWidget::itemActivated,
            this, &RolanWidget::onIconItemDoubleClicked);
    // 单击（按下-抬起未拖拽）直接运行，可在 settings.ini 里 SingleClickLaunch=false 关掉
    connect(m_iconGrid, &IconListWidget::itemClickedOnce,
            this, [this](QListWidgetItem *item) {
        m_lastActivity = QDateTime::currentMSecsSinceEpoch();
        if (m_singleClickLaunch)
            launchItem(item);
        else if (item)
            m_iconGrid->setCurrentItem(item);
    });
    connect(m_iconGrid, &QListWidget::customContextMenuRequested,
            this, &RolanWidget::onIconContextMenu);
    connect(m_iconGrid, &IconListWidget::externalDragRequested,
            this, &RolanWidget::onExternalDragRequested);
    connect(m_iconGrid, &IconListWidget::externalDropRequested,
            this, [this](const QStringList &paths) {
        QString target = currentDropTargetFolder();
        if (target.isEmpty()) {
            QMessageBox::warning(this, QString::fromUtf8("提示"),
                                 QString::fromUtf8("请先在左侧选中目标分组"));
            return;
        }
        moveFilesTo(paths, target);
        reloadAllGroups();
    });
    connect(m_iconGrid, &IconListWidget::internalItemMoved,
            this, &RolanWidget::onIconRowsMoved);
    connect(m_searchBox, &QLineEdit::textChanged,
            this, &RolanWidget::onSearchTextChanged);

    m_orderSaveTimer = new QTimer(this);
    m_orderSaveTimer->setSingleShot(true);
    m_orderSaveTimer->setInterval(300);
    connect(m_orderSaveTimer, &QTimer::timeout, this, &RolanWidget::onOrderSaveTimeout);

    QShortcut *findShortcut = new QShortcut(QKeySequence(Qt::CTRL + Qt::Key_F), this);
    findShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findShortcut, &QShortcut::activated, this, [this]() {
        if (m_searchBox) {
            m_searchBox->setFocus(Qt::ShortcutFocusReason);
            m_searchBox->selectAll();
        }
    });

    applyIconSettings();
}

void RolanWidget::setThemeColor(const QColor &color)
{
    m_accent = color;

    if (m_leftPanel)
        m_leftPanel->setStyleSheet(AppTheme::sidebarPanelQss(color));
    if (m_groupList)
        m_groupList->setStyleSheet(AppTheme::sidebarListQss(color));
    if (m_categoryList)
        m_categoryList->setStyleSheet(AppTheme::sidebarListQss(color));
    if (m_showAllCheck)
        m_showAllCheck->setStyleSheet(AppTheme::showAllCheckQss(color));
    if (m_tabStrip)
        m_tabStrip->setStyleSheet(AppTheme::tabStripQss(color));
    if (m_tabBar)
        m_tabBar->setStyleSheet(AppTheme::tabBarQss(color));
    if (m_searchBox)
        m_searchBox->setStyleSheet(AppTheme::searchQss(color));
    if (m_iconGrid)
        m_iconGrid->setStyleSheet(AppTheme::gridQss());
    if (m_iconDelegate) {
        m_iconDelegate->setAccentColor(color);
        if (m_iconGrid)
            m_iconGrid->viewport()->update();
    }
    update();     // 深/浅切换时本控件自身的白底/空状态文字也要重绘
}

// 明暗风格切换：QSS 工厂按 AppTheme::isDark() 分支，所以这里只需重新刷一遍
void RolanWidget::setDarkMode(bool on, const QColor &accent)
{
    Q_UNUSED(on);
    setThemeColor(accent);
}

// ------------------------------------------------------------------
// 标签 / 分组
// ------------------------------------------------------------------
void RolanWidget::reloadAllGroups()
{
    // 配置缓存整体失效，避免"重新加载"读到旧值
    for (QMap<QString, GroupConfig*>::iterator it = m_cfgMap.begin();
         it != m_cfgMap.end(); ++it) {
        delete it.value();
    }
    m_cfgMap.clear();

    loadTabs();
}

void RolanWidget::loadTabs()
{
    if (!m_tabBar) return;

    // 有索引就直接铺界面（本地文件，毫秒级），再让后台去核对一遍
    if (m_index.isLoaded() && m_index.hasDir(m_rootDir)) {
        applyTabs(m_index.subNames(m_rootDir));
        startBackgroundRefresh(QStringList() << m_rootDir);
        return;
    }

    // 冷启动（第一次用 / 换了数据源）：只能真扫一遍
    m_loading = true;
    update();
    const QString rootDir = m_rootDir;
    m_tabsWatcher->setFuture(QtConcurrent::run([rootDir]() {
        QStringList names;
        QDir d(rootDir);
        if (d.exists()) {
            d.setFilter(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
            d.setSorting(QDir::Name | QDir::LocaleAware);
            QFileInfoList list = d.entryInfoList();
            for (int i = 0; i < list.size(); ++i) {
                if (list.at(i).isHidden()) continue;
                names << list.at(i).fileName();
            }
        }
        return names;
    }));
}

void RolanWidget::applyTabs(const QStringList &names)
{
    if (!m_tabBar) return;

    const QString prevText = (m_tabBar->currentIndex() >= 0)
            ? m_tabBar->tabText(m_tabBar->currentIndex()) : QString();

    m_tabBar->blockSignals(true);
    while (m_tabBar->count() > 0)
        m_tabBar->removeTab(0);

    // 第一个标签固定为"根目录"，根目录下的 exe 不会再被"藏起来"
    m_tabBar->addTab(QString::fromUtf8("根目录"));
    for (int i = 0; i < names.size(); ++i)
        m_tabBar->addTab(names.at(i));

    int row = 0;
    for (int i = 1; i < m_tabBar->count(); ++i) {
        if (m_tabBar->tabText(i) == prevText) { row = i; break; }
    }

    m_loading = false;
    m_tabBar->setCurrentIndex(row);
    m_tabBar->blockSignals(false);

    onTabChanged(row);
}

void RolanWidget::onTabsScanFinished()
{
    if (!m_tabBar) return;

    const QStringList names = m_tabsWatcher->future().result();

    if (!m_index.isLoaded()) m_index.beginFresh(m_rootDir);
    IndexStore::DirEntry e;
    e.valid = true;
    e.ts = QDateTime::currentMSecsSinceEpoch();
    e.subs = names;
    m_index.setDir(m_rootDir, e);

    applyTabs(names);
    startBackgroundRefresh(QStringList() << m_rootDir);
}

void RolanWidget::onTabChanged(int index)
{
    if (!m_tabBar || index < 0 || index >= m_tabBar->count()) return;
    m_lastActivity = QDateTime::currentMSecsSinceEpoch();

    if (index == 0) {
        m_rootMode = true;
        m_currentTopDir.clear();
    } else {
        m_rootMode = false;
        // 统一成索引里的写法（正斜杠、无尾斜杠），否则索引查不到、退化成慢扫
        QString base = m_rootDir;
        while (base.endsWith(QLatin1Char('/')) || base.endsWith(QLatin1Char('\\')))
            base.chop(1);
        if (base.isEmpty()) base = QString::fromUtf8("Z:");
        m_currentTopDir = IndexStore::normalize(base + QLatin1Char('/')
                                               + m_tabBar->tabText(index));
    }
    loadGroupsForTab();
}

void RolanWidget::loadGroupsForTab()
{
    if (!m_groupList) return;

    QString savedGroupPath;
    QString savedCategoryPath;
    if (m_groupList->currentItem())
        savedGroupPath = m_groupList->currentItem()->data(Qt::UserRole).toString();
    if (m_categoryList->currentItem())
        savedCategoryPath = m_categoryList->currentItem()->data(Qt::UserRole).toString();

    m_groupList->clear();
    m_categoryList->clear();
    m_iconGrid->clear();
    m_categoryList->setVisible(false);

    if (m_rootMode) {
        if (!QDir(m_rootDir).exists()) return;
        QListWidgetItem *it = new QListWidgetItem(QString::fromUtf8("全部程序"));
        it->setData(Qt::UserRole, m_rootDir);
        it->setToolTip(m_rootDir);
        m_groupList->addItem(it);
        groupConfig(m_rootDir);
        m_groupList->setCurrentRow(0);
        loadIconsForCurrent();
        return;
    }

    QDir dir(m_currentTopDir);
    const bool indexed = m_index.isDirComplete(m_currentTopDir);

    // 大类目录自身的 exe -> "（根目录）"分组
    bool hasOwnExe = false;
    if (indexed) {
        hasOwnExe = !m_index.exeEntries(m_currentTopDir).isEmpty();
    } else {
        QDir shallow(m_currentTopDir);
        shallow.setFilter(QDir::Files | QDir::NoDotAndDotDot);
        QFileInfoList exeList = shallow.entryInfoList(
                    QStringList() << QString::fromUtf8("*.exe"),
                    QDir::Files | QDir::NoDotAndDotDot);
        hasOwnExe = !exeList.isEmpty();
    }
    if (hasOwnExe) {
        QListWidgetItem *it = new QListWidgetItem(QString::fromUtf8("（根目录）"));
        it->setData(Qt::UserRole, m_currentTopDir);
        it->setToolTip(m_currentTopDir);
        m_groupList->addItem(it);
        groupConfig(m_currentTopDir);
    }

    QStringList subNames;
    if (indexed) {
        subNames = m_index.subNames(m_currentTopDir);
    } else {
        if (!dir.exists()) return;
        dir.setFilter(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        dir.setSorting(QDir::Name | QDir::LocaleAware);
        QFileInfoList list = dir.entryInfoList();
        for (int i = 0; i < list.size(); ++i) {
            if (list.at(i).isHidden()) continue;
            subNames << list.at(i).fileName();
        }
    }

    for (int i = 0; i < subNames.size(); ++i) {
        const QString gpPath = IndexStore::normalize(m_currentTopDir + QLatin1Char('/')
                                                     + subNames.at(i));
        QListWidgetItem *it = new QListWidgetItem(subNames.at(i));
        it->setData(Qt::UserRole, gpPath);
        it->setToolTip(gpPath);
        m_groupList->addItem(it);
        groupConfig(gpPath);
    }

    if (m_groupList->count() == 0) {
        loadIconsForCurrent();
        return;
    }

    int restoreRow = 0;
    if (!savedGroupPath.isEmpty()) {
        for (int i = 0; i < m_groupList->count(); ++i) {
            if (m_groupList->item(i)->data(Qt::UserRole).toString() == savedGroupPath) {
                restoreRow = i;
                break;
            }
        }
    }
    m_groupList->blockSignals(true);
    m_groupList->setCurrentRow(restoreRow);
    m_groupList->blockSignals(false);

    QListWidgetItem *groupItem = m_groupList->currentItem();
    if (!groupItem) return;

    const QString gpPath = groupItem->data(Qt::UserRole).toString();
    GroupConfig *cfg = groupConfig(gpPath);

    if (cfg->enableSubCategory()) {
        m_categoryList->clear();
        QListWidgetItem *allItem = new QListWidgetItem(QString::fromUtf8("全部"));
        allItem->setData(Qt::UserRole, CAT_ALL_MARK);
        m_categoryList->addItem(allItem);

        QStringList subs = FileScanner::scanSubFolders(gpPath);
        for (int i = 0; i < subs.size(); ++i) {
            QListWidgetItem *it = new QListWidgetItem(subs.at(i));
            it->setData(Qt::UserRole, IndexStore::normalize(gpPath + QLatin1Char('/') + subs.at(i)));
            m_categoryList->addItem(it);
        }
        m_categoryList->setVisible(true);

        int catRestoreRow = 0;
        if (!savedCategoryPath.isEmpty()) {
            for (int i = 0; i < m_categoryList->count(); ++i) {
                if (m_categoryList->item(i)->data(Qt::UserRole).toString() == savedCategoryPath) {
                    catRestoreRow = i;
                    break;
                }
            }
        }
        m_categoryList->blockSignals(true);
        m_categoryList->setCurrentRow(catRestoreRow);
        m_categoryList->blockSignals(false);
    }
    loadIconsForCurrent();
}

GroupConfig* RolanWidget::groupConfig(const QString &groupFolderPath)
{
    if (m_cfgMap.contains(groupFolderPath))
        return m_cfgMap.value(groupFolderPath);
    GroupConfig *cfg = new GroupConfig(groupFolderPath);
    m_cfgMap.insert(groupFolderPath, cfg);
    return cfg;
}

GroupConfig* RolanWidget::currentGroupConfig()
{
    QListWidgetItem *cur = m_groupList ? m_groupList->currentItem() : nullptr;
    if (!cur) return nullptr;
    return groupConfig(cur->data(Qt::UserRole).toString());
}

GroupConfig* RolanWidget::currentGroupConfig() const
{
    QListWidgetItem *cur = m_groupList ? m_groupList->currentItem() : nullptr;
    if (!cur) return nullptr;
    const QString path = cur->data(Qt::UserRole).toString();
    if (m_cfgMap.contains(path)) return m_cfgMap.value(path);
    return nullptr;
}

void RolanWidget::onGroupCurrentChanged(QListWidgetItem *cur, QListWidgetItem *prev)
{
    Q_UNUSED(prev);
    if (!cur || !m_categoryList) return;
    m_lastActivity = QDateTime::currentMSecsSinceEpoch();

    const QString gpPath = cur->data(Qt::UserRole).toString();
    GroupConfig *cfg = groupConfig(gpPath);

    if (cfg->enableSubCategory()) {
        m_categoryList->clear();
        QListWidgetItem *allItem = new QListWidgetItem(QString::fromUtf8("全部"));
        allItem->setData(Qt::UserRole, CAT_ALL_MARK);
        m_categoryList->addItem(allItem);

        QStringList subs = FileScanner::scanSubFolders(gpPath);
        for (int i = 0; i < subs.size(); ++i) {
            QListWidgetItem *it = new QListWidgetItem(subs.at(i));
            it->setData(Qt::UserRole, IndexStore::normalize(gpPath + QLatin1Char('/') + subs.at(i)));
            m_categoryList->addItem(it);
        }
        m_categoryList->setCurrentRow(0);
        m_categoryList->setVisible(true);
    } else {
        m_categoryList->setVisible(false);
    }
    loadIconsForCurrent();
}

void RolanWidget::onGroupContextMenu(const QPoint &pos)
{
    QListWidgetItem *item = m_groupList->itemAt(pos);
    if (!item) return;
    const QString gpPath = item->data(Qt::UserRole).toString();
    GroupConfig *cfg = groupConfig(gpPath);

    QMenu menu(this);
    QAction *actToggle = menu.addAction(
        cfg->enableSubCategory() ? QString::fromUtf8("关闭二级分类")
                                 : QString::fromUtf8("开启二级分类"));
    QAction *actReload = menu.addAction(QString::fromUtf8("重新加载"));
    QAction *actOpenDir = menu.addAction(QString::fromUtf8("打开分组所在文件夹"));

    QAction *sel = menu.exec(m_groupList->mapToGlobal(pos));
    if (!sel) return;

    if (sel == actToggle) {
        cfg->setEnableSubCategory(!cfg->enableSubCategory());
        reloadAllGroups();
    } else if (sel == actReload) {
        reloadAllGroups();
    } else if (sel == actOpenDir) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(gpPath));
    }
}

void RolanWidget::onShowAllToggled(bool checked)
{
    m_showAll = checked;
    m_lastActivity = QDateTime::currentMSecsSinceEpoch();
    loadIconsForCurrent();
}

void RolanWidget::onCategoryCurrentChanged(QListWidgetItem *cur, QListWidgetItem *prev)
{
    Q_UNUSED(cur);
    Q_UNUSED(prev);
    loadIconsForCurrent();
}

void RolanWidget::onSearchTextChanged(const QString &text)
{
    Q_UNUSED(text);
    m_lastActivity = QDateTime::currentMSecsSinceEpoch();
    applyFilter();
}

void RolanWidget::applyFilter()
{
    if (!m_iconGrid || !m_searchBox) return;

    const QString key = m_searchBox->text().trimmed();
    int visibleCount = 0;

    for (int i = 0; i < m_iconGrid->count(); ++i) {
        QListWidgetItem *it = m_iconGrid->item(i);
        bool match = true;
        if (!key.isEmpty()) {
            match = it->text().contains(key, Qt::CaseInsensitive)
                    || it->data(Qt::UserRole).toString().contains(key, Qt::CaseInsensitive);
        }
        if (it->isHidden() == match)
            it->setHidden(!match);
        if (match) ++visibleCount;
    }

    if (visibleCount == 0)
        update();   // 触发空状态重绘
}

QString RolanWidget::currentDropTargetFolder() const
{
    QListWidgetItem *groupItem = m_groupList ? m_groupList->currentItem() : nullptr;
    if (!groupItem) return QString();

    const QString gpPath = groupItem->data(Qt::UserRole).toString();
    GroupConfig *cfg = currentGroupConfig();
    if (!cfg || !cfg->enableSubCategory())
        return gpPath;

    QListWidgetItem *catCur = m_categoryList ? m_categoryList->currentItem() : nullptr;
    if (!catCur) return gpPath;
    const QString d = catCur->data(Qt::UserRole).toString();
    if (d == CAT_ALL_MARK) return gpPath;
    return d;
}

void RolanWidget::loadIconsForCurrent()
{
    if (!m_iconGrid || !m_groupList || !m_groupList->currentItem()) return;

    m_iconGrid->clear();
    if (m_iconFillTimer) m_iconFillTimer->stop();
    m_iconFillBusy = false;

    GroupConfig *cfg = currentGroupConfig();
    if (!cfg) return;

    const QString gpPath = m_groupList->currentItem()->data(Qt::UserRole).toString();
    const QSet<QString> blocked = cfg->blockedItems();

    QString scanDir;
    bool shallow = false;

    if (m_rootMode) {
        scanDir = m_rootDir;
        shallow = true;               // 根目录只扫第一层，避免与标签重复
    } else if (!cfg->enableSubCategory()) {
        scanDir = gpPath;
    } else {
        QListWidgetItem *cat = m_categoryList ? m_categoryList->currentItem() : nullptr;
        if (!cat) return;
        const QString d = cat->data(Qt::UserRole).toString();
        scanDir = (d == CAT_ALL_MARK) ? gpPath : d;
    }

    // 网络盘（Z: 之类）列一次目录就要好几秒，放在后台线程扫，
    // 主线程只负责把结果摆上界面，窗口不会卡成"未响应"。
    const int gen = ++m_scanGen;
    Q_UNUSED(gen);

    // 索引里已经有这块的完整数据 -> 直接从索引铺，完全不碰网络盘
    if (indexCovers(scanDir, !shallow)) {
        loadIconsFromIndex(scanDir, shallow, !shallow);
        startBackgroundRefresh(QStringList() << scanDir);
        return;
    }

    m_loading = true;
    update();

    const bool scanAll = m_showAll;
    QStringList blockedList;
    {
        QSet<QString>::const_iterator it = blocked.constBegin();
        for (; it != blocked.constEnd(); ++it) blockedList << *it;
    }

    m_scanWatcher->setFuture(QtConcurrent::run([scanDir, shallow, scanAll, blockedList]() {
        QStringList list;
        const QSet<QString> blockedSet = [&blockedList]() {
            QSet<QString> s;
            for (int i = 0; i < blockedList.size(); ++i) s.insert(blockedList.at(i));
            return s;
        }();
        if (shallow)      list = FileScanner::scanExeShallow(scanDir);
        else if (scanAll) list = FileScanner::scanExeRecursive(scanDir);
        else              list = FileScanner::scanExeRecursive(scanDir, blockedSet);
        list.sort();
        return list;
    }));
}

// 索引是否覆盖了这个目录（递归视图要求子目录也有记录，否则交给真扫）
bool RolanWidget::indexCovers(const QString &dir, bool recursive) const
{
    if (!m_index.isLoaded() || !m_index.isDirComplete(dir))
        return false;
    if (!recursive)
        return true;

    const QString base = IndexStore::normalize(dir);
    const QString prefix = base + QLatin1Char('/');
    const QStringList all = m_index.allDirs();
    for (int i = 0; i < all.size(); ++i) {
        // 递归视图里，只要有一个子目录没被完整扫过，就交给真扫（结果更可信）
        if (all.at(i) != base && all.at(i).startsWith(prefix)
                && !m_index.isDirComplete(all.at(i)))
            return false;
    }
    return true;
}

void RolanWidget::loadIconsFromIndex(const QString &scanDir, bool shallow, bool recursive)
{
    Q_UNUSED(shallow);
    if (!m_iconGrid) return;

    m_iconGrid->clear();
    if (m_iconFillTimer) m_iconFillTimer->stop();
    m_iconFillBusy = false;

    GroupConfig *cfg = currentGroupConfig();
    const QSet<QString> blocked = cfg ? cfg->blockedItems() : QSet<QString>();
    const QString cleanScanDir = QDir::cleanPath(scanDir);

    QVector<IndexStore::Entry> entries = recursive
            ? m_index.exeEntriesRecursive(scanDir)
            : m_index.exeEntries(scanDir);
    if (recursive)
        std::sort(entries.begin(), entries.end(),
                  [](const IndexStore::Entry &a, const IndexStore::Entry &b) {
            return a.path.localeAwareCompare(b.path) < 0;
        });

    const bool showAll = m_showAll;
    bool needFill = false;

    for (int i = 0; i < entries.size(); ++i) {
        const IndexStore::Entry &e = entries.at(i);
        const QFileInfo info(e.path);
        const bool blockedItem = blocked.contains(e.name);

        QListWidgetItem *it = new QListWidgetItem(m_iconGrid);
        it->setText(info.completeBaseName());
        it->setData(Qt::UserRole, e.path);
        it->setToolTip(e.path);
        it->setData(RoleFromSubfolder, QDir::cleanPath(info.absolutePath()) != cleanScanDir);
        it->setData(RoleBlocked, blockedItem);
        it->setData(RoleIndexDir, QDir::cleanPath(info.absolutePath()));
        it->setData(RoleIconKey, e.iconKey);

        // 图标优先直接读磁盘缓存：不发虚，也不用再去网络盘取
        QPixmap cached = IconProvider::pixmapFromCache(e.iconKey);
        if (!cached.isNull()) {
            it->setIcon(QIcon(cached));
            it->setData(RoleIconDone, true);
        } else {
            it->setData(RoleIconDone, false);
            needFill = true;
        }

        if (blockedItem && !showAll)
            it->setHidden(true);
    }

    m_loading = false;
    applySavedOrder();
    applyFilter();

    if (m_iconGrid->count() > 0 && !m_iconGrid->currentItem())
        m_iconGrid->setCurrentRow(0);

    if (needFill) {
        m_iconFillBusy = true;
        if (m_iconFillTimer) m_iconFillTimer->start();
    }
    update();
}

void RolanWidget::onScanFinished()
{
    if (!m_iconGrid || !m_groupList || !m_groupList->currentItem()) return;

    QStringList list = m_scanWatcher->future().result();
    if (list.isEmpty() && m_loading) {
        // 空目录也要收起"加载中"提示
        m_loading = false;
        update();
        return;
    }

    m_loading = false;

    GroupConfig *cfg = currentGroupConfig();
    const QSet<QString> blocked = cfg ? cfg->blockedItems() : QSet<QString>();

    QString scanDir;
    if (m_rootMode) scanDir = m_rootDir;
    else if (cfg && !cfg->enableSubCategory()) scanDir = m_groupList->currentItem()->data(Qt::UserRole).toString();
    else if (m_categoryList && m_categoryList->currentItem()) {
        const QString d = m_categoryList->currentItem()->data(Qt::UserRole).toString();
        scanDir = (d == CAT_ALL_MARK) ? m_groupList->currentItem()->data(Qt::UserRole).toString() : d;
    }
    const QString cleanScanDir = QDir::cleanPath(scanDir);

    // 先只放名字/路径（很快），图标交给定时器一点点填，界面全程可操作
    m_iconGrid->clear();
    for (int i = 0; i < list.size(); ++i) {
        const QString exe = list.at(i);
        QFileInfo info(exe);
        QListWidgetItem *it = new QListWidgetItem(m_iconGrid);
        it->setText(info.completeBaseName());
        it->setData(Qt::UserRole, exe);
        it->setToolTip(exe);
        it->setData(RoleFromSubfolder, QDir::cleanPath(info.absolutePath()) != cleanScanDir);
        it->setData(RoleBlocked, blocked.contains(info.fileName()));
        it->setData(RoleIndexDir, cleanScanDir);
        it->setData(RoleIconDone, false);
    }

    applySavedOrder();
    applyFilter();

    if (m_iconGrid->count() > 0 && !m_iconGrid->currentItem())
        m_iconGrid->setCurrentRow(0);

    m_iconFillBusy = true;
    if (m_iconFillTimer) m_iconFillTimer->start();
    update();
}

// 取图标本身也要走网络盘（几百毫秒一张），一律丢后台线程，
// 主线程只做 QPixmap 转换和 setIcon，界面始终不卡。
void RolanWidget::fillIconsStep()
{
    if (!m_iconGrid) { m_iconFillTimer->stop(); m_iconFillBusy = false; return; }
    if (m_iconFillWatcher->isRunning()) return;

    QStringList todo;
    for (int i = 0; i < m_iconGrid->count() && todo.size() < 8; ++i) {
        QListWidgetItem *it = m_iconGrid->item(i);
        if (!it || it->data(RoleIconDone).toBool()) continue;
        todo << it->data(Qt::UserRole).toString();
    }

    if (todo.isEmpty()) {
        m_iconFillTimer->stop();
        m_iconFillBusy = false;
        if (m_index.isDirty()) m_index.save();
        return;
    }

    m_iconFillWatcher->setFuture(QtConcurrent::mapped(todo, &RolanWidget::iconJob));
}

// 后台线程跑：取一个图标（QImage，可跨线程）
IconFillResult RolanWidget::iconJob(const QString &path)
{
    IconFillResult r;
    r.path = path;
    r.image = IconProvider::iconImage(path, &r.key);
    return r;
}

void RolanWidget::onIconFillFinished()
{
    if (!m_iconGrid) return;

    QFuture<IconFillResult> fut = m_iconFillWatcher->future();
    QMap<QString, IconFillResult> byPath;
    for (int i = 0; i < fut.resultCount(); ++i) {
        const IconFillResult r = fut.resultAt(i);
        if (!r.path.isEmpty())
            byPath.insert(r.path, r);
    }

    for (int i = 0; i < m_iconGrid->count(); ++i) {
        QListWidgetItem *it = m_iconGrid->item(i);
        if (!it || it->data(RoleIconDone).toBool()) continue;
        const QString exe = it->data(Qt::UserRole).toString();
        if (!byPath.contains(exe)) continue;

        const IconFillResult r = byPath.value(exe);
        if (!r.image.isNull()) {
            it->setIcon(QIcon(QPixmap::fromImage(r.image)));
            it->setData(RoleIconKey, r.key);
        }
        it->setData(RoleIconDone, true);

        // 图标缓存 key 记回索引，下次启动直接读 PNG
        if (m_index.isLoaded() && !r.key.isEmpty()) {
            const QString dir = it->data(RoleIndexDir).toString();
            if (!dir.isEmpty()) m_index.setIconKey(dir, exe, r.key);
        }
    }

    update();
}

// ------------------------------------------------------------------
// 启动
// ------------------------------------------------------------------
void RolanWidget::onIconItemDoubleClicked(QListWidgetItem *item)
{
    launchItem(item);
}

void RolanWidget::launchItem(QListWidgetItem *item)
{
    if (!item) return;
    const QString exe = item->data(Qt::UserRole).toString();
    if (exe.isEmpty()) return;

    QFileInfo info(exe);
    if (!info.exists()) {
        QMessageBox::critical(this, QString::fromUtf8("启动失败"),
                              QString::fromUtf8("文件已不存在：\n%1").arg(exe));
        return;
    }

    bool ok = QProcess::startDetached(exe, QStringList(), info.absolutePath());
    if (!ok) {
        QMessageBox::critical(this, QString::fromUtf8("启动失败"),
                              QString::fromUtf8("无法启动：\n%1").arg(exe));
        return;
    }

    // 启动后自动收起，符合 Rolan 式使用习惯
    if (QWidget *w = window())
        w->hide();
}

// ------------------------------------------------------------------
// 索引：空闲后台刷新
// ------------------------------------------------------------------
void RolanWidget::startBackgroundRefresh(const QStringList &seeds)
{
    if (!m_index.isLoaded()) m_index.beginFresh(m_rootDir);

    QStringList start = seeds;
    if (start.isEmpty() && m_refreshQueue.isEmpty()) start << m_rootDir;
    // 先把"用户当前在看"的目录插到队首，让它优先被索引覆盖
    for (int i = start.size() - 1; i >= 0; --i) {
        const QString key = IndexStore::normalize(start.at(i));
        if (key.isEmpty() || m_refreshSeen.contains(key)) continue;
        m_refreshSeen.insert(key);
        m_refreshQueue.prepend(key);
    }

    if (!m_refreshTimer->isActive() && !m_refreshQueue.isEmpty())
        m_refreshTimer->start();
}

void RolanWidget::enqueueDir(const QString &dir)
{
    const QString key = IndexStore::normalize(dir);
    if (key.isEmpty() || m_refreshSeen.contains(key)) return;
    if (m_refreshSeen.size() >= 600) return;      // 目录太多就收手，别把网络盘拖死
    m_refreshSeen.insert(key);
    m_refreshQueue << key;
}

void RolanWidget::onRefreshTick()
{
    // 用户正在操作（搜索、拖拽、切分组）就先不动，等空闲
    if (!isVisible() || m_loading || m_showAllCheck->hasFocus()
            || (m_searchBox && !m_searchBox->text().isEmpty())) {
        return;
    }
    if (m_refreshPending || m_refreshWatcher->isRunning()) return;
    // 刚点过东西 1.5 秒内算"忙"，让位给用户
    if (QDateTime::currentMSecsSinceEpoch() - m_lastActivity < 1500) return;

    if (m_refreshQueue.isEmpty()) {
        finishRefreshCycle();
        return;
    }

    // 一轮最多同时核对 4 个目录，控制网络盘压力
    QStringList batch;
    while (!m_refreshQueue.isEmpty() && batch.size() < 4) {
        QString d = m_refreshQueue.takeFirst();
        // 已经不存在于索引里的目录也重扫一次，用来发现"被删掉的目录"
        batch << d;
        ++m_refreshDone;
    }

    m_refreshPending = true;
    // 4 个目录并行扫（网络盘单目录 1~3 秒，串行太慢）
    m_refreshWatcher->setFuture(QtConcurrent::mapped(batch, &RolanWidget::scanJob));
}

QPair<QString, IndexStore::DirEntry> RolanWidget::scanJob(const QString &dir)
{
    return qMakePair(dir, IndexStore::scanDirLive(dir));
}

void RolanWidget::onRefreshFinished()
{
    m_refreshPending = false;
    QFuture<QPair<QString, IndexStore::DirEntry> > fut = m_refreshWatcher->future();
    QMap<QString, IndexStore::DirEntry> res;
    for (int i = 0; i < fut.resultCount(); ++i) {
        const QPair<QString, IndexStore::DirEntry> p = fut.resultAt(i);
        res.insert(p.first, p.second);
    }

    const QString curTop = m_currentTopDir;
    const QString curScan = [this]() -> QString {
        if (m_rootMode) return IndexStore::normalize(m_rootDir);
        QListWidgetItem *g = m_groupList ? m_groupList->currentItem() : nullptr;
        if (!g) return QString();
        const QString gp = g->data(Qt::UserRole).toString();
        GroupConfig *cfg = currentGroupConfig();
        if (!cfg || !cfg->enableSubCategory()) return IndexStore::normalize(gp);
        QListWidgetItem *c = m_categoryList ? m_categoryList->currentItem() : nullptr;
        if (!c) return IndexStore::normalize(gp);
        const QString d = c->data(Qt::UserRole).toString();
        return (d == CAT_ALL_MARK) ? IndexStore::normalize(gp) : IndexStore::normalize(d);
    }();

    for (QMap<QString, IndexStore::DirEntry>::const_iterator it = res.constBegin();
         it != res.constEnd(); ++it) {
        const QString dir = it.key();
        const bool changed = m_index.setDir(dir, it.value());

        // 把新发现的子目录也排进队列（广度优先，慢慢铺满整棵树）
        for (int i = 0; i < it.value().subs.size(); ++i)
            enqueueDir(dir + QLatin1Char('/') + it.value().subs.at(i));

        if (changed) {
            if (!curScan.isEmpty() && (dir == curScan || dir.startsWith(curScan + QLatin1Char('/'))))
                m_viewStale = true;
            if (!curTop.isEmpty() && dir == IndexStore::normalize(curTop))
                m_viewStale = true;
        }
    }

    if (m_index.isDirty()) m_index.save();

    // 刚才那一轮带回来新目录 -> 继续排，别因为"队列刚好空着"就收工
    if (!m_refreshQueue.isEmpty() && !m_refreshTimer->isActive())
        m_refreshTimer->start();
}

void RolanWidget::finishRefreshCycle()
{
    m_refreshTimer->stop();
    if (m_index.isDirty()) m_index.save();

    if (m_viewStale) {
        m_viewStale = false;
        // 数据确实变了，重建当前视图（保持当前标签/分组）
        loadGroupsForTab();
    }
    m_refreshDone = 0;
}

void RolanWidget::rebuildIndex()
{
    m_refreshTimer->stop();
    m_refreshQueue.clear();
    m_refreshSeen.clear();
    m_index.clear();
    m_index.beginFresh(m_rootDir);
    m_viewStale = false;
    loadTabs();
}

// ------------------------------------------------------------------
// 右键菜单
// ------------------------------------------------------------------
void RolanWidget::onIconContextMenu(const QPoint &pos)
{
    QListWidgetItem *item = m_iconGrid->itemAt(pos);
    const QString exePath = item ? item->data(Qt::UserRole).toString() : QString();
    const bool hasItem = !exePath.isEmpty();

    QMenu menu(this);
    QAction *actRun = nullptr;
    QAction *actCopyPath = nullptr;
    QAction *actLoc = nullptr;
    QAction *actBlock = nullptr;
    QAction *actUnblock = nullptr;
    QAction *actRename = nullptr;
    QAction *actOrderTop = nullptr;
    QAction *actOrderUp = nullptr;
    QAction *actOrderDown = nullptr;
    QAction *actOrderBottom = nullptr;
    QAction *actOrderToN = nullptr;

    GroupConfig *cfg = nullptr;
    QString fileName;

    if (hasItem) {
        QFileInfo info(exePath);
        fileName = info.fileName();
        cfg = groupConfig(findGroupOfExe(exePath));
        const bool isBlocked = cfg ? cfg->isBlocked(fileName) : false;

        actRun      = menu.addAction(QString::fromUtf8("运行程序"));
        actCopyPath = menu.addAction(QString::fromUtf8("复制完整路径"));
        actLoc      = menu.addAction(QString::fromUtf8("打开所在文件夹"));
        menu.addSeparator();
        actBlock   = menu.addAction(QString::fromUtf8("屏蔽此程序"));
        actUnblock = menu.addAction(QString::fromUtf8("取消屏蔽"));
        actBlock->setEnabled(!isBlocked);
        actUnblock->setEnabled(isBlocked);
        menu.addSeparator();
        actRename = menu.addAction(QString::fromUtf8("重命名文件..."));
        menu.addSeparator();

        QMenu *orderMenu = menu.addMenu(QString::fromUtf8("排序"));
        actOrderTop    = orderMenu->addAction(QString::fromUtf8("置顶"));
        actOrderUp     = orderMenu->addAction(QString::fromUtf8("上移一位"));
        actOrderDown   = orderMenu->addAction(QString::fromUtf8("下移一位"));
        actOrderBottom = orderMenu->addAction(QString::fromUtf8("置底"));
        orderMenu->addSeparator();
        actOrderToN    = orderMenu->addAction(QString::fromUtf8("排到第 N 位..."));

        int curRow = m_iconGrid->row(item);
        int total  = m_iconGrid->count();
        actOrderTop->setEnabled(curRow > 0);
        actOrderUp->setEnabled(curRow > 0);
        actOrderDown->setEnabled(curRow < total - 1);
        actOrderBottom->setEnabled(curRow < total - 1);
        menu.addSeparator();
    }

    // 图标大小：互斥单选，勾选状态与当前尺寸一致
    QMenu *sizeMenu = menu.addMenu(QString::fromUtf8("图标大小"));
    QActionGroup *sizeGroup = new QActionGroup(sizeMenu);
    sizeGroup->setExclusive(true);

    struct SizeItem { QString label; int size; };
    QList<SizeItem> sizes;
    SizeItem s32; s32.label = QString::fromUtf8("小 (32px)");  s32.size = 32; sizes << s32;
    SizeItem s48; s48.label = QString::fromUtf8("中 (48px)");  s48.size = 48; sizes << s48;
    SizeItem s64; s64.label = QString::fromUtf8("大 (64px)");  s64.size = 64; sizes << s64;
    SizeItem s96; s96.label = QString::fromUtf8("超大 (96px)"); s96.size = 96; sizes << s96;

    QList<QAction*> sizeActions;
    for (int i = 0; i < sizes.size(); ++i) {
        QAction *act = sizeMenu->addAction(sizes.at(i).label);
        act->setCheckable(true);
        act->setData(sizes.at(i).size);
        act->setChecked(m_iconSize == sizes.at(i).size);
        sizeGroup->addAction(act);
        sizeActions.append(act);
    }

    QAction *sel = menu.exec(m_iconGrid->mapToGlobal(pos));
    if (!sel) return;

    if (sizeActions.contains(sel)) {
        applyIconMetrics(sel->data().toInt());
        return;
    }

    if (!hasItem) return;

    QFileInfo info(exePath);

    if (sel == actRun) {
        onIconItemDoubleClicked(item);
    } else if (sel == actCopyPath) {
        QApplication::clipboard()->setText(QDir::toNativeSeparators(exePath));
    } else if (sel == actLoc) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
    } else if (sel == actBlock) {
        if (cfg) cfg->blockItem(fileName);
        loadIconsForCurrent();
    } else if (sel == actUnblock) {
        if (cfg) cfg->unblockItem(fileName);
        loadIconsForCurrent();
    } else if (sel == actRename) {
        int ret = QMessageBox::question(this, QString::fromUtf8("重命名文件"),
                    QString::fromUtf8("此操作会直接重命名磁盘上的文件：\n%1\n\n是否继续？")
                        .arg(info.fileName()),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes) return;

        bool ok = false;
        QString newName = QInputDialog::getText(
            this, QString::fromUtf8("重命名文件"),
            QString::fromUtf8("请输入新名称："),
            QLineEdit::Normal, info.completeBaseName(), &ok);
        if (!ok || newName.isEmpty()) return;

        QString target = info.absolutePath() + QDir::separator() + newName
                         + (info.suffix().isEmpty() ? QString()
                                                    : QString(".") + info.suffix());
        if (QFile::exists(target)) {
            QMessageBox::warning(this, QString::fromUtf8("重命名失败"),
                                 QString::fromUtf8("目标文件已存在：\n%1").arg(target));
            return;
        }
        if (!QFile::rename(exePath, target)) {
            QMessageBox::critical(this, QString::fromUtf8("重命名失败"),
                                  QString::fromUtf8("无法重命名（文件被占用或权限不足）。"));
            return;
        }
        loadIconsForCurrent();
    } else if (sel == actOrderTop || sel == actOrderUp
               || sel == actOrderDown || sel == actOrderBottom
               || sel == actOrderToN) {
        int row = m_iconGrid->row(item);
        int total = m_iconGrid->count();
        int targetRow = row;

        if (sel == actOrderTop)         targetRow = 0;
        else if (sel == actOrderUp)     targetRow = row - 1;
        else if (sel == actOrderDown)   targetRow = row + 1;
        else if (sel == actOrderBottom) targetRow = total - 1;
        else if (sel == actOrderToN) {
            bool ok = false;
            int n = QInputDialog::getInt(
                this, QString::fromUtf8("排到第 N 位"),
                QString::fromUtf8("请输入目标位置（1~%1）：").arg(total),
                row + 1, 1, total, 1, &ok);
            if (!ok) return;
            targetRow = n - 1;
        }

        if (targetRow != row && targetRow >= 0 && targetRow < total) {
            QListWidgetItem *taken = m_iconGrid->takeItem(row);
            if (targetRow > row) --targetRow;
            m_iconGrid->insertItem(targetRow, taken);
            m_iconGrid->setCurrentRow(targetRow);
            saveIconOrder();
        }
    }
}

// ------------------------------------------------------------------
// 拖拽：导出（复制） / 拖入（归档）
// ------------------------------------------------------------------
void RolanWidget::onExternalDragRequested()
{
    QListWidgetItem *cur = m_iconGrid->currentItem();
    if (!cur) return;

    const QString exe = cur->data(Qt::UserRole).toString();
    const bool fromSub = cur->data(RoleFromSubfolder).toBool();
    if (exe.isEmpty() || !QFile::exists(exe)) return;

    QList<QUrl> urls;
    if (fromSub) {
        // 子目录里的程序：导出它所在的整个文件夹，保留相对结构
        urls.append(QUrl::fromLocalFile(QFileInfo(exe).absolutePath()));
    } else {
        urls.append(QUrl::fromLocalFile(exe));
    }

    QMimeData *mime = new QMimeData;
    mime->setUrls(urls);
    mime->setText(QDir::toNativeSeparators(exe));

    QDrag *drag = new QDrag(this);
    drag->setMimeData(mime);
    if (!cur->icon().isNull()) {
        QPixmap pix = cur->icon().pixmap(m_iconSize, m_iconSize);
        drag->setPixmap(pix);
        drag->setHotSpot(QPoint(m_iconSize / 2, m_iconSize / 2));
    }

    // 默认动作改为"复制"，避免把工具箱里的 exe 误拖成移动
    drag->exec(Qt::CopyAction | Qt::MoveAction, Qt::CopyAction);
}

void RolanWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
    else
        event->ignore();
}

void RolanWidget::dropEvent(QDropEvent *event)
{
    if (!event->mimeData()->hasUrls()) return;

    QStringList srcs;
    QList<QUrl> urls = event->mimeData()->urls();
    for (int i = 0; i < urls.size(); ++i) {
        if (urls.at(i).isLocalFile())
            srcs.append(urls.at(i).toLocalFile());
    }
    if (srcs.isEmpty()) return;

    QString target = currentDropTargetFolder();
    if (target.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("提示"),
                             QString::fromUtf8("请先在左侧选中目标分组"));
        return;
    }
    moveFilesTo(srcs, target);
    event->acceptProposedAction();
    reloadAllGroups();
}

void RolanWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_F5) {
        reloadAllGroups();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

QString RolanWidget::findGroupOfExe(const QString &exePath) const
{
    QFileInfo info(exePath);
    QString current = QDir::cleanPath(info.absolutePath());
    const QString rootClean = QDir::cleanPath(m_rootDir);

    for (int i = 0; i < 24; ++i) {
        QDir curDir(current);
        if (!curDir.cdUp()) break;
        const QString parent = QDir::cleanPath(curDir.absolutePath());
        if (parent == rootClean)
            return current;
        if (parent == current)
            break;
        current = parent;
    }

    if (m_groupList && m_groupList->currentItem())
        return m_groupList->currentItem()->data(Qt::UserRole).toString();
    return QString();
}

// ------------------------------------------------------------------
// 文件移动（拖入归档）
// ------------------------------------------------------------------
bool RolanWidget::moveFilesTo(const QStringList &srcPaths, const QString &targetDir)
{
    if (!QDir().mkpath(targetDir)) {
        QMessageBox::critical(this, QString::fromUtf8("错误"),
                              QString::fromUtf8("无法创建目录：%1").arg(targetDir));
        return false;
    }
    QStringList errors;
    int success = 0;
    for (int i = 0; i < srcPaths.size(); ++i) {
        QString err;
        if (moveOneItem(srcPaths.at(i), targetDir, err))
            ++success;
        else
            errors.append(QString::fromUtf8("%1：%2")
                           .arg(QFileInfo(srcPaths.at(i)).fileName(), err));
    }
    if (!errors.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("部分移动失败"),
                             QString::fromUtf8("成功 %1 项，失败 %2 项：\n%3")
                                 .arg(success).arg(errors.size())
                                 .arg(errors.join(QString::fromUtf8("\n"))));
    }
    return errors.isEmpty();
}

bool RolanWidget::moveOneItem(const QString &src, const QString &targetDir, QString &err)
{
    QFileInfo info(src);
    if (!info.exists()) { err = QString::fromUtf8("源不存在"); return false; }

    QString tgt = targetDir + QDir::separator() + info.fileName();
    int n = 1;
    while (QFile::exists(tgt)) {
        if (info.isDir())
            tgt = targetDir + QDir::separator() + info.fileName()
                  + QString::fromUtf8("_%1").arg(n);
        else
            tgt = targetDir + QDir::separator() + info.completeBaseName()
                  + QString::fromUtf8("_%1").arg(n) + "." + info.suffix();
        ++n;
    }

    if (QDir().rename(src, tgt))
        return true;

    if (info.isDir())
        return moveDirRecursive(src, tgt, err);

    if (!QFile::copy(src, tgt)) {
        err = QString::fromUtf8("无法复制（占用或权限不足）");
        return false;
    }
    if (!QFile::remove(src)) {
        err = QString::fromUtf8("复制成功但源文件删除失败（占用）");
        return false;
    }
    return true;
}

bool RolanWidget::moveDirRecursive(const QString &srcDir, const QString &dstDir, QString &err)
{
    if (!QDir().mkpath(dstDir)) { err = QString::fromUtf8("无法创建目录"); return false; }

    QDir srcD(srcDir);
    srcD.setFilter(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden);
    QFileInfoList entries = srcD.entryInfoList();
    for (int i = 0; i < entries.size(); ++i) {
        const QFileInfo e = entries.at(i);
        const QString sp = e.absoluteFilePath();
        const QString dp = dstDir + QDir::separator() + e.fileName();
        QString subErr;
        if (e.isDir()) {
            if (!moveDirRecursive(sp, dp, subErr)) {
                err = QString::fromUtf8("[%1] %2").arg(e.fileName(), subErr);
                return false;
            }
        } else {
            if (QFile::exists(dp)) continue;
            if (!QFile::copy(sp, dp)) {
                err = QString::fromUtf8("[%1]复制失败").arg(e.fileName());
                return false;
            }
            if (!QFile::remove(sp)) {
                err = QString::fromUtf8("[%1]源文件删不掉").arg(e.fileName());
                return false;
            }
        }
    }
    srcD.rmpath(srcDir);
    return true;
}

// ------------------------------------------------------------------
// 顺序持久化
// ------------------------------------------------------------------
void RolanWidget::onIconRowsMoved()
{
    if (m_orderSaveTimer)
        m_orderSaveTimer->start();
}

void RolanWidget::onOrderSaveTimeout()
{
    saveIconOrder();
}

void RolanWidget::saveIconOrder()
{
    GroupConfig *cfg = currentGroupConfig();
    if (!cfg) return;

    QStringList order;
    for (int i = 0; i < m_iconGrid->count(); ++i) {
        QListWidgetItem *it = m_iconGrid->item(i);
        QString exe = it->data(Qt::UserRole).toString();
        if (!exe.isEmpty())
            order.append(QFileInfo(exe).fileName());
    }
    cfg->setIconOrder(order);
}

void RolanWidget::applySavedOrder()
{
    if (m_iconGrid->count() == 0) return;

    GroupConfig *cfg = currentGroupConfig();
    if (!cfg) return;

    QStringList savedList = cfg->iconOrder();
    if (savedList.isEmpty()) return;

    QMap<QString, QListWidgetItem*> itemMap;
    for (int i = 0; i < m_iconGrid->count(); ++i) {
        QListWidgetItem *it = m_iconGrid->item(i);
        itemMap[QFileInfo(it->data(Qt::UserRole).toString()).fileName()] = it;
    }

    QList<QListWidgetItem*> orderedItems;
    QSet<QString> used;
    for (int i = 0; i < savedList.size(); ++i) {
        const QString fname = savedList.at(i);
        if (itemMap.contains(fname) && !used.contains(fname)) {
            orderedItems.append(itemMap.value(fname));
            used.insert(fname);
        }
    }
    for (int i = 0; i < m_iconGrid->count(); ++i) {
        QListWidgetItem *it = m_iconGrid->item(i);
        const QString fname = QFileInfo(it->data(Qt::UserRole).toString()).fileName();
        if (!used.contains(fname))
            orderedItems.append(it);
    }

    // 先全部摘下再加入，避免重排时索引错乱
    QList<QListWidgetItem*> allItems;
    while (m_iconGrid->count() > 0)
        allItems.append(m_iconGrid->takeItem(0));

    for (int i = 0; i < orderedItems.size(); ++i)
        m_iconGrid->addItem(orderedItems.at(i));

    Q_UNUSED(allItems);
    m_iconGrid->viewport()->update();
}

// ------------------------------------------------------------------
// 绘制：背景图 + 空状态
// ------------------------------------------------------------------
void RolanWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    // 深色模式下不铺白底，让外层的半透明卡片 + 系统磨砂透出来
    if (AppTheme::isDark())
        painter.fillRect(rect(), QColor(26, 26, 30, 0));
    else
        painter.fillRect(rect(), Qt::white);

    if (!m_bgImagePath.isEmpty()) {
        QPixmap pix(m_bgImagePath);
        if (!pix.isNull()) {
            painter.setOpacity(m_bgOpacity);
            painter.drawPixmap(rect(), pix.scaled(size(),
                Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
            painter.setOpacity(1.0);
        }
    }

    if (m_loading) {
        QFont f = font();
        f.setPointSize(9);
        painter.setFont(f);
        painter.setPen(AppTheme::isDark() ? QColor("#8E96A6") : QColor("#8A95A4"));
        painter.drawText(rect(), Qt::AlignHCenter | Qt::AlignVCenter,
                         QString::fromUtf8("正在加载程序列表…"));
        return;
    }

    bool empty = true;
    if (m_iconGrid) {
        for (int i = 0; i < m_iconGrid->count(); ++i) {
            if (!m_iconGrid->item(i)->isHidden()) { empty = false; break; }
        }
    } else {
        empty = false;
    }

    if (empty && m_iconGrid) {
        // 空状态提示以"可见区域"居中（左侧栏不参与），避免图标区比窗口宽时提示偏右
        QRect area(m_iconGrid->x(), m_iconGrid->y(),
                   width() - m_iconGrid->x(), m_iconGrid->height());
        const bool searching = m_searchBox && !m_searchBox->text().trimmed().isEmpty();

        QFont f1 = font();
        f1.setPointSize(10);
        f1.setBold(true);
        QFont f2 = font();
        f2.setPointSize(8);

        painter.setPen(AppTheme::isDark() ? QColor("#C9CFDA") : QColor("#8A95A4"));
        painter.setFont(f1);
        painter.drawText(area, Qt::AlignHCenter | Qt::AlignVCenter,
                         searching ? QString::fromUtf8("没有匹配的程序")
                                   : QString::fromUtf8("这个分组还没有程序"));

        painter.setPen(AppTheme::isDark() ? QColor("#8E96A6") : QColor("#A9B3C1"));
        painter.setFont(f2);
        painter.drawText(area.adjusted(0, 26, 0, 0), Qt::AlignHCenter | Qt::AlignVCenter,
                         searching ? QString::fromUtf8("换个关键词，或点输入框右侧 × 清空")
                                   : QString::fromUtf8("把 exe 拖到这里，或右键分组打开所在文件夹"));
    }
}
