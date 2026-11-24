@echo off
setlocal
REM Build a native Xilinx Vitis workspace from your Vivado-exported Zynq-7000 .xsa file
REM Usage: create_vitis_workspace.bat --xsa <path\to\board.xsa> [--xsct <path\to\xsct.bat>]
set "SCRIPT_DIR=%~dp0"
if "%~1"=="" (
    echo Usage: create_vitis_workspace.bat --xsa ^<path\to\board.xsa^> [--xsct ^<path\to\xsct.bat^>]
    echo Tip: For a graphical one-click experience, double-click DPCK_Studio.bat in the repo root.
    exit /b 1
)
python -B "%SCRIPT_DIR%build_vitis_project.py" %*
if errorlevel 1 (
    echo [ERROR] Vitis workspace creation failed.
    exit /b 1
)
echo [OK] Open Xilinx Vitis -^> File -^> Switch Workspace -^> build\vitis_zynq7020_ws
endlocal
