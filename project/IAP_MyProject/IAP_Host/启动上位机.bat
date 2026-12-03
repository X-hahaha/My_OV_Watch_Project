@echo off
chcp 65001 >nul
setlocal
cd /d "%~dp0"

where python >nul 2>nul
if errorlevel 1 (
    echo [ERROR] Python not found. Install Python 3 and tick "Add python.exe to PATH".
    pause
    exit /b 1
)

python "%~dp0iap_host.py" %*
if errorlevel 1 (
    echo.
    echo [INFO] If it failed due to missing modules, run:
    echo        python -m pip install -r "%~dp0requirements.txt"
    pause
)
endlocal
