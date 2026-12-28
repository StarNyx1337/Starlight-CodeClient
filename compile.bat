@echo off
title CodeEditor

REM === VS Build Tools ===
set VSPATH=
if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set VSPATH=C:\Program Files\Microsoft Visual Studio\2022\Community
if exist "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set VSPATH=C:\Program Files\Microsoft Visual Studio\2022\BuildTools
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat" set VSPATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\Community
if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set VSPATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools

if "%VSPATH%"=="" (
    echo [ERROR] Not found Visual Studio Build Tools
    echo.
    echo Download: https://visualstudio.microsoft.com/downloads/
    echo.
    echo Install: check "Desktop development with C++"
    pause
    exit /b 1
)

echo Found VS: %VSPATH%
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat"

echo Compile resource...
rc /nologo resource.rc
if %errorlevel% neq 0 (
    echo [ERROR] rc failed
    pause
    exit /b 1
)

echo Compile C++...
cl /nologo /EHsc /O2 /W3 /utf-8 CodeEditor.cpp resource.res /Fe:CodeEditor.exe
if %errorlevel% neq 0 (
    echo [ERROR] cl failed
    pause
    exit /b 1
)

echo.
echo [OK] CodeEditor.exe created
echo.
pause