@echo off
setlocal
REM Build a native Xilinx Vitis 2021.1 workspace from fpga\test_002.xsa
set SCRIPT_DIR=%~dp0
python -B "%SCRIPT_DIR%build_vitis_project.py" %*
if errorlevel 1 (
    echo [ERROR] Vitis 2021.1 workspace creation failed.
    exit /b 1
)
echo [OK] Open Xilinx Vitis 2021.1 -^> File -^> Switch Workspace -^> build\vitis_zynq7020_ws
endlocal
