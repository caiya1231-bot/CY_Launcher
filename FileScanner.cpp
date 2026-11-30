#include "filescanner.h"
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>

QStringList FileScanner::scanExeRecursive(const QString &dirPath, const QSet<QString> &blockedItems)
{
    QStringList out;
    if (!QDir(dirPath).exists()) return out;

    QDirIterator it(dirPath,
                    QStringList() << QString::fromUtf8("*.exe"),
                    QDir::Files | QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        QFileInfo info = it.fileInfo();
        if (!blockedItems.isEmpty() && blockedItems.contains(info.fileName()))
            continue;
        out.append(info.absoluteFilePath());
    }
    return out;
}

QStringList FileScanner::scanExeShallow(const QString &dirPath, const QSet<QString> &blockedItems)
{
    QStringList out;
    QDir dir(dirPath);
    if (!dir.exists()) return out;

    QFileInfoList list = dir.entryInfoList(QStringList() << QString::fromUtf8("*.exe"),
                                           QDir::Files | QDir::NoSymLinks);
    for (int i = 0; i < list.size(); ++i) {
        const QFileInfo &fi = list.at(i);
        if (!blockedItems.isEmpty() && blockedItems.contains(fi.fileName()))
            continue;
        out.append(fi.absoluteFilePath());
    }
    return out;
}

QStringList FileScanner::scanSubFolders(const QString &dirPath)
{
    QStringList out;
    QDir dir(dirPath);
    if (!dir.exists()) return out;
    dir.setFilter(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
    QFileInfoList list = dir.entryInfoList();
    for (const QFileInfo &fi : list)
        if (!fi.isHidden())
            out.append(fi.fileName());
    return out;
}

bool FileScanner::isExeFile(const QString &fileName)
{
    return fileName.endsWith(QString::fromUtf8(".exe"), Qt::CaseInsensitive);
}
