@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem Build script for Prism (Qt 6 GUI). Requires qmake and a matching mingw32-make.
rem If needed, override the toolchain directories before running, for example:
rem   set QT_BIN=D:\Qt\6.11.2\mingw_64\bin
rem   set MINGW_BIN=D:\Qt\Tools\mingw1310_64\bin
rem   build.cmd          (build only)
rem   build.cmd run      (build, copy levels.txt, then launch Prism)
if defined QT_BIN set "PATH=%QT_BIN%;%PATH%"

set "QMAKE_EXE="
for /f "delims=" %%Q in ('where qmake.exe 2^>nul') do if not defined QMAKE_EXE set "QMAKE_EXE=%%Q"
if not defined QMAKE_EXE (
    echo [ERROR] qmake was not found. Add Qt's bin directory to PATH or set QT_BIN.
    exit /b 1
)

rem If MINGW_BIN was not given, try the MinGW toolchain installed next to Qt,
rem e.g. C:\Qt\Tools\mingw1310_64\bin, so the compiler matches this Qt build.
if not defined MINGW_BIN (
    for %%Q in ("%QMAKE_EXE%") do set "QT_BIN_DIR=%%~dpQ"
    for %%B in ("%QT_BIN_DIR%..") do set "QT_ARCH_DIR=%%~fB"
    for %%V in ("%QT_ARCH_DIR%\..") do set "QT_VER_DIR=%%~fV"
    for %%R in ("%QT_VER_DIR%\..") do set "QT_ROOT=%%~fR"
    for /d %%D in ("%QT_ROOT%\Tools\mingw*") do (
        if not defined MINGW_BIN if exist "%%~fD\bin\mingw32-make.exe" set "MINGW_BIN=%%~fD\bin"
    )
)
if defined MINGW_BIN set "PATH=%MINGW_BIN%;%PATH%"

where mingw32-make >nul 2>nul
if errorlevel 1 (
    echo [ERROR] mingw32-make was not found. Add MinGW's bin directory to PATH or set MINGW_BIN.
    exit /b 1
)

if not exist build mkdir build
pushd build
qmake ..\Prism.pro CONFIG+=release CONFIG-=debug || (popd & exit /b 1)
mingw32-make -j2 || (popd & exit /b 1)
popd

rem On Windows qmake normally writes build\release\Prism.exe;
rem handle the case where it is written directly into build\ as well.
set "EXEDIR=build\release"
if not exist "%EXEDIR%\Prism.exe" set "EXEDIR=build"
if not exist "%EXEDIR%\Prism.exe" (
    echo [ERROR] Prism.exe was not produced.
    exit /b 1
)
copy /y resources\levels.txt "%EXEDIR%\" >nul

if /i "%~1"=="run" "%EXEDIR%\Prism.exe"
