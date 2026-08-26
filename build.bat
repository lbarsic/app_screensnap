@echo off
setlocal enabledelayedexpansion
title Snap Capture - Build Script

echo.
echo  ==========================================
echo    Snap Capture  -  Build Script
echo  ==========================================
echo.

where i686-w64-mingw32-gcc >nul 2>&1
if errorlevel 1 (
    where gcc >nul 2>&1
    if errorlevel 1 (
        echo  [ERROR] MinGW GCC not found.
        echo  Install MinGW-w64 and add it to PATH, then try again.
        pause
        exit /b 1
    )
    set CC=gcc
    set WINDRES=windres
) else (
    set CC=i686-w64-mingw32-gcc
    set WINDRES=i686-w64-mingw32-windres
)

echo  Found compiler: %CC%
echo.

if not exist assets\app.ico (
    echo  [1/3]  Generating icon...
    python scripts\generate_icon.py
    if errorlevel 1 (
        echo  [ERROR] Icon generation failed. Pillow is required: pip install pillow
        pause
        exit /b 1
    )
) else (
    echo  [1/3]  Icon already present.
)

echo  [2/3]  Compiling...
%CC% -O2 -Wall -DUNICODE -D_UNICODE -DWINVER=0x0501 -D_WIN32_WINNT=0x0501 -c src\main.c -o src\main.o
if errorlevel 1 goto :fail
%CC% -O2 -Wall -DUNICODE -D_UNICODE -DWINVER=0x0501 -D_WIN32_WINNT=0x0501 -c src\settings.c -o src\settings.o
if errorlevel 1 goto :fail
%CC% -O2 -Wall -DUNICODE -D_UNICODE -DWINVER=0x0501 -D_WIN32_WINNT=0x0501 -c src\capture.c -o src\capture.o
if errorlevel 1 goto :fail

%WINDRES% -I. -Isrc src\app.rc -O coff -o src\app.res
if errorlevel 1 goto :fail

echo  [3/3]  Linking...
%CC% -mwindows -municode -static-libgcc -Wl,--major-os-version,5,--minor-os-version,1 -Wl,--major-subsystem-version,5,--minor-subsystem-version,1 -o Snap_Capture.exe src\main.o src\settings.o src\capture.o src\app.res -lgdiplus -lole32 -luuid -lshlwapi -lshell32 -lcomdlg32 -lgdi32 -luser32 -lcomctl32 -lwinmm -ladvapi32
if errorlevel 1 goto :fail

echo.
echo  ==========================================
echo    Output file:  Snap_Capture.exe
echo  ==========================================
echo.
echo  This single .exe is fully portable.
echo  No installation needed - just copy and run.
echo  Works on Windows XP and later.
echo.
pause
exit /b 0

:fail
echo.
echo  [ERROR] Build failed. Check the output above.
pause
exit /b 1
