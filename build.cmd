@echo off
setlocal
cd /d "%~dp0"
set "PATH=D:\myownprogram\Qt\Tools\mingw1310_64\bin;D:\myownprogram\Qt\6.11.2\mingw_64\bin;%PATH%"
if not exist build mkdir build
cd build
qmake ..\Prism.pro CONFIG+=release CONFIG-=debug || exit /b 1
mingw32-make -j2 || exit /b 1
copy /y ..\src\levels.txt release\ >nul
if "%1"=="run" release\Prism.exe
