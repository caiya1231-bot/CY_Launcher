######################################################################
# CY_Launcher - 仿 Rolan3 快捷启动工具（Qt 5.9 Widgets）
#
# 编译环境：
#   F:\Qt\Qt5.9.9\5.9.9\mingw53_32
#   F:\Qt\Qt5.9.9\Tools\mingw530_32
######################################################################

QT       += core gui widgets winextras concurrent

TARGET   = CY_Launcher
TEMPLATE = app
CONFIG  += c++11

# 输出目录统一到 bin/，避免 release/bin 里堆多份 exe
DESTDIR = $$PWD/bin

# ========== 编译器编码设置 ==========
win32-msvc*{
    QMAKE_CXXFLAGS += /utf-8
}
win32-g++{
    QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
}

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    main.cpp \
    MainWindow.cpp \
    rolanwidget.cpp \
    GroupConfig.cpp \
    FileScanner.cpp \
    IconProvider.cpp \
    IndexStore.cpp

HEADERS += \
    MainWindow.h \
    rolanwidget.h \
    AppTheme.h \
    AppConfig.h \
    GroupConfig.h \
    FileScanner.h \
    IconProvider.h \
    IndexStore.h

RESOURCES += resources.qrc

win32 {
    LIBS += -lshell32 -luser32 -lgdi32 -lcomdlg32
    RC_FILE = CY_Launcher.rc
}
