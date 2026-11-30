#include "indexstore.h"
#include "filescanner.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCoreApplication>

IndexStore::IndexStore()
    : m_loaded(false), m_dirty(false)
{
}

QString IndexStore::indexDir()
{
    return QCoreApplication::applicationDirPath() + QDir::separator()
           + QString::fromUtf8("index");
}

QString IndexStore::indexPath()
{
    return indexDir() + QDir::separator() + QString::fromUtf8("index.json");
}

QString IndexStore::normalize(const QString &path)
{
    QString p = QDir::cleanPath(path);
    p.replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (p.length() > 1 && p.endsWith(QLatin1Char('/')))
        p.chop(1);
    if (p == QLatin1String("."))
        p.clear();
    // 根盘符统一成 "Z:"（不要尾斜杠，避免同一目录两种写法）
    return p;
}

bool IndexStore::load(const QString &rootDir)
{
    m_dirs.clear();
    m_loaded = false;
    m_dirty = false;
    m_root = normalize(rootDir);

    QFile f(indexPath());
    if (!f.open(QIODevice::ReadOnly))
        return false;

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;

    QJsonObject obj = doc.object();
    if (normalize(obj.value(QString::fromUtf8("root")).toString()) != m_root)
        return false;                      // 换了数据源，旧的别用

    QJsonObject dirs = obj.value(QString::fromUtf8("dirs")).toObject();
    for (QJsonObject::const_iterator it = dirs.constBegin(); it != dirs.constEnd(); ++it) {
        const QJsonObject d = it.value().toObject();
        DirEntry e;
        e.valid = true;
        e.full = d.value(QString::fromUtf8("f")).toBool();
        e.ts = static_cast<qint64>(d.value(QString::fromUtf8("t")).toDouble());

        QJsonArray subs = d.value(QString::fromUtf8("d")).toArray();
        for (int i = 0; i < subs.size(); ++i)
            e.subs << subs.at(i).toString();

        QJsonArray exes = d.value(QString::fromUtf8("e")).toArray();
        for (int i = 0; i < exes.size(); ++i) {
            QJsonArray a = exes.at(i).toArray();
            if (a.size() < 4) continue;
            Entry en;
            en.name    = a.at(0).toString();
            en.size    = static_cast<qint64>(a.at(1).toDouble());
            en.mtime   = static_cast<qint64>(a.at(2).toDouble());
            en.iconKey = a.at(3).toString();
            const QString dirPath = normalize(it.key());
            en.path = (dirPath.endsWith(QLatin1Char('/')))
                      ? dirPath + en.name
                      : dirPath + QLatin1Char('/') + en.name;
            e.exes << en;
        }
        m_dirs.insert(normalize(it.key()), e);
    }

    m_loaded = true;
    return true;
}

void IndexStore::beginFresh(const QString &rootDir)
{
    m_dirs.clear();
    m_root = normalize(rootDir);
    m_loaded = true;
    m_dirty = true;
}

bool IndexStore::save() const
{
    if (!m_loaded) return false;
    if (!QDir().mkpath(indexDir())) return false;

    QJsonObject obj;
    obj.insert(QString::fromUtf8("version"), 1);
    obj.insert(QString::fromUtf8("root"), m_root);
    obj.insert(QString::fromUtf8("builtAt"),
               static_cast<double>(QDateTime::currentMSecsSinceEpoch()));

    QJsonObject dirs;
    for (QMap<QString, DirEntry>::const_iterator it = m_dirs.constBegin();
         it != m_dirs.constEnd(); ++it) {
        const DirEntry &e = it.value();
        QJsonObject d;
        d.insert(QString::fromUtf8("t"), static_cast<double>(e.ts));
        d.insert(QString::fromUtf8("f"), e.full);
        QJsonArray subs;
        for (int i = 0; i < e.subs.size(); ++i) subs.append(e.subs.at(i));
        d.insert(QString::fromUtf8("d"), subs);

        QJsonArray exes;
        for (int i = 0; i < e.exes.size(); ++i) {
            const Entry &en = e.exes.at(i);
            QJsonArray a;
            a.append(en.name);
            a.append(static_cast<double>(en.size));
            a.append(static_cast<double>(en.mtime));
            a.append(en.iconKey);
            exes.append(a);
        }
        d.insert(QString::fromUtf8("e"), exes);
        dirs.insert(it.key(), d);
    }
    obj.insert(QString::fromUtf8("dirs"), dirs);

    // 先写临时文件再替换，避免写一半断电把索引写坏
    const QString tmp = indexPath() + QString::fromUtf8(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    f.close();
    QFile::remove(indexPath());
    return QFile::rename(tmp, indexPath());
}

void IndexStore::clear()
{
    m_dirs.clear();
    m_loaded = false;
    m_dirty = false;
    m_root.clear();
}

bool IndexStore::hasDir(const QString &dir) const
{
    return m_dirs.contains(normalize(dir));
}

const IndexStore::DirEntry *IndexStore::dir(const QString &dir) const
{
    QMap<QString, DirEntry>::const_iterator it = m_dirs.constFind(normalize(dir));
    if (it == m_dirs.constEnd()) return 0;
    return &it.value();
}

QStringList IndexStore::subNames(const QString &dir) const
{
    const DirEntry *e = this->dir(dir);
    return e ? e->subs : QStringList();
}

QVector<IndexStore::Entry> IndexStore::exeEntries(const QString &dir) const
{
    const DirEntry *e = this->dir(dir);
    return e ? e->exes : QVector<Entry>();
}

QVector<IndexStore::Entry> IndexStore::exeEntriesRecursive(const QString &dir) const
{
    QVector<Entry> out;
    const QString base = normalize(dir);
    if (!m_dirs.contains(base)) return out;

    const QString prefix = base + QLatin1Char('/');
    for (QMap<QString, DirEntry>::const_iterator it = m_dirs.constBegin();
         it != m_dirs.constEnd(); ++it) {
        const QString key = it.key();
        if (key != base && !key.startsWith(prefix))
            continue;
        const DirEntry &e = it.value();
        if (!e.valid) continue;            // 该层没扫过，数据不全，交给后台补
        for (int i = 0; i < e.exes.size(); ++i)
            out << e.exes.at(i);
    }
    return out;
}

bool IndexStore::setDir(const QString &dir, const DirEntry &entry)
{
    const QString key = normalize(dir);
    DirEntry e = entry;
    e.valid = true;
    if (e.ts == 0) e.ts = QDateTime::currentMSecsSinceEpoch();

    QMap<QString, DirEntry>::iterator it = m_dirs.find(key);
    if (it == m_dirs.end()) {
        m_dirs.insert(key, e);
        m_dirty = true;
        return true;
    }

    const DirEntry &old = it.value();
    bool changed = !old.valid || !old.full
                   || old.subs != e.subs
                   || old.exes.size() != e.exes.size();
    if (!changed) {
        for (int i = 0; i < e.exes.size() && !changed; ++i) {
            const Entry &a = old.exes.at(i);
            const Entry &b = e.exes.at(i);
            if (a.name != b.name || a.size != b.size || a.mtime != b.mtime)
                changed = true;
        }
    }

    // 老条目里的图标 key 还在，顺手带过去，避免重新取图标
    for (int i = 0; i < e.exes.size(); ++i) {
        if (!e.exes[i].iconKey.isEmpty()) continue;
        for (int j = 0; j < old.exes.size(); ++j) {
            if (old.exes.at(j).name == e.exes.at(i).name
                && old.exes.at(j).size == e.exes.at(i).size
                && old.exes.at(j).mtime == e.exes.at(i).mtime) {
                e.exes[i].iconKey = old.exes.at(j).iconKey;
                break;
            }
        }
    }

    it.value() = e;
    if (changed) m_dirty = true;
    return changed;
}

bool IndexStore::isDirComplete(const QString &dir) const
{
    const DirEntry *e = this->dir(dir);
    return e && e->valid && e->full;
}

void IndexStore::setIconKey(const QString &dir, const QString &exePath, const QString &key)
{
    QMap<QString, DirEntry>::iterator it = m_dirs.find(normalize(dir));
    if (it == m_dirs.end()) return;
    const QString name = QFileInfo(exePath).fileName();
    for (int i = 0; i < it.value().exes.size(); ++i) {
        if (it.value().exes.at(i).name == name) {
            if (it.value().exes.at(i).iconKey != key) {
                it.value().exes[i].iconKey = key;
                m_dirty = true;
            }
            return;
        }
    }
}

// 真正去列一个目录（只在后台线程调用）
IndexStore::DirEntry IndexStore::scanDirLive(const QString &dir)
{
    DirEntry e;
    e.valid = true;
    e.full = true;
    e.ts = QDateTime::currentMSecsSinceEpoch();

    QDir d(dir);
    if (!d.exists())
        return e;

    // 只列一次：网络盘上每多取一次目录就多一次往返
    d.setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::NoSymLinks);
    d.setSorting(QDir::Name | QDir::LocaleAware);
    const QFileInfoList list = d.entryInfoList();

    for (int i = 0; i < list.size(); ++i) {
        const QFileInfo &fi = list.at(i);
        if (fi.isDir()) {
            if (!fi.isHidden()) e.subs << fi.fileName();
            continue;
        }
        if (!fi.isFile() || !FileScanner::isExeFile(fi.fileName())) continue;
        Entry en;
        en.name  = fi.fileName();
        en.path  = fi.absoluteFilePath();
        en.size  = fi.size();
        en.mtime = fi.lastModified().toMSecsSinceEpoch();
        e.exes << en;
    }

    return e;
}
