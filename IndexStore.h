#ifndef INDEXSTORE_H
#define INDEXSTORE_H

#include <QString>
#include <QStringList>
#include <QVector>
#include <QHash>
#include <QMap>

/*
 * 目录索引：把"文件夹即数据库"的结构缓存成一个 JSON 文件，
 * 启动时直接读文件铺界面（本地磁盘，毫秒级），不用等网络盘列目录。
 *
 * 结构（每个目录一条记录）：
 *   subs : 直属子目录名（决定 Tab / 分组 / 二级分类）
 *   exes : 直属 exe（名字 + 大小 + 修改时间 + 图标缓存 key）
 *
 * key 含 大小/修改时间，exe 被替换掉后 key 变化，图标自然失效重取。
 */
class IndexStore
{
public:
    struct Entry {
        QString name;
        QString path;
        qint64  size;
        qint64  mtime;
        QString iconKey;
    };

    struct DirEntry {
        bool        valid;
        bool        full;        // 是否完整扫过（子目录 + 直属 exe 都拿到了）
        qint64      ts;          // 该目录上次扫描时间（ms epoch）
        QStringList subs;
        QVector<Entry> exes;
        DirEntry() : valid(false), full(false), ts(0) {}
    };

    IndexStore();

    static QString indexPath();
    static QString indexDir();

    // 读索引；rootDir 不一致时整体丢弃（换了数据源不能复用）
    bool load(const QString &rootDir);
    // 没有可用索引时，建一个空索引开始积累（否则 save 不生效）
    void beginFresh(const QString &rootDir);
    bool save() const;
    void clear();

    bool isLoaded() const { return m_loaded; }
    QString root() const { return m_root; }
    QStringList allDirs() const { return m_dirs.keys(); }
    int dirCount() const { return m_dirs.size(); }

    bool hasDir(const QString &dir) const;
    const DirEntry *dir(const QString &dir) const;
    // 该目录是否有过完整记录（子目录 + exe 都扫过），否则界面还得真扫一次
    bool isDirComplete(const QString &dir) const;
    QStringList subNames(const QString &dir) const;
    QVector<Entry> exeEntries(const QString &dir) const;              // 只看本层
    QVector<Entry> exeEntriesRecursive(const QString &dir) const;     // 含所有子目录

    // 整目录替换（后台刷新完成后调用）；返回是否与旧数据不同
    bool setDir(const QString &dir, const DirEntry &entry);
    void setIconKey(const QString &dir, const QString &exePath, const QString &key);
    void setDirty(bool dirty = true) { m_dirty = dirty; }
    bool isDirty() const { return m_dirty; }

    static QString normalize(const QString &path);
    static DirEntry scanDirLive(const QString &dir);   // 真扫一个目录（后台线程用）

private:
    bool                 m_loaded;
    bool                 m_dirty;
    QString              m_root;
    QMap<QString, DirEntry> m_dirs;
};

#endif // INDEXSTORE_H
