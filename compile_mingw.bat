@echo off
chcp 65001 >nul
title 编译 CodeEditor (MinGW)

where g++ >nul 2>nul
if %errorlevel% neq 0 (
    echo [错误] 未找到 MinGW-w64 (g++)。
    echo.
    echo 请安装 MinGW-w64: https://www.mingw-w64.org/
    echo 或使用 Scoop: scoop install mingw
    echo 或使用 MSYS2: pacman -S mingw-w64-x86_64-gcc
    pause
    exit /b 1
)

echo [信息] 找到 g++
g++ --version | findstr "g++"

echo [信息] 编译中... (使用 windres 编译资源)
windres resource.rc -O coff -o resource.o
if %errorlevel% neq 0 (
    echo [警告] 资源编译失败，使用无对话框版本
    set NO_DIALOG=-DNO_DIALOG_RESOURCE
)

g++ -std=c++17 -O2 -Wall -municode CodeEditor.cpp resource.o -o CodeEditor.exe -lcomctl32 -lcomdlg32 -lriched20 -static
if %errorlevel% neq 0 (
    echo [错误] 编译失败
    pause
    exit /b 1
)

echo.
echo [成功] 编译完成！输出: CodeEditor.exe
echo.
pause
