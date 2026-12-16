@echo off
chcp 65001 >nul
title TutorFlow - PBL2
cd /d "%~dp0"
if not exist "build\PBL2App.exe" (
    echo Dang bien dich TutorFlow voi bo icon Lucide moi...
    where cmake >nul 2>&1
    if errorlevel 1 (
        echo Loi: Can cai CMake, trinh bien dich C++17 va Qt 6 Widgets truoc khi chay.
        pause
        exit /b 1
    )
    cmake -S . -B build
    if errorlevel 1 goto :build_failed
    cmake --build build --parallel 4
    if errorlevel 1 goto :build_failed
)
start "" "%~dp0build\PBL2App.exe"
exit /b 0
:build_failed
echo Khong the bien dich. Kiem tra Qt6 Widgets, CMake va compiler.
pause
exit /b 1
