@echo off
setlocal
chcp 65001 >nul
title TutorFlow - PBL2
cd /d "%~dp0"
if errorlevel 1 goto :folder_failed

rem Khi chạy lại, trở về đúng cửa sổ của dự án này nếu đang mở.
if exist "data\.tutorflow.lock" (
    powershell.exe -NoProfile -NonInteractive -Command ^
        "$paths = @([IO.Path]::GetFullPath('build\PBL2App.exe'), [IO.Path]::GetFullPath('build\Release\PBL2App.exe'));" ^
        "$app = Get-Process -Name PBL2App -ErrorAction SilentlyContinue | Where-Object { $_.Path -in $paths -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1;" ^
        "if (!$app) { exit 1 }; if (!(New-Object -ComObject WScript.Shell).AppActivate($app.Id)) { exit 2 }; exit 0"
    if not errorlevel 1 exit /b 0
    if errorlevel 2 if not errorlevel 3 (
        echo TutorFlow đang mở. Nhấn Alt+Tab để quay lại cửa sổ ứng dụng.
        pause
        exit /b 0
    )
)

echo [1/3] Đang kiểm tra TutorFlow...
where cmake >nul 2>&1
if errorlevel 1 (
    echo Không tìm thấy CMake. Hãy kiểm tra CMake, trình biên dịch C++17 và Qt 6 Widgets.
    pause
    exit /b 1
)
set "GENERATOR="
if not exist "build\CMakeCache.txt" (
    where ninja >nul 2>&1
    if not errorlevel 1 set "GENERATOR=-G Ninja"
)
cmake -S . -B build %GENERATOR% -DBUILD_QT_APP=ON -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto :build_failed
echo [2/3] Đang chuẩn bị ứng dụng. Vui lòng giữ cửa sổ này mở.
echo Sau khi sửa mã, bước biên dịch có thể mất một phút hoặc lâu hơn.
cmake --build build --config Release --target PBL2App --parallel 4
if errorlevel 1 goto :build_failed
set "APP=build\PBL2App.exe"
if exist "build\Release\PBL2App.exe" set "APP=build\Release\PBL2App.exe"
if not exist "%APP%" goto :build_failed
rem Chỉ khởi tạo bản GitHub mới khi data chưa có gì ngoài thư mục demo.
if not exist "data\admin.txt" (
    powershell.exe -NoProfile -NonInteractive -Command ^
        "$ErrorActionPreference = 'Stop'; $names = 'student.txt','tutor.txt','class.txt','contracts.txt','admin.txt';" ^
        "if (Get-ChildItem -LiteralPath data -Force | Where-Object { $_.Name -ne 'demo' }) { exit 1 };" ^
        "foreach ($name in $names) { if (!(Test-Path -LiteralPath ('data\demo\' + $name) -PathType Leaf)) { exit 1 } };" ^
        "foreach ($name in $names) { [IO.File]::Copy(('data\demo\' + $name), ('data\' + $name), $false) }"
    if errorlevel 1 (
        echo Không thể khởi tạo bản mẫu. Hãy kiểm tra thư mục data và tài khoản admin.txt.
        goto :failed
    )
    echo Bản mô phỏng trên GitHub. Đăng nhập bằng admin / PBL2demo.
)
echo [3/3] Đang mở TutorFlow...
start "" "%~dp0%APP%"
if errorlevel 1 goto :launch_failed
exit /b 0

:folder_failed
echo Không thể mở thư mục dự án. Hãy giải nén toàn bộ dự án trước khi chạy.
goto :failed
:build_failed
echo Không thể biên dịch TutorFlow. Xem thông báo lỗi ở phía trên.
goto :failed
:launch_failed
echo Không mở được "%APP%". Kiểm tra tệp ứng dụng và thư viện Qt.
:failed
pause
exit /b 1
