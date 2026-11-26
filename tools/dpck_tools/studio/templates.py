# SPDX-License-Identifier: Apache-2.0
"""Code, build-script, and Chinese user-guide templates for DPCK Studio exporters."""

from __future__ import annotations

from pathlib import Path
from typing import Iterable

from dpck_tools.studio.session import ConfigSummary


ECLIPSE_UTF8_PROJECT_PREFS = (
    "eclipse.preferences.version=1\n"
    "encoding/<project>=UTF-8\n"
)

ECLIPSE_UTF8_WORKSPACE_PREFS = (
    "eclipse.preferences.version=1\n"
    "encoding=UTF-8\n"
)


def sanitize_project_name(name: str) -> str:
    """Validate and clean a project identifier suitable for CCS/Vitis/CMake."""
    cleaned = name.strip()
    if not cleaned:
        raise ValueError("工程名称不能为空")
    if not cleaned[0].isalpha() and cleaned[0] != "_":
        raise ValueError("工程名称必须以英文字母或下划线开头（例如 my_dpck_app）")
    allowed = set("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")
    if any(ch not in allowed for ch in cleaned):
        raise ValueError("工程名称只能包含英文字母、数字、下划线(_)和短横线(-)，不要包含中文或空格")
    return cleaned


def render_ccs_projectspec(
    project_name: str,
    cpu_sources: Iterable[str],
    cla_sources: Iterable[str],
    headers: Iterable[str],
    *,
    include_starter: bool,
    enable_cla: bool,
) -> str:
    """Generate a 100% self-contained TI CCS 12.x .projectspec (action=copy)."""
    cla_flag = "--cla_support=cla1 " if enable_cla else ""
    include_flags = "-I${PROJECT_ROOT}/src -I${PROJECT_ROOT}/dpck/include" if include_starter else "-I${PROJECT_ROOT}/dpck/include"
    common_flags = (
        "-v28 -ml -mt --abi=eabi --c99 --fp_mode=strict "
        f"{cla_flag}--float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2 "
        "--gen_func_subsections=on --define=CPU1 "
        "--diag_warning=225 --display_error_number "
        f"{include_flags}"
    )
    linker_flags = "--rom_model --entry_point=_c_int00 --stack_size=0x300 --warn_sections"

    lines = [
        "<projectSpec>",
        "  <project",
        f'        name="{project_name}"',
        '        device="TMS320F28377S"',
        '        outputFormat="ELF"',
        '        launchWizard="False"',
        '        linkerCommandFile=""',
        "        >",
        f'    <configuration name="CPU1_RAM_Debug" compilerBuildOptions="--opt_level=off -g {common_flags}" linkerBuildOptions="{linker_flags}" />',
        f'    <configuration name="CPU1_RAM_Release" compilerBuildOptions="--opt_level=3 --opt_for_speed=4 {common_flags}" linkerBuildOptions="{linker_flags}" />',
        "",
    ]

    if include_starter:
        lines.append('    <file action="copy" path="src/main.c" targetDirectory="src" />')
        if enable_cla:
            lines.append('    <file action="copy" path="src/dpck_cla_shared.h" targetDirectory="src" />')
            lines.append('    <file action="copy" path="src/dpck_cla_tasks.cla" targetDirectory="src" />')

    lines.extend([
        '    <file action="copy" path=".settings/org.eclipse.core.resources.prefs" targetDirectory=".settings" />',
        '    <file action="copy" path="cmd/dpck_f28377s_ram.cmd" targetDirectory="cmd" />',
        '    <file action="copy" path="targetConfigs/TMS320F28377S.ccxml" targetDirectory="targetConfigs" />',
        '    <file action="copy" path="dpck/include/L0/core/dpc_autoconf.h" targetDirectory="dpck/include/L0/core" />',
    ])

    for rel in headers:
        parent = Path(rel).parent.as_posix()
        tdir = "dpck/include" if parent == "." else f"dpck/include/{parent}"
        lines.append(f'    <file action="copy" path="dpck/include/{rel}" targetDirectory="{tdir}" />')

    for rel in list(cpu_sources) + list(cla_sources):
        parent = Path(rel).parent.as_posix()
        lines.append(f'    <file action="copy" path="dpck/{rel}" targetDirectory="dpck/{parent}" />')

    lines.extend([
        "  </project>",
        "</projectSpec>",
        "",
    ])
    return "\n".join(lines)


def render_ccs_main_c(project_name: str, summary: ConfigSummary) -> str:
    """Render a zero-warning, zero-SDK starter main.c for TI F28377S CCS projects."""
    cla_include = '#include "dpck_cla_shared.h"\n' if summary.enable_cla else ""
    cla_globals = ""
    if summary.enable_cla:
        cla_globals = (
            '\n#pragma DATA_SECTION(g_cpu_to_cla, "CpuToCla1MsgRAM")\n'
            "volatile dpck_cpu_to_cla_t g_cpu_to_cla;\n\n"
            '#pragma DATA_SECTION(g_cla_to_cpu, "Cla1ToCpuMsgRAM")\n'
            "volatile dpck_cla_to_cpu_t g_cla_to_cpu;\n"
        )
    cla_init_call = "    g_cpu_to_cla.sequence = 1u;\n" if summary.enable_cla else ""

    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief {project_name} - 由 DPCK Studio 自动生成的 TI F28377S 最小可运行工程模板。
 *  @details 配置哈希：{summary.config_hash[:12]}，数学后端：{summary.trig_backend}。
 *           本模板零 C2000Ware 依赖，导入 CCS 12.x 即可直接编译链接。
 *           接入真实板卡时，请在 [BSP HOOK] 处连接 ADC / ePWM / TripZone 硬件保护。
 */
#include "dpck.h"
{cla_include}
#include <stdint.h>
{cla_globals}
volatile uint32_t  g_dpck_version    = 0u;
volatile uint32_t  g_dpck_ready      = 0u;
volatile dpc_f32_t g_dpck_sample_out = 0.0f;

/* 上电关闭 TMS320F28377S 默认开启的硬件看门狗，无需外部头文件。 */
static void bsp_disable_watchdog(void)
{{
#ifdef __TMS320C28XX__
    volatile uint16_t *const wdcr = (volatile uint16_t *)0x007029u;
    __eallow();
    *wdcr = 0x0068u;
    __edis();
#endif
}}

int main(void)
{{
    bsp_disable_watchdog();
    g_dpck_version = dpc_version_get();
    (void)dpc_config_hash();
{cla_init_call}
#if DPC_CFG_MOD_PI
    /* 示例：初始化并试跑一次并联 PI（按实际需求替换为您的控制环路） */
    static dpc_pi_f32_t    s_pi;
    const dpc_pi_cfg_f32_t pi_cfg = {{0.5f, 200.0f, 1.0e-4f, -1.0f, 1.0f}};
    if (dpc_pi_init_f32(&s_pi, &pi_cfg) == DPC_OK)
    {{
        g_dpck_sample_out = dpc_pi_run_f32(&s_pi, 0.25f);
        g_dpck_ready      = 1u;
    }}
#else
    g_dpck_ready = 1u;
#endif

    /* [BSP HOOK] 在此处配置系统时钟、ADC 采样、ePWM 与硬件 TripZone 中断 */
    for (;;)
    {{
    }}
}}
"""


def render_ccs_cla_shared_h(summary: ConfigSummary) -> str:
    """Render CPU1 <-> CLA1 shared mailbox header adapted to enabled CLA modules."""
    has_pi = bool(summary.values.get("CLA_MOD_PI"))
    has_foc = bool(summary.values.get("CLA_MOD_FOC_CURRENT"))
    includes = ['#include "L0/core/dpc_types.h"']
    if has_pi:
        includes.append('#include "L2/ctrl/controller/dpc_pi_f32.h"')
    if has_foc:
        includes.append('#include "L3/app/motor/foc/dpc_foc_current_f32.h"')

    in_fields = [
        "    uint32_t  command;",
        "    uint32_t  sequence;",
    ]
    out_fields = [
        "    uint32_t  sequence;",
    ]
    if has_pi:
        in_fields.extend([
            "    dpc_f32_t    pi_error;",
            "    dpc_pi_f32_t pi_init;",
        ])
        out_fields.append("    dpc_f32_t    pi_out;")
    if has_foc:
        in_fields.extend([
            "    dpc_foc_current_f32_t    foc_init;",
            "    dpc_foc_current_in_f32_t foc_in;",
        ])
        out_fields.append("    dpc_foc_current_out_f32_t foc_out;")

    inc_block = "\n".join(includes)
    in_block = "\n".join(in_fields)
    out_block = "\n".join(out_fields)

    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_cla_shared.h
 *  @brief TMS320F28377S CPU1 与 CLA1 共享消息 RAM 接口（由 DPCK Studio 生成）。
 */
#ifndef DPCK_CLA_SHARED_H
#define DPCK_CLA_SHARED_H

{inc_block}

#ifdef __cplusplus
extern "C" {{
#endif

#define DPCK_CLA_CMD_NOP      0u
#define DPCK_CLA_CMD_LOAD_PI  1u
#define DPCK_CLA_CMD_RUN_PI   2u
#define DPCK_CLA_CMD_LOAD_FOC 3u
#define DPCK_CLA_CMD_RUN_FOC  4u

typedef struct
{{
{in_block}
}} dpck_cpu_to_cla_t;

typedef struct
{{
{out_block}
}} dpck_cla_to_cpu_t;

extern volatile dpck_cpu_to_cla_t g_cpu_to_cla;
extern volatile dpck_cla_to_cpu_t g_cla_to_cpu;

#if defined(__TMS320C28XX_CLA__)
__interrupt void Cla1Task1(void);
#endif

#ifdef __cplusplus
}}
#endif
#endif
"""


def render_ccs_cla_tasks_cla(summary: ConfigSummary) -> str:
    """Render CLA1 task file adapted strictly to enabled CLA modules."""
    has_pi = bool(summary.values.get("CLA_MOD_PI"))
    has_foc = bool(summary.values.get("CLA_MOD_FOC_CURRENT"))

    includes = ['#include "dpck_cla_shared.h"']
    if has_pi:
        includes.append('#include "L2/ctrl/controller/dpc_cla_pi_f32.h"')
    if has_foc:
        includes.append('#include "L3/app/motor/foc/dpc_cla_foc_current_f32.h"')

    statics: list[str] = []
    if has_pi:
        statics.append('#pragma DATA_SECTION(s_cla_pi, "Cla1Data")\nstatic dpc_pi_f32_t s_cla_pi;')
    if has_foc:
        statics.append('#pragma DATA_SECTION(s_cla_foc, "Cla1Data")\nstatic dpc_foc_current_f32_t s_cla_foc;')

    helper = ""
    if has_pi or has_foc:
        helper = """
static void cla_copy_pi(dpc_pi_f32_t *dst, const volatile dpc_pi_f32_t *src)
{
    dst->kp           = src->kp;
    dst->ki_ts        = src->ki_ts;
    dst->out_min      = src->out_min;
    dst->out_max      = src->out_max;
    dst->integ        = src->integ;
    dst->out          = src->out;
    dst->is_saturated = src->is_saturated;
}
"""

    branches: list[str] = []
    if has_pi:
        branches.append(
            """    if (cmd == DPCK_CLA_CMD_LOAD_PI)
    {
        cla_copy_pi(&s_cla_pi, &g_cpu_to_cla.pi_init);
    }
    else if (cmd == DPCK_CLA_CMD_RUN_PI)
    {
        g_cla_to_cpu.pi_out = dpc_cla_pi_run_f32(&s_cla_pi, g_cpu_to_cla.pi_error);
    }"""
        )
    if has_foc:
        prefix = "    else if" if branches else "    if"
        branches.append(
            f"""{prefix} (cmd == DPCK_CLA_CMD_LOAD_FOC)
    {{
        cla_copy_pi(&s_cla_foc.d, &g_cpu_to_cla.foc_init.d);
        cla_copy_pi(&s_cla_foc.q, &g_cpu_to_cla.foc_init.q);
        s_cla_foc.ld                = g_cpu_to_cla.foc_init.ld;
        s_cla_foc.lq                = g_cpu_to_cla.foc_init.lq;
        s_cla_foc.flux              = g_cpu_to_cla.foc_init.flux;
        s_cla_foc.guard             = g_cpu_to_cla.foc_init.guard;
        s_cla_foc.radius_ratio      = g_cpu_to_cla.foc_init.radius_ratio;
        s_cla_foc.deadtime.amount   = g_cpu_to_cla.foc_init.deadtime.amount;
        s_cla_foc.deadtime.inv_band = g_cpu_to_cla.foc_init.deadtime.inv_band;
    }}
    else if (cmd == DPCK_CLA_CMD_RUN_FOC)
    {{
        dpc_foc_current_in_f32_t  in;
        dpc_foc_current_out_f32_t out;
        in.i.a     = g_cpu_to_cla.foc_in.i.a;
        in.i.b     = g_cpu_to_cla.foc_in.i.b;
        in.i.c     = g_cpu_to_cla.foc_in.i.c;
        in.ref.d   = g_cpu_to_cla.foc_in.ref.d;
        in.ref.q   = g_cpu_to_cla.foc_in.ref.q;
        in.theta_e = g_cpu_to_cla.foc_in.theta_e;
        in.omega_e = g_cpu_to_cla.foc_in.omega_e;
        in.vdc     = g_cpu_to_cla.foc_in.vdc;
        in.inv_vdc = g_cpu_to_cla.foc_in.inv_vdc;

        dpc_cla_foc_current_run_f32(&s_cla_foc, &in, &out);

        g_cla_to_cpu.foc_out.duty.a    = out.duty.a;
        g_cla_to_cpu.foc_out.duty.b    = out.duty.b;
        g_cla_to_cpu.foc_out.duty.c    = out.duty.c;
        g_cla_to_cpu.foc_out.current.d = out.current.d;
        g_cla_to_cpu.foc_out.current.q = out.current.q;
        g_cla_to_cpu.foc_out.voltage.d = out.voltage.d;
        g_cla_to_cpu.foc_out.voltage.q = out.voltage.q;
        g_cla_to_cpu.foc_out.saturated = out.saturated;
    }}"""
        )

    if branches:
        body = "    const uint32_t cmd = g_cpu_to_cla.command;\n" + "\n".join(branches)
    else:
        body = "    (void)g_cpu_to_cla.command;"

    inc_block = "\n".join(includes)
    static_block = ("\n\n" + "\n\n".join(statics)) if statics else ""

    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_cla_tasks.cla
 *  @brief TI F28377S CLA1 实时任务骨架（由 DPCK Studio 生成）。
 */
{inc_block}{static_block}
{helper}
#pragma CODE_SECTION(Cla1Task1, "Cla1Prog")
__interrupt void Cla1Task1(void)
{{
    __msetflg(0x0080u, 0x0080u);
{body}
    g_cla_to_cpu.sequence = g_cpu_to_cla.sequence;
}}
"""


def render_vitis_main_c(project_name: str, summary: ConfigSummary) -> str:
    """Render a clean Zynq-7000 Vitis standalone starter main.c."""
    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief {project_name} - 由 DPCK Studio 自动生成的 Zynq-7000 ({summary.zynq_core or "CPU0"}) Vitis 裸机工程模板。
 *  @details 配置哈希：{summary.config_hash[:12]}，数学后端：{summary.trig_backend}。
 *           接入真实 XADC / PL PWM 时，请在 [BSP HOOK] 处连接硬件采样与保护联锁。
 */
#include "xil_printf.h"
#include "dpck.h"

#include <stdint.h>

int main(void)
{{
    const uint32_t ver = dpc_version_get();
    xil_printf("\\r\\n=== {project_name} (DPCK 0x%08X) ===\\r\\n", (unsigned int)ver);
    xil_printf("Config SHA256: %s\\r\\n", dpc_config_hash());

#if DPC_CFG_MOD_PI
    static dpc_pi_f32_t    s_pi;
    const dpc_pi_cfg_f32_t pi_cfg = {{0.5f, 200.0f, 5.0e-5f, -1.0f, 1.0f}};
    if (dpc_pi_init_f32(&s_pi, &pi_cfg) == DPC_OK)
    {{
        const dpc_f32_t u = dpc_pi_run_f32(&s_pi, 0.25f);
        const int       mv = (int)(u * 1000.0f);
        xil_printf("DPCK PI self-test output: %d mU\\r\\n", mv);
    }}
#endif

    /* [BSP HOOK] 在此处初始化 XScuTimer / XScuGic 定时中断，并在主循环或快环执行 DPCK 算法 */
    xil_printf("DPCK ready. Entering idle loop.\\r\\n");
    for (;;)
    {{
    }}
}}
"""


def render_vitis_tcl(
    project_name: str,
    zynq_core: str,
    *,
    auto_build: bool,
) -> str:
    """Generate a parameterized Vitis 2021.1+ XSCT Tcl workspace creation script."""
    proc_name = "ps7_cortexa9_1" if zynq_core == "CPU1" else "ps7_cortexa9_0"
    plat_name = f"{project_name}_plat"
    build_block = ""
    if auto_build:
        build_block = f"""
puts "Building Vitis system & application: ${{app_name}}_system ..."
app build -name $app_name
catch {{ sysproj build -name "${{app_name}}_system" }}

set elf_path "${{ws_dir}}/${{app_name}}/Debug/${{app_name}}.elf"
if {{ ![file exists $elf_path] }} {{
    puts "ERROR: Expected ELF not produced: $elf_path"
    exit 1
}}
puts "SUCCESS: Built Vitis ELF -> $elf_path"
"""
    else:
        build_block = """
puts "SUCCESS: Vitis workspace and project created (auto-build skipped)."
"""

    return f"""# SPDX-License-Identifier: Apache-2.0
# 由 DPCK Studio 生成的 Xilinx Vitis XSCT 建工脚本
# 用法: xsct create_vitis_workspace.tcl <workspace_dir> <xsa_file> <app_src_dir>

if {{ $argc < 3 }} {{
    puts "Usage: xsct create_vitis_workspace.tcl <workspace_dir> <xsa_file> <app_src_dir>"
    exit 1
}}

set ws_dir      [file normalize [lindex $argv 0]]
set xsa_file    [file normalize [lindex $argv 1]]
set app_src_dir [file normalize [lindex $argv 2]]

set plat_name "{plat_name}"
set app_name  "{project_name}"
set proc_name "{proc_name}"

puts "=== DPCK Studio Vitis Builder ==="
puts "Workspace : $ws_dir"
puts "XSA       : $xsa_file"
puts "Processor : $proc_name"
puts "App Name  : $app_name"
puts "App Src   : $app_src_dir"

file mkdir $ws_dir
setws $ws_dir

# Do NOT pass -out when workspace is set; XSCT docs state -out prevents platform usage in Vitis IDE.
platform create -name $plat_name -hw $xsa_file -proc $proc_name -os standalone
platform active $plat_name
platform generate

app create -name $app_name -platform $plat_name -domain standalone_domain -template {{Empty Application(C)}}
importsources -name $app_name -path $app_src_dir

app config -name $app_name build-config debug
app config -name $app_name -add include-path {{${{workspace_loc:/${{ProjName}}/src/dpck/include}}}}
app config -name $app_name -add compiler-misc "-std=c99 -Wall"
app config -name $app_name -add libraries "m"

app config -name $app_name build-config release
app config -name $app_name -add include-path {{${{workspace_loc:/${{ProjName}}/src/dpck/include}}}}
app config -name $app_name -add compiler-misc "-std=c99 -O2 -Wall"
app config -name $app_name -add libraries "m"

app config -name $app_name build-config debug

# Configure UTF-8 text file encoding for Vitis workspace and application project
# without altering any source file bytes.
set ws_prefs_dir "${{ws_dir}}/.metadata/.plugins/org.eclipse.core.runtime/.settings"
file mkdir $ws_prefs_dir
set fp [open "${{ws_prefs_dir}}/org.eclipse.core.resources.prefs" "w"]
puts $fp "eclipse.preferences.version=1"
puts $fp "encoding=UTF-8"
close $fp

set app_prefs_dir "${{ws_dir}}/${{app_name}}/.settings"
file mkdir $app_prefs_dir
set fp [open "${{app_prefs_dir}}/org.eclipse.core.resources.prefs" "w"]
puts $fp "eclipse.preferences.version=1"
puts $fp "encoding/<project>=UTF-8"
close $fp
{build_block}"""


def render_open_vitis_bat(vitis_exe: Path | None) -> str:
    """Double-click launcher placed inside a generated Vitis workspace root (pure ASCII)."""
    explicit = f'set "VITIS_CMD={vitis_exe}"\n' if vitis_exe else 'set "VITIS_CMD="\n'
    return (
        "@echo off\n"
        "setlocal\n"
        + explicit
        + 'if not exist "%VITIS_CMD%" (\n'
        '    for %%P in (\n'
        '        "D:\\Xilinx\\Vitis\\2021.1\\bin\\vitis.bat"\n'
        '        "C:\\Xilinx\\Vitis\\2021.1\\bin\\vitis.bat"\n'
        '        "D:\\Xilinx\\Vitis\\2022.2\\bin\\vitis.bat"\n'
        '        "C:\\Xilinx\\Vitis\\2022.2\\bin\\vitis.bat"\n'
        '        "D:\\Xilinx\\Vitis\\2023.2\\bin\\vitis.bat"\n'
        '        "C:\\Xilinx\\Vitis\\2023.2\\bin\\vitis.bat"\n'
        "    ) do (\n"
        '        if exist %%~P set "VITIS_CMD=%%~P"\n'
        "    )\n"
        ")\n"
        'if not exist "%VITIS_CMD%" (\n'
        '    for /f "delims=" %%I in (\'where vitis.bat 2^>nul\') do set "VITIS_CMD=%%I"\n'
        ")\n"
        'if not exist "%VITIS_CMD%" (\n'
        "    echo [ERROR] vitis.bat not found. Please open Vitis IDE manually and Switch Workspace to:\n"
        "    echo         %~dp0\n"
        "    pause\n"
        "    exit /b 1\n"
        ")\n"
        'set "WS_DIR=%~dp0"\n'
        'if "%WS_DIR:~-1%"=="\\" set "WS_DIR=%WS_DIR:~0,-1%"\n'
        'echo Launching Vitis IDE for workspace: %WS_DIR%\n'
        'start "" /min cmd /c call "%VITIS_CMD%" -workspace "%WS_DIR%"\n'
        "exit /b 0\n"
    )


def render_vitis_portable_bat(project_name: str) -> str:
    """Double-click helper batch script for portable Vitis source packages (pure ASCII for cmd.exe safety)."""
    return f"""@echo off
setlocal
echo ======================================================
echo   DPCK Studio - Vitis Workspace Builder ({project_name})
echo ======================================================
echo.
set /p XSA_FILE=Drag and drop your .xsa file here, then press Enter: 
set "XSA_FILE=%XSA_FILE:"=%"
if not exist "%XSA_FILE%" (
    echo [ERROR] XSA file not found: %XSA_FILE%
    pause
    exit /b 1
)

set "XSCT_CMD="
for %%P in (
    "D:\\Xilinx\\Vitis\\2021.1\\bin\\xsct.bat"
    "C:\\Xilinx\\Vitis\\2021.1\\bin\\xsct.bat"
    "D:\\Xilinx\\Vitis\\2022.2\\bin\\xsct.bat"
    "C:\\Xilinx\\Vitis\\2022.2\\bin\\xsct.bat"
    "D:\\Xilinx\\Vitis\\2023.2\\bin\\xsct.bat"
    "C:\\Xilinx\\Vitis\\2023.2\\bin\\xsct.bat"
) do (
    if exist %%~P set "XSCT_CMD=%%~P"
)
if "%XSCT_CMD%"=="" (
    for /f "delims=" %%I in ('where xsct.bat 2^>nul') do set "XSCT_CMD=%%I"
)
if "%XSCT_CMD%"=="" (
    set /p XSCT_CMD=xsct.bat not found automatically. Enter full path to xsct.bat: 
)
set "XSCT_CMD=%XSCT_CMD:"=%"

set "WS_DIR=%~dp0vitis_workspace"
echo.
echo Generating Vitis workspace in: %WS_DIR%
call "%XSCT_CMD%" "%~dp0create_vitis_workspace.tcl" "%WS_DIR%" "%XSA_FILE%" "%~dp0src"
if errorlevel 1 (
    echo.
    echo [ERROR] Vitis workspace generation failed. Check the log above.
    pause
    exit /b 1
)
echo.
echo [SUCCESS] Open Vitis -^> File -^> Switch Workspace and select:
echo           %WS_DIR%
pause
"""


def cortex_m_compiler_flags(cortex_m_core: str) -> tuple[str, str, str]:
    """Return (gcc_flags, cmake_proc, human_desc) for the selected Cortex-M core."""
    if cortex_m_core == "M7F_DP":
        return (
            "-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard",
            "armv7e-m",
            "STM32H7 (Cortex-M7F, FPv5-D16 双精度 FPU)",
        )
    if cortex_m_core == "M7F_SP":
        return (
            "-mcpu=cortex-m7 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard",
            "armv7e-m",
            "STM32F7 (Cortex-M7F, FPv5-SP 单精度 FPU)",
        )
    return (
        "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard",
        "armv7e-m",
        "STM32G4 / STM32F4 (Cortex-M4F, FPv4-SP 单精度 FPU)",
    )


def render_stm32_toolchain_cmake(cortex_m_core: str) -> str:
    """Generate a self-contained arm-none-eabi-gcc CMake toolchain file for Cortex-M."""
    flags, proc, desc = cortex_m_compiler_flags(cortex_m_core)
    return f"""# SPDX-License-Identifier: Apache-2.0
# DPCK Studio ARM Cortex-M Toolchain: {desc}
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR {proc})
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES DPC_ARM_GCC)

set(DPC_ARM_GCC "" CACHE FILEPATH "arm-none-eabi-gcc binary")
if(NOT DPC_ARM_GCC)
    find_program(DPC_ARM_GCC_FROM_PATH arm-none-eabi-gcc REQUIRED)
    set(DPC_ARM_GCC "${{DPC_ARM_GCC_FROM_PATH}}" CACHE FILEPATH "arm-none-eabi-gcc binary" FORCE)
endif()

set(CMAKE_C_COMPILER "${{DPC_ARM_GCC}}")
set(CMAKE_ASM_COMPILER "${{DPC_ARM_GCC}}")
set(DPC_MCU_FLAGS "{flags}")
set(CMAKE_C_FLAGS_INIT "${{DPC_MCU_FLAGS}}")
set(CMAKE_ASM_FLAGS_INIT "${{DPC_MCU_FLAGS}}")
"""


def render_stm32_sources_cmake(cpu_sources: Iterable[str]) -> str:
    """Generate a drop-in dpck_sources.cmake helper for STM32CubeMX CMake projects."""
    src_lines = "\n".join(f'    "${{CMAKE_CURRENT_LIST_DIR}}/{src}"' for src in cpu_sources)
    return f"""# SPDX-License-Identifier: Apache-2.0
# 在 STM32CubeMX 生成的 CMakeLists.txt 中直接 include() 本文件即可接入 DPCK：
#   include(dpck/dpck_sources.cmake)
#   target_sources(${{CMAKE_PROJECT_NAME}} PRIVATE ${{DPCK_SOURCES}})
#   target_include_directories(${{CMAKE_PROJECT_NAME}} PRIVATE ${{DPCK_INCLUDE_DIRS}})
set(DPCK_INCLUDE_DIRS "${{CMAKE_CURRENT_LIST_DIR}}/include")
set(DPCK_SOURCES
{src_lines}
)
"""


DPCK_MANAGED_SOURCES_BEGIN = "# >>> DPCK_MANAGED_SOURCES_BEGIN (由 DPCK Studio 自动维护，无损更新时将自动刷新此区块)"
DPCK_MANAGED_SOURCES_END = "# <<< DPCK_MANAGED_SOURCES_END"


def render_cmake_managed_sources_block(cpu_sources: Iterable[str]) -> str:
    """Render the managed DPCK_SOURCES block embedded in generated CMakeLists.txt."""
    src_lines = "\n".join(f'    "dpck/{src}"' for src in cpu_sources)
    return f"{DPCK_MANAGED_SOURCES_BEGIN}\nset(DPCK_SOURCES\n{src_lines}\n)\n{DPCK_MANAGED_SOURCES_END}"


def render_stm32_cmakelists(
    project_name: str,
    cpu_sources: Iterable[str],
    cortex_m_core: str,
    *,
    include_starter: bool,
) -> str:
    """Generate a standalone & embeddable CMakeLists.txt for STM32 / ARM Cortex-M."""
    flags, _, desc = cortex_m_compiler_flags(cortex_m_core)
    managed_block = render_cmake_managed_sources_block(cpu_sources)
    starter_block = ""
    if include_starter:
        starter_block = f"""
add_library({project_name}_app STATIC src/dpck_stm32_app.c)
target_include_directories({project_name}_app PUBLIC "${{CMAKE_CURRENT_SOURCE_DIR}}/src")
target_link_libraries({project_name}_app PUBLIC dpck)
set_target_properties({project_name}_app PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options({project_name}_app PRIVATE -Wall -Wextra -fno-math-errno -ffp-contract=off)
"""

    return f"""# SPDX-License-Identifier: Apache-2.0
# 由 DPCK Studio 自动生成的 ARM Cortex-M / STM32 工程（{desc}）
# 支持：1) 独立构建 libdpck.a；2) 直接 add_subdirectory() 接入 STM32CubeMX / VS Code CMake 工程
cmake_minimum_required(VERSION 3.20)
project({project_name} C)

{managed_block}

add_library(dpck STATIC ${{DPCK_SOURCES}})
add_library(dpck::dpck ALIAS dpck)
target_include_directories(dpck PUBLIC "${{CMAKE_CURRENT_SOURCE_DIR}}/dpck/include")
set_target_properties(dpck PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)

# 若作为顶层独立工程构建且未显式指定工具链，自动追加目标 MCU 硬浮点选项
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(dpck PRIVATE
        -Wall
        -Wextra
        -fno-common
        -fno-math-errno
        -ffp-contract=off
        -ffunction-sections
        -fdata-sections
    )
    target_link_libraries(dpck PUBLIC m)
endif()
# 参考 MCU 架构标志：{flags}
{starter_block}"""


def render_stm32_app_h(project_name: str, summary: ConfigSummary) -> str:
    """Render a HAL-agnostic starter header for STM32 CubeIDE / CubeMX / Keil / IAR."""
    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_stm32_app.h
 *  @brief {project_name} - 由 DPCK Studio 自动生成的 STM32 / ARM Cortex-M 算法接入封装。
 *  @details 目标：{summary.platform_label}，配置哈希：{summary.config_hash[:12]}。
 *           本文件不依赖任何 STM32 HAL 头文件，可直接集成到 CubeIDE / CubeMX / Keil / IAR 工程。
 */
#ifndef DPCK_STM32_APP_H
#define DPCK_STM32_APP_H

#include "dpck.h"

#ifdef __cplusplus
extern "C" {{
#endif

/** @brief 初始化 DPCK 控制算法（在 main() 外设启动前调用）。 */
dpc_status_t dpck_stm32_init(void);

/** @brief 快速中断步进入口（放入 HRTIM / TIM1 / ADC 注入采样 ISR 中调用）。 */
DPC_RAMFUNC dpc_f32_t dpck_stm32_fast_isr_step(dpc_f32_t ref, dpc_f32_t fbk);

#ifdef __cplusplus
}}
#endif
#endif
"""


def render_stm32_app_c(project_name: str, summary: ConfigSummary) -> str:
    """Render a zero-warning, HAL-agnostic starter C wrapper for STM32 / Cortex-M."""
    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_stm32_app.c
 *  @brief {project_name} - STM32 / ARM Cortex-M ({summary.cortex_m_core or "M4F"}) 控制环接入模板。
 *  @details
 *    推荐接入方式：
 *      1. 在 CubeMX 生成的 main.c USER CODE BEGIN 2 区域调用 dpck_stm32_init()；
 *      2. 在 HAL_ADCEx_InjectedConvCpltCallback() 或 TIM1/HRTIM 中断中调用 dpck_stm32_fast_isr_step()；
 *      3. 开启 DPC_RAMFUNC 时，STM32CubeIDE 默认链接脚本会自动将 .RamFunc 段搬运至 RAM/CCMRAM/ITCM 加速；
 *      4. 若需实测精确 CPU 周期，可启用 ARM CoreSight DWT->CYCCNT 计数器。
 */
#include "dpck_stm32_app.h"

static volatile uint32_t  s_dpck_version = 0u;
static volatile dpc_f32_t s_dpck_last_u  = 0.0f;
#if DPC_CFG_MOD_PI
static dpc_pi_f32_t       s_dpck_pi;
#endif

dpc_status_t dpck_stm32_init(void)
{{
    s_dpck_version = dpc_version_get();
    (void)dpc_config_hash();
    if (s_dpck_version == 0u)
    {{
        return DPC_ERR_STATE;
    }}

#if DPC_CFG_MOD_PI
    const dpc_pi_cfg_f32_t pi_cfg = {{0.5f, 200.0f, 5.0e-5f, -1.0f, 1.0f}};
    return dpc_pi_init_f32(&s_dpck_pi, &pi_cfg);
#else
    return DPC_OK;
#endif
}}

DPC_RAMFUNC dpc_f32_t dpck_stm32_fast_isr_step(dpc_f32_t ref, dpc_f32_t fbk)
{{
#if DPC_CFG_MOD_PI
    const dpc_f32_t err = ref - fbk;
    const dpc_f32_t u   = dpc_pi_run_f32(&s_dpck_pi, err);
#else
    const dpc_f32_t u = ref - fbk;
#endif
    s_dpck_last_u = u;
    return u;
}}
"""


def render_stm32_keil_iar_guide(project_name: str, summary: ConfigSummary) -> str:
    """Generate exact source/include/flag checklist for Keil MDK-ARM (AC6) and IAR EWARM."""
    flags, _, desc = cortex_m_compiler_flags(summary.cortex_m_core)
    src_block = "\n".join(f"  dpck/{s}" for s in summary.cpu_sources)
    return (
        f"================================================================\n"
        f"  DPCK Keil MDK-ARM (AC6) / IAR EWARM 集成清单 ({project_name})\n"
        f"================================================================\n"
        f"目标内核：{desc}\n"
        f"GCC 参考标志：{flags}\n\n"
        f"[1] Include Paths (头文件搜索路径)\n"
        f"  dpck/include\n"
        f"  src  (如使用 dpck_stm32_app.h)\n\n"
        f"[2] 编译器关键选项\n"
        f"  • 语言标准：C99 (--c99 / -std=c99)\n"
        f"  • 硬件浮点：务必启用 Hard-Float ABI（Keil: Use Single/Double Precision FPU；IAR: VFPv4/VFPv5）\n"
        f"  • 字符编码：UTF-8\n"
        f"  • 推荐优化：-O2 或 -O3，关闭 errno（-fno-math-errno）\n\n"
        f"[3] 需要加入编译组的源文件列表（共 {len(summary.cpu_sources)} 个）\n"
        f"{src_block}\n"
    )


def render_stm32_build_bat(project_name: str, arm_gcc: Path | None) -> str:
    """Double-click batch script to cross-compile libdpck.a with arm-none-eabi-gcc (pure ASCII)."""
    explicit = f'set "ARM_GCC={arm_gcc}"\n' if arm_gcc else 'set "ARM_GCC="\n'
    return (
        "@echo off\n"
        "setlocal\n"
        f"echo ======================================================\n"
        f"echo   DPCK Studio - ARM Cortex-M Library Builder ({project_name})\n"
        f"echo ======================================================\n"
        + explicit
        + 'if not exist "%ARM_GCC%" (\n'
        '    for /f "delims=" %%I in (\'where arm-none-eabi-gcc.exe 2^>nul\') do set "ARM_GCC=%%I"\n'
        ")\n"
        'if not exist "%ARM_GCC%" (\n'
        "    echo [ERROR] arm-none-eabi-gcc.exe not found in PATH.\n"
        "    echo Please install Arm GNU Toolchain or STM32CubeIDE and retry.\n"
        "    pause\n"
        "    exit /b 1\n"
        ")\n"
        'set "GEN_ARG="\n'
        "where ninja >nul 2>&1 && set \"GEN_ARG=-G Ninja\"\n"
        'if "%GEN_ARG%"=="" where mingw32-make >nul 2>&1 && set "GEN_ARG=-G \\"MinGW Makefiles\\""\n'
        'cmake -S "%~dp0." -B "%~dp0build" %GEN_ARG% -DCMAKE_BUILD_TYPE=Release '
        '-DCMAKE_TOOLCHAIN_FILE="%~dp0cmake/arm-cortex-m.cmake" -DDPC_ARM_GCC="%ARM_GCC%"\n'
        "if errorlevel 1 (\n"
        "    echo [ERROR] CMake configure failed.\n"
        "    pause\n"
        "    exit /b 1\n"
        ")\n"
        'cmake --build "%~dp0build"\n'
        "if errorlevel 1 (\n"
        "    echo [ERROR] Build failed.\n"
        "    pause\n"
        "    exit /b 1\n"
        ")\n"
        "echo.\n"
        'echo [SUCCESS] Built static library under: %~dp0build\n'
        "pause\n"
    )


def render_host_cmakelists(
    project_name: str,
    cpu_sources: Iterable[str],
    *,
    include_starter: bool,
) -> str:
    """Generate a standalone CMakeLists.txt with zero external repo path dependencies."""
    managed_block = render_cmake_managed_sources_block(cpu_sources)
    app_block = ""
    if include_starter:
        app_block = f"""
add_executable({project_name} src/main.c)
target_include_directories({project_name} PRIVATE "${{CMAKE_CURRENT_SOURCE_DIR}}/src")
target_link_libraries({project_name} PRIVATE dpck)
set_target_properties({project_name} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
"""

    return f"""# SPDX-License-Identifier: Apache-2.0
# 由 DPCK Studio 自动生成的独立 CMake 工程（零外部路径依赖）
cmake_minimum_required(VERSION 3.20)
project({project_name} C)

{managed_block}

add_library(dpck STATIC ${{DPCK_SOURCES}})
target_include_directories(dpck PUBLIC "${{CMAKE_CURRENT_SOURCE_DIR}}/dpck/include")
set_target_properties(dpck PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
if(NOT MSVC)
    target_link_libraries(dpck PUBLIC m)
    target_compile_options(dpck PRIVATE -Wall -Wextra)
endif()
{app_block}"""


def render_host_main_c(project_name: str, summary: ConfigSummary) -> str:
    """Render a minimal runnable Host C99 starter program."""
    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief {project_name} - 由 DPCK Studio 自动生成的 PC 主机 C99 仿真模板。
 *  @details 配置哈希：{summary.config_hash[:12]}，数学后端：{summary.trig_backend}。
 */
#include "dpck.h"

#include <stdio.h>

int main(void)
{{
    const uint32_t ver = dpc_version_get();
    printf("=== {project_name} (DPCK 0x%08X) ===\\n", (unsigned int)ver);
    printf("Config SHA256: %s\\n", dpc_config_hash());

#if DPC_CFG_MOD_PI
    dpc_pi_f32_t           pi;
    const dpc_pi_cfg_f32_t pi_cfg = {{0.5f, 200.0f, 1.0e-4f, -1.0f, 1.0f}};
    if (dpc_pi_init_f32(&pi, &pi_cfg) == DPC_OK)
    {{
        const dpc_f32_t out = dpc_pi_run_f32(&pi, 0.25f);
        printf("PI self-test output: %.6f\\n", (double)out);
    }}
#endif

    return 0;
}}
"""


def render_open_guide_zh(
    export_kind: str,
    project_name: str,
    summary: ConfigSummary,
    output_dir: Path,
    extra_notes: str = "",
    example_label: str = "",
) -> str:
    """Generate a foolproof Chinese '如何打开本工程.txt' instruction file."""
    ex_row = f"工程示例：{example_label}\n" if example_label else ""
    header = (
        f"================================================================\n"
        f"  DPCK Studio 工程导入与使用指南\n"
        f"================================================================\n"
        f"工程名称：{project_name}\n"
        f"{ex_row}"
        f"目标平台：{summary.platform_label}\n"
        f"数学后端：{summary.trig_backend_label}\n"
        f"双精度 f64：{'已开启' if summary.enable_f64 else '关闭（仅 f32）'}\n"
        f"CLA1 加速：{'已开启' if summary.enable_cla else '关闭'}\n"
        f"配置哈希：{summary.config_hash}\n"
        f"已选模块：L1={summary.layer_counts.get('L1', 0)} 个 | "
        f"L2={summary.layer_counts.get('L2', 0)} 个 | "
        f"L3={summary.layer_counts.get('L3', 0)} 个 | "
        f"CLA={summary.layer_counts.get('CLA', 0)} 个\n"
        f"导出目录：{output_dir}\n"
        f"================================================================\n\n"
    )

    if export_kind == "ccs":
        body = (
            "【如何在 TI Code Composer Studio (CCS 12.x) 中打开】\n"
            "1. 打开 Code Composer Studio，进入任意工作空间；\n"
            "2. 点击顶部菜单：Project -> Import CCS Projects...；\n"
            f"3. 点击 Browse...，选择本文件夹：{output_dir}；\n"
            f"4. 在列表中勾选工程「{project_name}」，点击 Finish；\n"
            "   （本工程 100% 自包含 action=\"copy\"，零外部路径依赖，导入后可任意移动或删掉本导出包）\n"
            "5. 右键工程 -> Build Project，即可直接编译！\n\n"
            "【代码调用方式】\n"
            "• 在您的 .c 文件中直接 #include \"dpck.h\" 即可使用所有已勾选模块；\n"
            "• 链接脚本位于 cmd/dpck_f28377s_ram.cmd，目标配置位于 targetConfigs/TMS320F28377S.ccxml；\n"
            "• 接入真实硬件时，请务必配置 ePWM 死区与 TripZone 硬件过流/过压封波保护。\n"
        )
    elif export_kind == "vitis_ws":
        body = (
            "【方式一：一键直接打开 Vitis（最简单，推荐）】\n"
            f"1. 直接双击本目录下的「open_in_vitis.bat」；\n"
            f"2. Vitis IDE 会自动加载工作空间「{output_dir}」，左侧 Explorer 即可看到硬件平台「{project_name}_plat」与应用工程「{project_name}」。\n\n"
            "【方式二：在 Vitis 中手动切换工作空间】\n"
            "1. 启动 Xilinx Vitis IDE；\n"
            "2. 点击顶部菜单：File -> Switch Workspace -> Other...；\n"
            f"3. 务必选择外层工作空间根目录：{output_dir}\n"
            f"   （注意：不要点进里面的子目录 {project_name}，否则 Vitis 会打开空工作空间！）\n"
            "4. 点击 Launch，右键应用工程 -> Build Project 编译，或 Debug As -> Launch Hardware 下载运行！\n\n"
            "【代码调用方式】\n"
            "• 头文件搜索路径（src/dpck/include）、-std=c99 与数学库 -lm 均已自动配置好；\n"
            "• 在您的源文件中直接 #include \"dpck.h\" 即可调用全部已选算法模块。\n"
        )
    elif export_kind == "vitis_portable":
        body = (
            "【方式一：双击一键生成完整 Vitis 工作空间（推荐）】\n"
            "1. 确保本机已安装 Xilinx Vitis；\n"
            "2. 双击本目录下的「一键生成Vitis工程.bat」；\n"
            "3. 把您的 .xsa 硬件文件拖进黑框按回车，自动建好可直接打开的 Vitis Workspace！\n\n"
            "【方式二：手动拖入已有的 Vitis 应用工程】\n"
            "1. 将本目录下的 src/dpck 文件夹复制到您 Vitis 工程的 src/ 目录下；\n"
            "2. 右键 Vitis 应用工程 -> C/C++ Build Settings：\n"
            "   - Directories 中添加头文件目录：${workspace_loc:/${ProjName}/src/dpck/include}\n"
            "   - Miscellaneous 编译选项确认开启：-std=c99\n"
            "   - Libraries 中添加数学库：m\n"
            "3. 在代码中 #include \"dpck.h\" 即可使用。\n"
        )
    elif export_kind == "stm32_cmake":
        flags, _, desc = cortex_m_compiler_flags(summary.cortex_m_core)
        body = (
            f"【目标芯片与内核】{desc}\n"
            f"推荐编译选项：{flags}\n\n"
            "【方式一：集成到 STM32CubeIDE 工程（推荐，已预置 UTF-8 编码配置）】\n"
            "1. 将本目录下的 dpck/（以及可选的 src/dpck_stm32_app.c/.h）复制到您的 STM32CubeIDE 工程目录；\n"
            "2. 右键工程 -> Properties -> C/C++ Build -> Settings：\n"
            "   - MCU GCC Compiler -> Include paths 添加：../dpck/include（与 ../src）\n"
            "   - MCU Settings 确认 Floating-point unit 与 Floating-point ABI 选择 Hardware implementation (-mfloat-abi=hard)\n"
            "   - MCU GCC Compiler -> General 确认语言标准为 ISO C99 (-std=gnu99 或 -std=c99)\n"
            "   - MCU GCC Linker -> Libraries 确认已包含数学库 m\n"
            "3. 若需统一 UTF-8 编码，可参考本目录 .settings/org.eclipse.core.resources.prefs（或在工程属性 Resource 中设为 UTF-8）；\n"
            "4. 在 main.c 中 #include \"dpck_stm32_app.h\"，初始化阶段调用 dpck_stm32_init()，快环 ISR 调用 dpck_stm32_fast_isr_step()。\n\n"
            "【方式二：集成到 STM32CubeMX + CMake / VS Code / CLion 工程】\n"
            "• 方式 A（子目录静态库）：在主工程 CMakeLists.txt 中添加：\n"
            f"    add_subdirectory({project_name})\n"
            "    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE dpck::dpck)\n"
            "• 方式 B（直接引入源码清单）：\n"
            "    include(dpck/dpck_sources.cmake)\n"
            "    target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${DPCK_SOURCES})\n"
            "    target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${DPCK_INCLUDE_DIRS})\n"
            "• 方式 C（独立交叉编译 libdpck.a）：双击 build_lib.bat，或运行：\n"
            "    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/arm-cortex-m.cmake\n"
            "    cmake --build build\n\n"
            "【方式三：Keil MDK-ARM (AC6) / IAR EWARM】\n"
            "• 详见本目录 keil_iar/dpck_keil_iar_filelist.txt，已列出全部头文件路径、编译选项与裁剪后源文件清单。\n\n"
            "【高频控制优化提示】\n"
            "• 若已开启 DPC_RAMFUNC（默认段名 .RamFunc），STM32CubeIDE 链接脚本会自动将热点函数搬运到 SRAM/CCMRAM/ITCM 执行；\n"
            "• 真实功率板务必独立配置 TIM1/HRTIM 硬件死区与 BKIN/BKIN2 硬件故障刹车保护。\n"
        )
    elif export_kind == "host_cmake":
        body = (
            "【如何在 PC 上打开并运行（VS Code / CLion / Visual Studio / 命令行）】\n"
            "• VS Code：安装 CMake Tools 插件，打开本文件夹，点击底部 Build / Run 按钮即可；\n"
            "• CLion / Visual Studio：直接「打开文件夹」选择本目录，自动识别 CMakeLists.txt；\n"
            "• 命令行快速编译运行：\n"
            "    cmake -S . -B build\n"
            "    cmake --build build\n"
        )
    else:
        body = (
            "【如何集成到您已有的工程（Keil / IAR / CCS / Vitis / Makefile / CMake）】\n"
            "1. 将本目录（或其下的 include/、src/、port/）复制到您的工程中；\n"
            "2. 将 include/ 加入编译器的头文件搜索路径（Include Path），注意 include/L0/core/dpc_autoconf.h 已自动生成在内；\n"
            "3. 把 dpc_sources.txt 列出的所有 .c 文件加入编译列表（如有 CLA，则将 dpc_sources_cla.txt 列出的 .cla 文件加入 CLA 编译）；\n"
            "4. 编译器开启 C99 标准（如 GCC/ARM-GCC 使用 -std=c99，并链接数学库 -lm）；\n"
            "5. 在您的 C 源文件中 #include \"dpck.h\" 即可使用全部已配置模块。\n"
        )

    extra = f"\n【附加信息】\n{extra_notes.strip()}\n" if extra_notes.strip() else ""
    return header + body + extra
