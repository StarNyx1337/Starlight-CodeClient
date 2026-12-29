@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"

title Build Starlight CodeClient Installer / Uninstaller

if not exist "..\main.exe" (
    echo [错误] 缺少 ..\main.exe
    goto :err
)
if not exist "..\splash.exe" (
    echo [错误] 缺少 ..\splash.exe
    goto :err
)

set "VSPATH="
if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=C:\Program Files\Microsoft Visual Studio\2022\Community"
if exist "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=C:\Program Files\Microsoft Visual Studio\2022\BuildTools"
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\Community"
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VSPATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools"

if defined VSPATH goto :msvc
where g++ >nul 2>nul
if not errorlevel 1 goto :mingw

echo [错误] 未找到 Visual Studio Build Tools 或 MinGW-w64 (g++)。
goto :err

:msvc
echo [信息] 使用 MSVC: %VSPATH%
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto :err

echo [1/4] 编译 Unstall.exe 资源...
rc /nologo /fo Unstall.res Unstall.rc
if errorlevel 1 goto :err
echo [2/4] 编译 Unstall.exe...
cl /nologo /EHsc /O2 /W3 /utf-8 /DUNICODE /D_UNICODE /MT Unstall.cpp Unstall.res /Fe:..\Unstall.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib msimg32.lib shell32.lib ole32.lib uuid.lib advapi32.lib comctl32.lib
if errorlevel 1 goto :err

echo [3/4] 编译 NewInstallExe.exe 资源...
rc /nologo /fo NewInstallExe.res NewInstallExe.rc
if errorlevel 1 goto :err
echo [4/4] 编译 NewInstallExe.exe...
cl /nologo /EHsc /O2 /W3 /utf-8 /DUNICODE /D_UNICODE /MT NewInstallExe.cpp NewInstallExe.res /Fe:..\NewInstallExe.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib msimg32.lib shell32.lib ole32.lib uuid.lib advapi32.lib comctl32.lib
if errorlevel 1 goto :err
goto :ok

:mingw
where windres >nul 2>nul
if errorlevel 1 (
    echo [错误] 未找到 windres，请安装完整的 MinGW-w64。
    goto :err
)
echo [信息] 使用 MinGW-w64

echo [1/4] 编译 Unstall.exe 资源...
windres --codepage=65001 Unstall.rc -O coff -o Unstall.res
if errorlevel 1 goto :err
echo [2/4] 编译 Unstall.exe...
g++ -std=c++17 -O2 -Wall -Wextra -municode -DUNICODE -D_UNICODE -finput-charset=UTF-8 -fexec-charset=UTF-8 Unstall.cpp Unstall.res -o ..\Unstall.exe -mwindows -static -lole32 -luuid -ladvapi32 -lshell32 -lgdi32 -lmsimg32 -lcomctl32
if errorlevel 1 goto :err

echo [3/4] 编译 NewInstallExe.exe 资源...
windres --codepage=65001 NewInstallExe.rc -O coff -o NewInstallExe.res
if errorlevel 1 goto :err
echo [4/4] 编译 NewInstallExe.exe...
g++ -std=c++17 -O2 -Wall -Wextra -municode -DUNICODE -D_UNICODE -finput-charset=UTF-8 -fexec-charset=UTF-8 NewInstallExe.cpp NewInstallExe.res -o ..\NewInstallExe.exe -mwindows -static -lole32 -luuid -ladvapi32 -lshell32 -lgdi32 -lmsimg32 -lcomctl32
if errorlevel 1 goto :err
goto :ok

:ok
if exist Unstall.res del /q Unstall.res
if exist NewInstallExe.res del /q NewInstallExe.res
if exist Unstall.obj del /q Unstall.obj
if exist NewInstallExe.obj del /q NewInstallExe.obj
echo.
echo [成功] 已生成:
echo   %~dp0..\NewInstallExe.exe
echo   %~dp0..\Unstall.exe
echo.
if not defined CI pause
exit /b 0

:err
echo.
echo [失败] 编译失败，请查看上面的错误信息。
echo.
if not defined CI pause
exit /b 1
