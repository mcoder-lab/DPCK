@echo off
setlocal
set "DPCK_ROOT=%~dp0"
set "PYTHONPATH=%DPCK_ROOT%tools"

if /i "%~1"=="--console" goto :run_console

where pythonw >nul 2>&1
if not errorlevel 1 (
    start "" pythonw -B -m dpck_tools.studio
    exit /b 0
)

:run_console
where python >nul 2>&1
if not errorlevel 1 (
    python -B -m dpck_tools.studio %*
    if errorlevel 1 pause
    exit /b %errorlevel%
)

where py >nul 2>&1
if not errorlevel 1 (
    py -3 -B -m dpck_tools.studio %*
    if errorlevel 1 pause
    exit /b %errorlevel%
)

echo [ERROR] Python 3.10+ not found in PATH. Please install Python and enable Add to PATH.
pause
exit /b 1
