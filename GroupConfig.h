#ifndef GROUPCONFIG_H
#define GROUPCONFIG_H

#include <QString>
#include <QSet>
#include <QStringList>

class GroupConfig
{
public:
    explicit GroupConfig(const QString &groupFolderPath);

    bool    enableSubCategory() const;
    QSet<QString> blockedItems() const;
    bool    isBlocked(const QString &exeFileName) const;

    void setEnableSubCategory(bool enable);
    void blockItem(const QString &exeFileName);
    void unblockItem(const QString &exeFileName);

    // 图标排序（编号列表）
    QStringList iconOrder() const;
    void setIconOrder(const QStringList &order);

    QString groupFolderPath() const { return m_folderPath; }
    QString configFilePath() const;

    static const QString CONFIG_FILENAME;

private:
    QString m_folderPath;
    bool    m_enableSubCat;
    QSet<QString> m_blocked;
    QStringList m_iconOrder;

    void loadFromDisk();
    void saveToDisk();
};

#endif // GROUPCONFIG_H
