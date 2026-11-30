@echo off
chcp 65001 >nul
setlocal

echo ============================================
echo   CY_Launcher  rebuild (Qt 5.9.9 / MinGW)
echo ============================================
echo.
echo 说明：本工程目录名含中文，qmake/moc 在中文路径下会报
echo       "Cannot open .../moc_predefs.h"，所以这里把源码
echo       复制到纯英文临时目录里编译，再把 exe 拿回来。
echo.

set SRC=%~dp0
if "%SRC:~-1%"=="\" set SRC=%SRC:~0,-1%
set QTDIR=F:\Qt\Qt5.9.9\5.9.9\mingw53_32
set MINGWDIR=F:\Qt\Qt5.9.9\Tools\mingw530_32
set BUILDDIR=%TEMP%\cylauncher_build

if not exist "%QTDIR%\bin\qmake.exe" (
    echo [错误] 找不到 qmake：%QTDIR%\bin\qmake.exe
    echo         请先把 rebuild.bat 里的 QTDIR 改成你机器上的 Qt 路径
    pause
    exit /b 1
)

set PATH=%QTDIR%\bin;%MINGWDIR%\bin;%PATH%

echo === 1/4 同步源码到英文临时目录 ===
if exist "%BUILDDIR%" rd /s /q "%BUILDDIR%"
mkdir "%BUILDDIR%"
copy /y "%SRC%\*.cpp"        "%BUILDDIR%" >nul
copy /y "%SRC%\*.h"          "%BUILDDIR%" >nul
copy /y "%SRC%\*.pro"        "%BUILDDIR%" >nul
copy /y "%SRC%\*.rc"         "%BUILDDIR%" >nul
copy /y "%SRC%\resources.qrc" "%BUILDDIR%" >nul
if exist "%SRC%\images" ( xcopy /e /i /y /q "%SRC%\images" "%BUILDDIR%\images" >nul )

echo === 2/4 qmake ===
pushd "%BUILDDIR%"
qmake CY_Launcher.pro -spec win32-g++ "CONFIG+=release"
if errorlevel 1 (
    popd
    echo [错误] qmake 失败
    pause
    exit /b 1
)

echo === 3/4 编译 ===
mingw32-make -j4
if errorlevel 1 (
    popd
    echo [错误] 编译失败，请查看上方报错
    pause
    exit /b 1
)
popd

echo === 4/4 拷回 bin 并部署 Qt 依赖 ===
if not exist "%SRC%\bin" mkdir "%SRC%\bin"
copy /y "%BUILDDIR%\bin\CY_Launcher.exe" "%SRC%\bin\CY_Launcher.exe" >nul
pushd "%SRC%\bin"
windeployqt --release CY_Launcher.exe
popd
rem windeployqt 有时会漏掉 Qt5Concurrent，补一份保证脱离 Qt 安装目录也能跑
if not exist "%SRC%\bin\Qt5Concurrent.dll" copy /y "%QTDIR%\bin\Qt5Concurrent.dll" "%SRC%\bin\" >nul

echo.
echo === 完成 ===
echo 可执行文件：%SRC%\bin\CY_Launcher.exe
pause
