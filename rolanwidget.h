#ifndef ROLANWIDGET_H
#define ROLANWIDGET_H

#include <QWidget>
#include <QListWidget>
#include <QLabel>
#include <QLineEdit>
#include <QCheckBox>
#include <QMap>
#include <QSet>
#include <QPoint>
#include <QStyledItemDelegate>
#include <QFontMetrics>
#include <QPainter>
#include <QPixmap>
#include <QStyle>
#include <QModelIndex>
#include <QTimer>
#include <QDrag>
#include <QMouseEvent>
#include <QApplication>
#include <QMimeData>
#include <QUrl>
#include <QDataStream>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QFutureWatcher>
#include <QStringList>
#include <QImage>
#include <QVector>

#include "AppTheme.h"
#include "indexstore.h"

class GroupConfig;
class QTabBar;
class QListWidgetItem;

/* 后台取图标的结果：路径 + 缓存 key + 图像（QImage 可跨线程） */
struct IconFillResult {
    QString path;
    QString key;
    QImage  image;
    IconFillResult() {}
};

static const int RoleFromSubfolder = Qt::UserRole + 1;
static const int RoleBlocked       = Qt::UserRole + 2;
static const int RoleIconDone      = Qt::UserRole + 3;
static const int RoleIndexDir      = Qt::UserRole + 4;
static const int RoleIconKey       = Qt::UserRole + 5;



/* 图标网格：内部排序拖拽 + "拖出窗口"导出 */
class IconListWidget : public QListWidget
{
    Q_OBJECT
public:
    explicit IconListWidget(QWidget *parent = nullptr)
        : QListWidget(parent), m_dragStartPos(), m_pressedItem(nullptr), m_dragStarted(false)
    {
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);
        setMovement(QListView::Snap);
        setAcceptDrops(true);
        setDropIndicatorShown(true);
    }

    static const char *internalMime() { return "application/x-iconlist-move"; }

signals:
    void externalDragRequested();
    void externalDropRequested(const QStringList &paths);
    void internalItemMoved();
    void itemClickedOnce(QListWidgetItem *item);

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_dragStartPos = event->pos();
            m_pressedItem = itemAt(event->pos());
            m_dragStarted = false;
        }
        QListWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        QListWidgetItem *pressed = m_pressedItem;
        const bool dragged = m_dragStarted;
        m_pressedItem = nullptr;
        m_dragStarted = false;
        QListWidget::mouseReleaseEvent(event);

        // 单击（按下和抬起在同一个图标上、期间没发生拖拽）才触发"直接运行"
        if (!dragged && pressed && event->button() == Qt::LeftButton
                && itemAt(event->pos()) == pressed) {
            emit itemClickedOnce(pressed);
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!(event->buttons() & Qt::LeftButton)) {
            QListWidget::mouseMoveEvent(event);
            return;
        }
        int dist = (event->pos() - m_dragStartPos).manhattanLength();
        if (dist < QApplication::startDragDistance()) {
            QListWidget::mouseMoveEvent(event);
            return;
        }

        QListWidgetItem *curItem = currentItem();
        if (!curItem) {
            QListWidget::mouseMoveEvent(event);
            return;
        }

        QPoint globalPos = viewport()->mapToGlobal(event->pos());
        QRect widgetRect = QRect(window()->mapToGlobal(QPoint(0, 0)),
                                 window()->size());

        if (!widgetRect.contains(globalPos)) {
            // 鼠标拖出窗口边界 -> 交给上层按"复制"导出
            m_dragStarted = true;
            emit externalDragRequested();
            return;
        }

        QString exePath = curItem->data(Qt::UserRole).toString();
        bool fromSub = curItem->data(RoleFromSubfolder).toBool();

        QByteArray data;
        {
            QDataStream stream(&data, QIODevice::WriteOnly);
            stream << exePath;
            stream << fromSub;
        }

        QMimeData *mime = new QMimeData;
        mime->setData(QString::fromLatin1(internalMime()), data);

        QDrag *drag = new QDrag(this);
        drag->setMimeData(mime);
        if (!curItem->icon().isNull()) {
            QPixmap pix = curItem->icon().pixmap(32, 32);
            drag->setPixmap(pix);
            drag->setHotSpot(QPoint(16, 16));
        }

        m_dragStarted = true;
        drag->exec(Qt::MoveAction, Qt::MoveAction);
    }

    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (event->mimeData()->hasFormat(QString::fromLatin1(internalMime())))
            event->acceptProposedAction();
        else if (event->mimeData()->hasUrls() && event->source() != this)
            event->acceptProposedAction();
        else
            QListWidget::dragEnterEvent(event);
    }

    void dragMoveEvent(QDragMoveEvent *event) override
    {
        if (event->mimeData()->hasFormat(QString::fromLatin1(internalMime())) ||
            (event->mimeData()->hasUrls() && event->source() != this))
            event->acceptProposedAction();
        else
            QListWidget::dragMoveEvent(event);
    }

    void dropEvent(QDropEvent *event) override
    {
        if (event->mimeData()->hasUrls() && event->source() != this) {
            QStringList paths;
            QList<QUrl> urls = event->mimeData()->urls();
            for (int i = 0; i < urls.size(); ++i) {
                if (urls.at(i).isLocalFile())
                    paths.append(urls.at(i).toLocalFile());
            }
            if (!paths.isEmpty())
                emit externalDropRequested(paths);
            event->acceptProposedAction();
            return;
        }

        if (event->mimeData()->hasFormat(QString::fromLatin1(internalMime()))) {
            QByteArray data = event->mimeData()->data(
                        QString::fromLatin1(internalMime()));
            QString draggedExe;
            bool fromSub = false;
            {
                QDataStream stream(&data, QIODevice::ReadOnly);
                stream >> draggedExe;
                stream >> fromSub;
            }
            Q_UNUSED(fromSub);

            int sourceRow = -1;
            for (int i = 0; i < count(); ++i) {
                if (item(i)->data(Qt::UserRole).toString() == draggedExe) {
                    sourceRow = i;
                    break;
                }
            }
            if (sourceRow < 0) {
                event->ignore();
                return;
            }

            QListWidgetItem *targetItem = itemAt(event->pos());
            int targetRow = count();
            if (targetItem) {
                int r = row(targetItem);
                if (r != sourceRow)
                    targetRow = r;
                else {
                    event->ignore();
                    return;   // 拖到自己身上，忽略
                }
            }

            QListWidgetItem *taken = takeItem(sourceRow);
            if (targetRow > sourceRow)
                --targetRow;
            if (targetRow < 0) targetRow = 0;
            if (targetRow > count()) targetRow = count();

            insertItem(targetRow, taken);
            setCurrentRow(targetRow);
            event->acceptProposedAction();
            emit internalItemMoved();
            return;
        }

        QListWidget::dropEvent(event);
    }

private:
    QPoint m_dragStartPos;
    QListWidgetItem *m_pressedItem;
    bool m_dragStarted;
};

/* 图标卡片：圆角底、两行名称、子目录角标、屏蔽红点 */
class IconDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit IconDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent)
        , m_itemSize(96, 108)
        , m_accent(QString("#1976D2"))
    {}

    void setItemSize(const QSize &size) { m_itemSize = size; }
    void setAccentColor(const QColor &c) { m_accent = c; }   // 由视图负责 update()

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setClipRect(opt.rect);

        QRect card = opt.rect.adjusted(3, 4, -3, -4);
        bool sel   = (opt.state & QStyle::State_Selected) != 0;
        bool hover = (opt.state & QStyle::State_MouseOver) != 0;

        if (sel) {
            painter->setPen(QPen(m_accent, 1.4));
            painter->setBrush(AppTheme::isDark() ? QColor(m_accent.red(), m_accent.green(),
                                                          m_accent.blue(), 46)
                                                 : AppTheme::tint(m_accent, 0.88));
            painter->drawRoundedRect(card, 9, 9);
        } else if (hover) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(AppTheme::isDark() ? QColor(255, 255, 255, 18)
                                                 : AppTheme::tint(m_accent, 0.94));
            painter->drawRoundedRect(card, 9, 9);
        }

        bool blocked = index.data(RoleBlocked).toBool();
        if (blocked)
            painter->setOpacity(0.45);

        int iconSz = opt.decorationSize.width();
        int iconTop = card.top() + 8;

        QRect iconRect;
        if (!opt.icon.isNull()) {
            int dpr = 1;
            if (opt.widget)
                dpr = opt.widget->devicePixelRatio();
            QPixmap pix = opt.icon.pixmap(QSize(iconSz * dpr, iconSz * dpr));
            if (!pix.isNull()) {
                if (dpr > 1)
                    pix.setDevicePixelRatio(dpr);
                iconRect = QRect(QPoint(0, 0), QSize(iconSz, iconSz));
                iconRect.moveCenter(QPoint(card.center().x(), iconTop + iconSz / 2));
                painter->drawPixmap(iconRect, pix);
            }
        }

        // 子目录来源角标
        if (index.data(RoleFromSubfolder).toBool() && !iconRect.isNull()) {
            QRect badge(iconRect.right() - 8, iconRect.bottom() - 8, 9, 9);
            painter->setPen(QPen(QColor(255, 255, 255, 210), 1));
            painter->setBrush(m_accent);
            painter->drawRoundedRect(badge, 2, 2);
        }

        // 名称：最多两行
        QString text = index.data(Qt::DisplayRole).toString();
        if (!text.isEmpty()) {
            QFont font = opt.font;
            painter->setFont(font);
            QFontMetrics fm(font);
            int availWidth = card.width() - 12;
            int lh = fm.height();
            int textTop = iconTop + iconSz + 5;

            QString line1, line2;
            if (fm.width(text) <= availWidth) {
                line1 = text;
            } else {
                int bestSplit = -1;
                for (int i = 1; i < text.length(); ++i) {
                    if (fm.width(text.left(i)) <= availWidth
                        && fm.width(text.mid(i)) <= availWidth) {
                        bestSplit = i;
                        break;
                    }
                }
                if (bestSplit > 0) {
                    line1 = text.left(bestSplit);
                    line2 = fm.elidedText(text.mid(bestSplit), Qt::ElideRight, availWidth);
                } else {
                    line1 = fm.elidedText(text, Qt::ElideRight, availWidth);
                }
            }

            if (AppTheme::isDark())
                painter->setPen(sel ? QColor("#FFFFFF") : QColor("#D3D8E2"));
            else
                painter->setPen(sel ? AppTheme::shade(m_accent, 0.25) : QColor("#33414F"));

            QRect r1(card.left() + 6, textTop, availWidth, lh);
            painter->drawText(r1, Qt::AlignHCenter | Qt::AlignTop, line1);
            if (!line2.isEmpty()) {
                QRect r2(card.left() + 6, textTop + lh, availWidth, lh);
                painter->drawText(r2, Qt::AlignHCenter | Qt::AlignTop, line2);
            }
        }

        painter->setOpacity(1.0);

        // 已屏蔽：右上角红点
        if (blocked) {
            int d = 7;
            QRect dot(card.right() - d - 4, card.top() + 4, d, d);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(232, 71, 82));
            painter->drawEllipse(dot);
        }

        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override
    {
        Q_UNUSED(option);
        Q_UNUSED(index);
        return m_itemSize;
    }

private:
    QSize  m_itemSize;
    QColor m_accent;
};

class RolanWidget : public QWidget
{
    Q_OBJECT
public:
    explicit RolanWidget(QWidget *parent = nullptr);

    QString rootDir() const { return m_rootDir; }
    void setRootDir(const QString &dir) { m_rootDir = dir; }
    void reloadAllGroups();
    void setThemeColor(const QColor &color);
    void setDarkMode(bool on, const QColor &accent);
    void rebuildIndex();          // 丢掉旧索引，重新构建（右键菜单用）

    QString bgImagePath() const { return m_bgImagePath; }
    void setBgImagePath(const QString &path) { m_bgImagePath = path; update(); }
    qreal bgOpacity() const { return m_bgOpacity; }
    void setBgOpacity(qreal opacity) { m_bgOpacity = opacity; update(); }

    void saveIconSettings();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onGroupCurrentChanged(QListWidgetItem *cur, QListWidgetItem *prev);
    void onGroupContextMenu(const QPoint &pos);
    void onCategoryCurrentChanged(QListWidgetItem *cur, QListWidgetItem *prev);
    void onShowAllToggled(bool checked);
    void onIconItemDoubleClicked(QListWidgetItem *item);
    void onIconContextMenu(const QPoint &pos);
    void onIconRowsMoved();
    void onOrderSaveTimeout();
    void onExternalDragRequested();
    void onTabChanged(int index);
    void onSearchTextChanged(const QString &text);
    void onRefreshFinished();
    void onRefreshTick();
    void onIconFillFinished();

private:
    void setupUi();
    void loadIconsForCurrent();
    void onScanFinished();
    void onTabsScanFinished();
    void fillIconsStep();
    void loadSettings();
    void applyIconSettings();
    void applyIconMetrics(int iconSize);
    void saveIconOrder();
    void applySavedOrder();
    void loadTabs();
    void loadGroupsForTab();
    void applyFilter();
    void applyTabs(const QStringList &names);

    // ---- 索引：秒开 + 空闲刷新 ----
    void startBackgroundRefresh(const QStringList &seeds = QStringList());
    void enqueueDir(const QString &dir);
    void finishRefreshCycle();
    bool indexCovers(const QString &dir, bool recursive) const;
    void loadIconsFromIndex(const QString &scanDir, bool shallow, bool recursive);
    void launchItem(QListWidgetItem *item);
    static IconFillResult iconJob(const QString &path);
    static QPair<QString, IndexStore::DirEntry> scanJob(const QString &dir);

    GroupConfig* groupConfig(const QString &groupFolderPath);
    GroupConfig* currentGroupConfig();
    GroupConfig* currentGroupConfig() const;

    QString currentDropTargetFolder() const;
    QString findGroupOfExe(const QString &exePath) const;

    bool moveFilesTo(const QStringList &srcPaths, const QString &targetDir);
    bool moveOneItem(const QString &src, const QString &targetDir, QString &err);
    bool moveDirRecursive(const QString &srcDir, const QString &dstDir, QString &err);

    QListWidget *m_groupList;
    QCheckBox   *m_showAllCheck;
    QWidget     *m_leftPanel;
    QWidget     *m_rightPanel;
    QWidget     *m_tabStrip;

    QListWidget *m_categoryList;
    QTabBar     *m_tabBar;
    QLineEdit   *m_searchBox;

    QString      m_currentTopDir;   // 当前选中大类路径，空 = 根目录直显
    bool         m_rootMode;        // 是否处于"根目录"标签
    bool         m_loading;         // 首次加载中（网络盘扫描慢，先让窗口出来）

    IconListWidget *m_iconGrid;
    IconDelegate   *m_iconDelegate;

    QString     m_rootDir;
    QMap<QString, GroupConfig*> m_cfgMap;

    QTimer     *m_orderSaveTimer;

    // ---- 后台扫描 + 图标渐进填充（网络盘上扫描很慢，不能阻塞 UI 线程）----
    QFutureWatcher<QStringList> *m_scanWatcher;
    QFutureWatcher<QStringList> *m_tabsWatcher;
    int          m_scanGen;        // 每次重新扫描 +1，用于丢弃过期结果
    QTimer      *m_iconFillTimer;  // 每 tick 填几个图标，保持界面可操作
    bool         m_iconFillBusy;
    QFutureWatcher<IconFillResult> *m_iconFillWatcher;  // 图标在后台线程并行取

    // ---- 索引（启动秒开 / 空闲后台刷新）----
    IndexStore   m_index;
    QFutureWatcher<QPair<QString, IndexStore::DirEntry> > *m_refreshWatcher;
    QTimer      *m_refreshTimer;
    QStringList  m_refreshQueue;   // 待重扫的目录
    QSet<QString> m_refreshSeen;   // 已入队过的目录，防止重复
    int          m_refreshDone;
    bool         m_refreshPending;  // 已投递任务还没回收（避免空档里误判"刷新完了"）
    bool         m_viewStale;      // 后台发现当前视图数据变了
    bool         m_singleClickLaunch;
    qint64       m_lastActivity;   // 用户最后操作时间，空闲才刷新

    int         m_iconSize;
    int         m_gridWidth;
    int         m_gridHeight;

    bool        m_showAll;
    QColor      m_accent;

    QString     m_bgImagePath;
    qreal       m_bgOpacity;

    static const QString CAT_ALL_MARK;
};

#endif // ROLANWIDGET_H
