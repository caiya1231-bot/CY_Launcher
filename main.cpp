#include "mainwindow.h"

#include <QApplication>
#include <QIcon>
#include <QFont>
#include <QMessageBox>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

int main(int argc, char *argv[])
{
#if (QT_VERSION >= QT_VERSION_CHECK(5, 6, 0))
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling, true);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps, true);
#endif

    QApplication a(argc, argv);
    a.setApplicationName(QString::fromUtf8("CY_Launcher"));
    a.setApplicationDisplayName(QString::fromUtf8("CY_Launcher 快捷启动"));
    a.setOrganizationName(QString::fromUtf8("CY"));
    a.setApplicationVersion(QString::fromUtf8("1.0.202608"));

#ifdef Q_OS_WIN
    // ---------- 单实例守卫 ----------
    HANDLE hMutex = CreateMutexW(NULL, TRUE,
                                 L"Global\\CY_LAUNCHER_SINGLE_INSTANCE_MUTEX");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        // 已有实例在跑：让它把主窗口唤起来，然后自己退出
        UINT showMsg = RegisterWindowMessageW(L"CY_LAUNCHER_SHOW_MAIN_WINDOW");
        if (showMsg) {
            HWND hwnd = FindWindowW(NULL, NULL);
            // 广播给所有顶层窗口，由已有实例的 nativeEvent 自行认领
            PostMessage(HWND_BROADCAST, showMsg, 0, 0);
            Q_UNUSED(hwnd);
        }
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }
#endif

    QFont uiFont(QString::fromUtf8("Microsoft YaHei"));
    uiFont.setPointSize(9);
    a.setFont(uiFont);

    MainWindow w;
    w.setWindowIcon(QIcon(QString::fromUtf8(":/images/app_icon.png")));
    w.show();

    int ret = a.exec();

#ifdef Q_OS_WIN
    if (hMutex) CloseHandle(hMutex);
#endif

    return ret;
}
