#include "iconprovider.h"
#include "filescanner.h"

#include <QFileInfo>
#include <QFileIconProvider>
#include <QApplication>
#include <QStyle>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QImage>
#include <QDateTime>
#include <QDir>
#include <QImage>
#include <QDateTime>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#include <QtWin>
// PrivateExtractIcons 没有公开声明，但 shell32 里一直存在，可取超大图标
extern "C" __declspec(dllimport) UINT WINAPI PrivateExtractIconsW(
        LPCWSTR szFileName, int nIconIndex, int cxIcon, int cyIcon,
        HICON *phicon, UINT *piconid, UINT nIcons, UINT flags);
#endif

namespace {

// 图标缓存目录：放在程序目录下（绿色软件习惯，卸载即清）
QString cacheDir()
{
    QString d = QCoreApplication::applicationDirPath() + QDir::separator()
                + QString::fromUtf8("iconcache");
    QDir().mkpath(d);
    return d;
}

QString cacheKey(const QFileInfo &info)
{
    QCryptographicHash h(QCryptographicHash::Md5);
    h.addData(info.absoluteFilePath().toUtf8());
    h.addData(QByteArray::number(info.size()));
    h.addData(QByteArray::number(info.lastModified().toMSecsSinceEpoch()));
    return QString::fromLatin1(h.result().toHex());
}

// HICON -> QImage：Qt5.9 的 QtWin 没有 imageFromHICON，
// 而且 QPixmap 不能跨线程造，所以这里直接读 DIB 像素（32bpp 带 alpha）。
// 老式无 alpha 图标回退用 hbmMask 生成透明度。
QImage imageFromHIconSafe(HICON hIcon)
{
#ifdef Q_OS_WIN
    if (!hIcon) return QImage();

    ICONINFO ii;
    ZeroMemory(&ii, sizeof(ii));
    QImage result;
    if (GetIconInfo(hIcon, &ii)) {
        if (ii.hbmColor) {
            BITMAP bm;
            ZeroMemory(&bm, sizeof(bm));
            if (GetObject(ii.hbmColor, sizeof(bm), &bm) == sizeof(bm)) {
                const int w = bm.bmWidth;
                const int h = bm.bmHeight;
                if (w > 0 && h > 0) {
                    QImage color(w, h, QImage::Format_ARGB32);
                    BITMAPINFO bi;
                    ZeroMemory(&bi, sizeof(bi));
                    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
                    bi.bmiHeader.biWidth       = w;
                    bi.bmiHeader.biHeight      = -h;      // top-down
                    bi.bmiHeader.biPlanes      = 1;
                    bi.bmiHeader.biBitCount    = 32;
                    bi.bmiHeader.biCompression = BI_RGB;

                    HDC dc = CreateCompatibleDC(NULL);
                    int lines = 0;
                    if (dc)
                        lines = GetDIBits(dc, ii.hbmColor, 0, h,
                                          color.bits(), &bi, DIB_RGB_COLORS);
                    if (lines <= 0) {
                        if (dc) DeleteDC(dc);
                        dc = NULL;
                    }

                    bool hasAlpha = false;
                    if (lines > 0) {
                        for (int y = 0; y < h && !hasAlpha; ++y) {
                            const uchar *p = color.constScanLine(y);
                            for (int x = 0; x < w; ++x) {
                                if (p[x * 4 + 3]) { hasAlpha = true; break; }
                            }
                        }
                        result = color;
                    }

                    // 没有 alpha 的老图标：用 mask 决定哪些像素透明
                    if (!hasAlpha && dc && ii.hbmMask) {
                        QImage mask(w, h, QImage::Format_Mono);
                        BITMAPINFO mbi;
                        ZeroMemory(&mbi, sizeof(mbi));
                        mbi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
                        mbi.bmiHeader.biWidth       = w;
                        mbi.bmiHeader.biHeight      = -h;
                        mbi.bmiHeader.biPlanes      = 1;
                        mbi.bmiHeader.biBitCount    = 1;
                        mbi.bmiHeader.biCompression = BI_RGB;
                        if (GetDIBits(dc, ii.hbmMask, 0, h, mask.bits(), &mbi,
                                      DIB_RGB_COLORS) > 0) {
                            for (int y = 0; y < h; ++y) {
                                const uchar *ml = mask.constScanLine(y);
                                uchar *cl = reinterpret_cast<uchar *>(result.scanLine(y));
                                for (int x = 0; x < w; ++x) {
                                    const int bit = (ml[x >> 3] >> (7 - (x & 7))) & 1;
                                    cl[x * 4 + 3] = bit ? 0 : 255;   // mask=1 表示透明
                                }
                            }
                        }
                    }

                    if (dc) DeleteDC(dc);
                }
            }
            DeleteObject(ii.hbmColor);
        }
        if (ii.hbmMask) DeleteObject(ii.hbmMask);
    }
    DestroyIcon(hIcon);
    return result;
#else
    Q_UNUSED(hIcon);
    return QImage();
#endif
}

#ifdef Q_OS_WIN
// 依次尝试 256 / 128 / 48 / 32，拿到第一个非空图标
QImage extractHighRes(const QString &exePath)
{
    static const int sizes[] = {256, 128, 64, 48, 32};
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        HICON hIcon = NULL;
        UINT id = 0;
        UINT got = PrivateExtractIconsW((LPCWSTR)exePath.utf16(), 0,
                                        sizes[i], sizes[i], &hIcon, &id, 1, 0);
        if (got > 0 && hIcon) {
            QImage img = imageFromHIconSafe(hIcon);
            if (!img.isNull()) return img;
        }
    }

    HICON hIconLarge = NULL;
    int n = ExtractIconEx((LPCWSTR)exePath.utf16(), 0, &hIconLarge, NULL, 1);
    if (n > 0 && hIconLarge) {
        QImage img = imageFromHIconSafe(hIconLarge);
        if (!img.isNull()) return img;
    }

    SHFILEINFO sfi;
    memset(&sfi, 0, sizeof(sfi));
    DWORD_PTR ret = SHGetFileInfo((const wchar_t*)exePath.utf16(),
                                  FILE_ATTRIBUTE_NORMAL,
                                  &sfi, sizeof(sfi),
                                  SHGFI_ICON | SHGFI_LARGEICON | SHGFI_USEFILEATTRIBUTES);
    if (ret != 0 && sfi.hIcon)
        return imageFromHIconSafe(sfi.hIcon);

    return QImage();
}
#endif

} // namespace

QString IconProvider::cacheKeyFor(const QString &path, qint64 size, qint64 mtime)
{
    QCryptographicHash h(QCryptographicHash::Md5);
    h.addData(path.toUtf8());
    h.addData(QByteArray::number(size));
    h.addData(QByteArray::number(mtime));
    return QString::fromLatin1(h.result().toHex());
}

QPixmap IconProvider::pixmapFromCache(const QString &key)
{
    if (key.isEmpty()) return QPixmap();
    const QString png = cacheDir() + QDir::separator()
                        + key + QString::fromUtf8(".png");
    if (!QFile::exists(png)) return QPixmap();
    QPixmap cached;
    if (!cached.load(png)) return QPixmap();
    return cached;
}

// 线程安全：全程只用 QImage / 文件，不碰 QPixmap，可以放心在后台线程调
QImage IconProvider::iconImage(const QString &exePath, QString *keyOut)
{
    QFileInfo info(exePath);
    const bool ok = info.exists() && FileScanner::isExeFile(info.fileName());

    QString key;
    if (ok)
        key = cacheKeyFor(info.absoluteFilePath(), info.size(),
                          info.lastModified().toMSecsSinceEpoch());
    if (keyOut) *keyOut = key;

    if (!ok) {
        QIcon st = QApplication::style()->standardIcon(QStyle::SP_FileIcon);
        return st.pixmap(64).toImage();
    }

    // 1) 磁盘缓存
    const QString png = cacheDir() + QDir::separator() + key + QString::fromUtf8(".png");
    if (QFile::exists(png)) {
        QImage cached(png);
        if (!cached.isNull()) return cached;
    }

    // 2) 现取高分辨率，避免放大发虚
    QImage img;
#ifdef Q_OS_WIN
    img = extractHighRes(exePath);
#endif
    if (img.isNull()) {
        QFileIconProvider provider;
        img = provider.icon(info).pixmap(256).toImage();
    }
    if (img.isNull()) {
        QIcon st = QApplication::style()->standardIcon(QStyle::SP_ComputerIcon);
        img = st.pixmap(64).toImage();
    }

    // 3) 写缓存
    if (!img.isNull() && img.width() >= 16 && img.width() <= 512)
        img.save(png, "PNG");

    return img;
}

QPixmap IconProvider::iconPixmap(const QString &exePath, int size)
{
    QImage img = iconImage(exePath);
    if (img.isNull()) {
        QIcon st = QApplication::style()->standardIcon(QStyle::SP_FileIcon);
        return st.pixmap(size > 0 ? size : 64);
    }
    return QPixmap::fromImage(img);
}

QIcon IconProvider::extractIcon(const QString &exePath, int size)
{
    Q_UNUSED(size);
    QImage img = iconImage(exePath);
    if (img.isNull())
        return QApplication::style()->standardIcon(QStyle::SP_FileIcon);
    return QIcon(QPixmap::fromImage(img));
}
