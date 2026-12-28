@echo off
title Compile CodeEditor (C#)
echo Compiling...
call "C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /out:CodeEditor.exe CodeEditor.cs /reference:System.Drawing.dll /reference:System.Windows.Forms.dll
if %%errorlevel%% equ 0 (
    echo.
    echo [OK] CodeEditor.exe created!
    echo.
) else (
    echo.
    echo [ERROR] Compile failed
    echo.
)
pause