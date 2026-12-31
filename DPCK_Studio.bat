@echo off
setlocal EnableExtensions

set "DPCK_ROOT=%~dp0"
set "PYTHONPATH=%DPCK_ROOT%tools"
set "PYTHONUTF8=1"
set "ENV_ROOT=%DPCK_ROOT%.dpck_env"
set "VENV_DIR=%ENV_ROOT%\venv"
set "VENV_PY=%VENV_DIR%\Scripts\python.exe"
set "VENV_PYW=%VENV_DIR%\Scripts\pythonw.exe"
set "UV_BIN=%ENV_ROOT%\bin\uv.exe"
set "REQ_FILE=%DPCK_ROOT%tools\requirements-lab.txt"
set "MIRROR_TUNA=https://pypi.tuna.tsinghua.edu.cn/simple"
set "MIRROR_ALIYUN=https://mirrors.aliyun.com/pypi/simple/"

set "RUN_CONSOLE=0"
set "BOOTSTRAP_ONLY=0"
if /i "%~1"=="--console" set "RUN_CONSOLE=1"
if /i "%~1"=="--bootstrap-only" set "BOOTSTRAP_ONLY=1"
if not "%~1"=="" set "RUN_CONSOLE=1"

:: ==========================================================================
:: L0: Reuse existing isolated .dpck_env\venv if already ready
:: ==========================================================================
if exist "%VENV_PY%" (
    "%VENV_PY%" -B -c "import sys, tkinter, kconfiglib, numpy; raise SystemExit(0 if sys.version_info >= (3, 10) else 1)" >nul 2>&1
    if not errorlevel 1 (
        set "TARGET_PY=%VENV_PY%"
        set "TARGET_PYW=%VENV_PYW%"
        goto :launch
    )
    echo [DPCK Studio] Isolated venv missing packages, installing dependencies...
    call :install_deps_venv "%VENV_PY%"
    if not errorlevel 1 (
        set "TARGET_PY=%VENV_PY%"
        set "TARGET_PYW=%VENV_PYW%"
        goto :launch
    )
)

:: ==========================================================================
:: L1: Probe real system Python 3.10+ (skip WindowsApps Store stub) with Tk
:: ==========================================================================
set "SYS_PY="
call :find_system_python
if defined SYS_PY (
    "%SYS_PY%" -B -c "import tkinter, kconfiglib, numpy" >nul 2>&1
    if not errorlevel 1 (
        set "TARGET_PY=%SYS_PY%"
        for %%I in ("%SYS_PY%") do set "SYS_PYW=%%~dpIpythonw.exe"
        if exist "%SYS_PYW%" (
            set "TARGET_PYW=%SYS_PYW%"
        ) else (
            set "TARGET_PYW=%SYS_PY%"
        )
        goto :launch
    )
    echo [DPCK Studio] Found system Python: %SYS_PY%
    echo [DPCK Studio] Creating isolated venv at .dpck_env\venv and installing deps...
    if not exist "%ENV_ROOT%" mkdir "%ENV_ROOT%" >nul 2>&1
    "%SYS_PY%" -m venv "%VENV_DIR%"
    if not errorlevel 1 (
        call :install_deps_venv "%VENV_PY%"
        if not errorlevel 1 (
            set "TARGET_PY=%VENV_PY%"
            set "TARGET_PYW=%VENV_PYW%"
            goto :launch
        )
    )
    echo [DPCK Studio] System Python venv setup failed; falling back to portable Python...
)

:: ==========================================================================
:: L2: No usable system Python -> Download isolated uv + standalone Python 3.11
:: ==========================================================================
echo.
echo [DPCK Studio] No usable system Python 3.10+ (with tkinter) found.
echo [DPCK Studio] Bootstrapping isolated Python 3.11 inside .dpck_env\ ...
echo [DPCK Studio] (No admin rights required; system PATH/registry will NOT be modified.)
echo.

call :ensure_uv
if errorlevel 1 goto :bootstrap_failed

set "UV_PYTHON_INSTALL_DIR=%ENV_ROOT%\python"
set "UV_CACHE_DIR=%ENV_ROOT%\cache"
if not exist "%UV_PYTHON_INSTALL_DIR%" mkdir "%UV_PYTHON_INSTALL_DIR%" >nul 2>&1
if not exist "%UV_CACHE_DIR%" mkdir "%UV_CACHE_DIR%" >nul 2>&1

echo [DPCK Studio] Downloading standalone Python 3.11 and creating venv...
"%UV_EXE%" venv --python 3.11 --managed-python "%VENV_DIR%"
if errorlevel 1 (
    echo [DPCK Studio] Official Python download failed; retrying via mirror...
    set "UV_PYTHON_INSTALL_MIRROR=https://ghfast.top/https://github.com/astral-sh/python-build-standalone/releases/download"
    "%UV_EXE%" venv --python 3.11 --managed-python "%VENV_DIR%"
)
if errorlevel 1 (
    echo [DPCK Studio] Failed to download standalone Python 3.11.
    goto :bootstrap_failed
)

echo [DPCK Studio] Installing DPCK Studio dependencies (kconfiglib + numpy)...
"%UV_EXE%" pip install --python "%VENV_PY%" -r "%REQ_FILE%"
if errorlevel 1 (
    echo [DPCK Studio] Official PyPI failed; retrying via Tsinghua TUNA mirror...
    "%UV_EXE%" pip install --python "%VENV_PY%" --index-url "%MIRROR_TUNA%" -r "%REQ_FILE%"
)
if errorlevel 1 (
    echo [DPCK Studio] Tsinghua mirror failed; retrying via Aliyun mirror...
    "%UV_EXE%" pip install --python "%VENV_PY%" --index-url "%MIRROR_ALIYUN%" -r "%REQ_FILE%"
)
if errorlevel 1 goto :bootstrap_failed

"%VENV_PY%" -B -c "import tkinter, kconfiglib, numpy" >nul 2>&1
if errorlevel 1 goto :bootstrap_failed

set "TARGET_PY=%VENV_PY%"
set "TARGET_PYW=%VENV_PYW%"
echo [DPCK Studio] Isolated environment ready. Launching Studio...
goto :launch

:: ==========================================================================
:: Launch Studio (GUI without console vs CLI console mode)
:: ==========================================================================
:launch
if "%BOOTSTRAP_ONLY%"=="1" (
    echo [DPCK Studio] Bootstrap ready: %TARGET_PY%
    exit /b 0
)

if "%RUN_CONSOLE%"=="0" (
    if exist "%TARGET_PYW%" (
        start "" "%TARGET_PYW%" -B -m dpck_tools.studio
        exit /b 0
    )
)

if /i "%~1"=="--console" (
    "%TARGET_PY%" -B -m dpck_tools.studio
) else (
    "%TARGET_PY%" -B -m dpck_tools.studio %*
)
set "EXIT_CODE=%errorlevel%"
if not "%EXIT_CODE%"=="0" (
    if "%~1"=="" pause
    if /i "%~1"=="--console" pause
)
exit /b %EXIT_CODE%

:: ==========================================================================
:: L3: Offline / Bootstrap failure guidance
:: ==========================================================================
:bootstrap_failed
echo.
echo ============================================================================
echo [ERROR] DPCK Studio failed to bootstrap a Python runtime automatically.
echo.
echo Suggestions:
echo   1. For offline/air-gapped PCs, download the portable Windows bundle from
echo      GitHub Releases: dpck-vX.Y.Z-studio-win64.zip (run DPCK_Studio.exe).
echo   2. Or install Python 3.10+ (enable "Add to PATH" and "tcl/tk"), then run:
echo      python -m pip install -r tools\requirements-lab.txt
echo ============================================================================
if "%~1"=="" pause
if /i "%~1"=="--console" pause
exit /b 1

:: ==========================================================================
:: Subroutines
:: ==========================================================================
:find_system_python
for /f "delims=" %%P in ('where python 2^>nul') do (
    echo "%%P" | findstr /i "\\WindowsApps\\" >nul
    if errorlevel 1 (
        "%%P" -B -c "import sys, tkinter; raise SystemExit(0 if sys.version_info >= (3, 10) else 1)" >nul 2>&1
        if not errorlevel 1 (
            set "SYS_PY=%%P"
            exit /b 0
        )
    )
)
where py >nul 2>&1
if not errorlevel 1 (
    for /f "delims=" %%P in ('py -3 -B -c "import sys, tkinter; print(sys.executable) if sys.version_info >= (3, 10) else sys.exit(1)" 2^>nul') do (
        echo "%%P" | findstr /i "\\WindowsApps\\" >nul
        if errorlevel 1 (
            if exist "%%P" (
                set "SYS_PY=%%P"
                exit /b 0
            )
        )
    )
)
exit /b 1

:install_deps_venv
set "VPY=%~1"
"%VPY%" -m pip install --disable-pip-version-check -r "%REQ_FILE%"
if not errorlevel 1 exit /b 0
echo [DPCK Studio] Official PyPI failed; retrying via Tsinghua TUNA mirror...
"%VPY%" -m pip install --disable-pip-version-check -i "%MIRROR_TUNA%" -r "%REQ_FILE%"
if not errorlevel 1 exit /b 0
echo [DPCK Studio] Tsinghua mirror failed; retrying via Aliyun mirror...
"%VPY%" -m pip install --disable-pip-version-check -i "%MIRROR_ALIYUN%" -r "%REQ_FILE%"
exit /b %errorlevel%

:ensure_uv
if exist "%UV_BIN%" (
    set "UV_EXE=%UV_BIN%"
    exit /b 0
)
for /f "delims=" %%U in ('where uv 2^>nul') do (
    set "UV_EXE=%%U"
    exit /b 0
)
if not exist "%ENV_ROOT%\bin" mkdir "%ENV_ROOT%\bin" >nul 2>&1
set "UV_ZIP=%ENV_ROOT%\bin\uv.zip"
echo [DPCK Studio] Downloading portable uv.exe bootstrapper...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "$ProgressPreference='SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12; " ^
    "$urls=@('https://github.com/astral-sh/uv/releases/latest/download/uv-x86_64-pc-windows-msvc.zip','https://ghfast.top/https://github.com/astral-sh/uv/releases/latest/download/uv-x86_64-pc-windows-msvc.zip'); " ^
    "$ok=$false; foreach($u in $urls){ try { Invoke-WebRequest -Uri $u -OutFile '%UV_ZIP%' -UseBasicParsing -TimeoutSec 60; $ok=$true; break } catch {} }; " ^
    "if(-not $ok){ exit 1 }; " ^
    "Expand-Archive -Path '%UV_ZIP%' -DestinationPath '%ENV_ROOT%\bin' -Force; " ^
    "Remove-Item -Path '%UV_ZIP%' -Force -ErrorAction SilentlyContinue"
if errorlevel 1 exit /b 1
if exist "%UV_BIN%" (
    set "UV_EXE=%UV_BIN%"
    exit /b 0
)
exit /b 1
