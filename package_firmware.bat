@echo off
chcp 65001 > nul
echo =======================================================
echo  CoreInk Humidor Monitor - 一键打包 M5Burner 发布固件
echo =======================================================
echo.

set SCRIPT_DIR=%~dp0
cd /d "%SCRIPT_DIR%"

where python >nul 2>nul
if %errorlevel% neq 0 (
    echo [错误] 未在系统 PATH 中找到 Python，请确认已安装 Python。
    pause
    exit /b 1
)

python "%SCRIPT_DIR%scripts\package_firmware.py" %*

if %errorlevel% neq 0 (
    echo.
    echo [错误] 打包过程中出现异常。
    pause
    exit /b 1
)

echo.
echo 打包成功！产物已存放在 dist 目录下。
if "%1"=="" (
    pause
)
