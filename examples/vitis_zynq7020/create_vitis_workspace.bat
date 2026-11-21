@echo off
setlocal
REM 一键基于 fpga\test_002.xsa 生成并编译 Vitis 2021.1 原生工作空间
set SCRIPT_DIR=%~dp0
python -B "%SCRIPT_DIR%build_vitis_project.py" %*
if errorlevel 1 (
    echo [ERROR] Vitis 2021.1 workspace creation failed.
    exit /b 1
)
echo [OK] 请打开 Xilinx Vitis 2021.1 -> File -> Switch Workspace 选择 build\vitis_zynq7020_ws
endlocal
