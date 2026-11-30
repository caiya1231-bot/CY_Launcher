#ifndef ICONPROVIDER_H
#define ICONPROVIDER_H

#include <QIcon>
#include <QPixmap>
#include <QImage>
#include <QString>

class IconProvider
{
public:
    // 取 exe 图标。内部带磁盘缓存（exe 同目录的 iconcache 文件夹），
    // 并且优先取 256px 大图标，避免把 32px 图标放大后发虚。
    static QIcon extractIcon(const QString &exePath, int size = 32);

    // 只要 pixmap 的入口（批量加载时用，避免 QIcon 再包一层）
    static QPixmap iconPixmap(const QString &exePath, int size = 0);

    // 线程安全版：后台线程取图（QImage 可以在非 GUI 线程里造，QPixmap 不行）
    // keyOut 返回图标缓存 key，供索引复用
    static QImage iconImage(const QString &exePath, QString *keyOut = nullptr);

    // 由大小/修改时间算缓存 key（索引里存的就是它，不必再 stat 一次网络盘）
    static QString cacheKeyFor(const QString &path, qint64 size, qint64 mtime);
    // 直接按 key 读磁盘缓存，秒出；没有则返回空
    static QPixmap pixmapFromCache(const QString &key);
};

#endif // ICONPROVIDER_H
