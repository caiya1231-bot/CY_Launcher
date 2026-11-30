#ifndef FILESCANNER_H
#define FILESCANNER_H

#include <QString>
#include <QStringList>
#include <QSet>

class FileScanner
{
public:
    static QStringList scanExeRecursive(const QString &dirPath,
                                        const QSet<QString> &blockedItems = QSet<QString>());
    // 只扫第一层（不进入子目录），用于"根目录"视图
    static QStringList scanExeShallow(const QString &dirPath,
                                      const QSet<QString> &blockedItems = QSet<QString>());
    static QStringList scanSubFolders(const QString &dirPath);
    static bool isExeFile(const QString &fileName);
};

#endif // FILESCANNER_H
