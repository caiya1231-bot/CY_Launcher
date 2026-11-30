cmake_minimum_required(VERSION 3.5)
project(CY_Launcher LANGUAGES CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 查找 Qt5 模块
find_package(Qt5 COMPONENTS
    Core
    Gui
    Widgets
    WinExtras
    REQUIRED
)

# 源文件列表
set(PROJECT_SOURCES
    main.cpp
    MainWindow.h
    MainWindow.cpp
    rolanwidget.h
    rolanwidget.cpp
    AppTheme.h
    AppConfig.h
    GroupConfig.h
    GroupConfig.cpp
    FileScanner.h
    FileScanner.cpp
    IconProvider.h
    IconProvider.cpp
)

add_executable(CY_Launcher WIN32
    ${PROJECT_SOURCES}
    resources.qrc
    CY_Launcher.rc
)

target_link_libraries(CY_Launcher PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::WinExtras
)

if(WIN32)
    target_link_libraries(CY_Launcher PRIVATE
        shell32
        user32
    )
endif()
