#include "groupconfig.h"
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QCoreApplication>

const QString GroupConfig::CONFIG_FILENAME = QString::fromUtf8("group_config.ini");

GroupConfig::GroupConfig(const QString &groupFolderPath)
    : m_folderPath(groupFolderPath)
    , m_enableSubCat(false)
{
    loadFromDisk();
}

QString GroupConfig::configFilePath() const
{
    return m_folderPath + QDir::separator() + CONFIG_FILENAME;
}

bool GroupConfig::enableSubCategory() const { return m_enableSubCat; }
QSet<QString> GroupConfig::blockedItems() const { return m_blocked; }
bool GroupConfig::isBlocked(const QString &exeFileName) const { return m_blocked.contains(exeFileName); }

QStringList GroupConfig::iconOrder() const { return m_iconOrder; }

void GroupConfig::setIconOrder(const QStringList &order)
{
    m_iconOrder = order;
    saveToDisk();
}

void GroupConfig::setEnableSubCategory(bool enable)
{
    if (m_enableSubCat == enable) return;
    m_enableSubCat = enable;
    saveToDisk();
}

void GroupConfig::blockItem(const QString &exeFileName)
{
    if (m_blocked.contains(exeFileName)) return;
    m_blocked.insert(exeFileName);
    saveToDisk();
}

void GroupConfig::unblockItem(const QString &exeFileName)
{
    if (!m_blocked.contains(exeFileName)) return;
    m_blocked.remove(exeFileName);
    saveToDisk();
}

void GroupConfig::loadFromDisk()
{
    m_enableSubCat = false;
    m_blocked.clear();
    m_iconOrder.clear();

    QDir().mkpath(m_folderPath);
    QString cfgPath = configFilePath();
    if (!QFile::exists(cfgPath)) return;

    QSettings s(cfgPath, QSettings::IniFormat);
    s.setIniCodec("UTF-8");

    // 读取二级分类设置
    m_enableSubCat = s.value(QString::fromUtf8("General/EnableSubCategory"), false).toBool();

    // 读取隐藏（屏蔽）列表
    QStringList blockedList = s.value(QString::fromUtf8("Blocked/Items")).toStringList();
    for (const QString &name : blockedList) {
        QString t = name.trimmed();
        if (!t.isEmpty()) m_blocked.insert(t);
    }

    // 读取图标排序：[Order] 节，每行一个图标名，按行号顺序
    s.beginGroup(QString::fromUtf8("Order"));
    QStringList keys = s.childKeys();
    // 按数字排序
    std::sort(keys.begin(), keys.end(), [](const QString &a, const QString &b) {
        return a.toInt() < b.toInt();
    });
    for (const QString &key : keys) {
        QString name = s.value(key).toString().trimmed();
        if (!name.isEmpty())
            m_iconOrder.append(name);
    }
    s.endGroup();
}

void GroupConfig::saveToDisk()
{
    QDir().mkpath(m_folderPath);
    QString cfgPath = configFilePath();

    QSettings s(cfgPath, QSettings::IniFormat);
    s.setIniCodec("UTF-8");

    // 保存二级分类设置
    s.setValue(QString::fromUtf8("General/EnableSubCategory"), m_enableSubCat);

    // 保存隐藏（屏蔽）列表
    QStringList blockedList;
    for (const QString &name : m_blocked)
        blockedList.append(name);
    s.setValue(QString::fromUtf8("Blocked/Items"), blockedList);

    // 保存图标排序：[Order] 节，每行一个图标名，行号从1开始
    s.beginGroup(QString::fromUtf8("Order"));
    // 先清除旧键
    s.remove("");
    // 逐行写入
    for (int i = 0; i < m_iconOrder.size(); ++i) {
        s.setValue(QString::number(i + 1), m_iconOrder[i]);
    }
    s.endGroup();

    s.sync();
}
