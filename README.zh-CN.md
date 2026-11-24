<div align="center">

# DPCK — Digital Power Conversion Kit

**面向数字电源与电机伺服的跨平台、硬实时、零动态分配 C99 算法库**

[![CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml/badge.svg)](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/mcoder-lab/DPCK?include_prereleases&sort=semver)](https://github.com/mcoder-lab/DPCK/releases)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Standard](https://img.shields.io/badge/C-99%20%7C%20MISRA%20C%3A2012%20target-00599C.svg)](docs/verification/misra_deviations.md)
[![Targets](https://img.shields.io/badge/targets-TI%20F2837x%20%7C%20Zynq--7000%20%7C%20Host-2ea44f.svg)](#目标平台与验证证据)

[English](README.md) · **简体中文**

</div>

---

## 为什么选择 DPCK？

数字电源（DC-DC、PFC、并网逆变、储能 PCS）与电机伺服（PMSM FOC、工业三环伺服、BLDC）底层共享大量核心算法——离散补偿器、锁相环、滑模/磁链观测器、空间矢量调制与故障保护。但在实际工程中，一旦切换 MCU、DSP 或 SoC 平台，团队往往不得不推倒重写。

**DPCK** 将经过严格数值验证的电力电子与电机控制算法沉淀为**芯片无关、零动态内存分配的纯 C99 源码**。同一套算法通过 Kconfig 按需裁剪，可直接用于 **PC 闭环仿真**、**Xilinx Zynq-7000（ARM Cortex-A9）** 与 **TI TMS320F2837x（C28x + TMU0 + CLA1）**。

| 维度 | DPCK | 芯片厂商 SDK *(TI / ST / NXP)* | 通用 DSP 库 *(CMSIS-DSP)* |
|---|---|---|---|
| **平台可移植性** | 纯 C99，零外设寄存器耦合 | 深度绑定单一芯片家族 | 偏重 ARM Cortex-M/A |
| **领域覆盖** | **16 个电源/新能源拓扑 + 8 个电机伺服应用 + 82 个 L1/L2 模块** | 按电源/电机拆分为多套独立 SDK | 仅含底层数学与滤波原语 |
| **实时与内存契约** | 零 `malloc`、定长结构体、初始化与快环严格分离 | 各示例风格不一 | 仅底层算子 |
| **精度与加速后端** | `f32` 主源、78 模块自动镜像 `f64`、Q15/Q31 定点核、内联 `POLY` / `TMU0` | 绑定厂商 IQmath / TMU | `f32` / `f64` / Q15 / Q31 |
| **裁剪与工程导出** | Kconfig + `modules.json` 单一事实源 + **DPCK Studio** 图形化导出 | 依赖厂商专用 IDE / SysConfig | 手工挑选源文件 |

---

## 核心特性

- **117 个按需裁剪模块**：24 个 L1 数学与 DSP 算法、58 个 L2 控制器/观测器/调制器/测量保护模块、33 个 L3 运行框架与完整电源/电机应用、以及 2 个 TI C28x CLA1 协处理器实时核。
- **硬实时确定性设计**：全库零动态内存分配、零隐藏全局可变状态、多实例可重入；快环入口（`*_run_*` / `*_fast_step_*`）无递归、无动态分发，主流控制器均支持无扰在线改参（`*_update_cfg_*`）。
- **多精度与硬件加速数学后端**：`f32` 主源配合 **78 个自动镜像 `f64`** 模块与 **3 个零浮点 Q15/Q31** 核心核（`dpc_qmath`、`dpc_pi_q31`、`dpc_svpwm_q15`），提供内联多项式 `POLY`、TI `TMU0` 与 ARM `VFPv3` 后端。
- **可视化配置与一键工程导出（DPCK Studio）**：双击 `DPCK_Studio.bat` 即可弹出 `guiconfig` 勾选模块，一键导出零外部依赖的 **TI CCS 12.x（`.projectspec`）**、**Xilinx Vitis 工作空间**、**PC 独立 CMake 工程**或纯裁剪源码包。
- **离线设计与调试工具链**：内置纯 Python 补偿器综合工具（Type II / III / PI / PR / Notch，`dpck_tools.design`）、Python `ctypes` 实时联合仿真（`bindings/python/`）以及录波/FRA Bode 图上位机解析器（`dpck_tools.debug`）。

---

## 四层单向架构

DPCK 严格遵循 **L0 → L1 → L2 → L3** 单向依赖约束（由 `tools/ci/check_tree.py` 自动守护），所有芯片与编译器差异全部隔离在 `L0` 与 `port/` 中。

```mermaid
flowchart TB
    L3["L3 · 公共运行框架与完整应用（33 模块）<br/>FSM · RateDiv · ParamShadow · Seq · Scope · 16 电源/新能源 · 8 电机/伺服"]
    L2["L2 · 通用控制与电力电子（58 模块，f32/f64 + Q15/Q31）<br/>PI/PID/2P2Z/3P3Z/PR/Notch/ADRC/SMC · PLL/SMO/Flux/EKF/FRA · SVPWM/SPWM/DPWM/SPS/EPS/PFM · RMS/THD/I²t/故障锁存"]
    L1["L1 · 基础数学与数字信号处理（24 模块，f32/f64 + Q15/Q31）<br/>三角 · 快速数学 · 1D/2D 查表 · 矩阵 · 多项式 · Welford 统计 · Clarke/Park · Biquad · FIR · Goertzel/SDFT · 对称分量"]
    L0["L0 · 核心 ABI 与平台移植层（include/L0/core, port/）<br/>定宽类型与状态码 · 非有限值/次正规数保护 · 内联 POLY / TMU0 / VFPv3 / libm · 内存屏障 · 版本与配置 SHA-256"]

    L3 --> L2 --> L1 --> L0
```

| 层级 | 目录 | 内容概览 |
|---|---|---|
| **L0 核心与移植** | `include/L0/core/` · `port/` | 统一 `dpc_f32_t` / `dpc_f64_t` / `dpc_q15_t` / `dpc_q31_t` ABI、数值安全保护、RAMFUNC/FASTDATA 编译段宏、内存屏障、版本号与配置 SHA-256 |
| **L1 数学与 DSP** | `include/L1/{math,dsp}/` | 角度回绕、内联 `sincos`、1D/2D 查表、3×3 矩阵、Horner 多项式、Welford 统计、Q15/Q31 定点核；Clarke/Park、LPF1/HPF1、DF2T Biquad、FIR、滑动平均、中值、Goertzel、SDFT、对称分量 |
| **L2 控制与电力电子** | `include/L2/{ctrl,pe}/` | PI / PI-Q31 / 2DOF PID / 2P2Z / 3P3Z / PR / Notch（支持 `update_cfg` 无扰在线改参）/ 重复 / ADRC / SMC / 无差拍 / 斜坡 / S 曲线 / 软启动；SOGI/SRF/DSOGI/DDSRF-PLL、ATO、SMO、磁链、EKF、DOB、FRA；SVPWM/Q15、SPWM、DPWM、THI、过调制、死区补偿、SPS/EPS、PFM、交错、Burst、Dither；ADC 标定、RMS、功率、电能、THD、NTC、I²t、阈值与故障锁存 |
| **L3 框架与应用** | `include/L3/app/` | **公共框架**：FSM、RateDiv、ParamShadow、Seq、Scope、AppCommon · **DC-DC**：Buck、交错 Buck、FSBB、PSFB、DAB（SPS/EPS）、LLC · **PFC**：Boost、图腾柱、三电平 Vienna · **DC-AC**：单相逆变、三相并网、构网型 VSG PCS · **新能源**：MPPT、充电器、双向 DC-DC · **电机与伺服**：编码器/霍尔/SMO/MTPA+弱磁/HFI FOC、三环伺服、六步 BLDC、参数自辨识 |

---

## 快速开始

### 方式一：图形化配置与一键工程导出（推荐）

需要 **Python 3.10+**，首次安装依赖：

```sh
python -m pip install -r tools/requirements.txt
```

- **Windows**：直接双击仓库根目录的 **`DPCK_Studio.bat`**（无黑框启动）。
- **命令行（Linux / macOS / PowerShell）**：
  ```powershell
  $env:PYTHONPATH="tools"; python -m dpck_tools.studio
  ```

按界面三步向导——**① 选芯片与推荐模板 → ② 点按钮弹出 `guiconfig` 勾选裁剪 → ③ 一键导出工程**——即可产出：
- 100% 自包含 **TI CCS 12.x 工程**（`.projectspec`，零外部路径、零 C2000Ware 依赖，支持本机 `cl2000` 自动试编译验证）
- 直接可打开的 **Xilinx Vitis 工作空间**（调用本机 `xsct` + `.xsa`，自带 `open_in_vitis.bat` 与自动编译 ELF）或 **Vitis 便携源码包**
- **PC 独立 CMake 工程** 或 **通用裁剪源码包**

### 方式二：CMake 命令行构建与测试

需要 **CMake 3.20+** 与 C99 编译器（GCC、Clang、MSVC、`arm-none-eabi-gcc` 或 TI `cl2000`）：

```sh
# PC 主机构建与单元测试
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_m3_defconfig
cmake --build build/host --config Release
ctest --test-dir build/host -C Release --output-on-failure --no-tests=error

# Zynq-7000 裸机交叉编译 + QEMU 验证
cmake -S . -B build/zynq-cpu0 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=zynq7000_cpu0_m3_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error

# TI TMS320F28377S（C28x + TMU0 + CLA1）交叉编译
cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_m3_defconfig
cmake --build build/f2837xs
```

### 最小 C99 调用示例

将 `include/` 与 `<build>/generated/` 加入头文件搜索路径，直接 `#include "dpck.h"`：

```c
#include "dpck.h"

static dpc_pi_f32_t s_current_pi;

void control_init(void)
{
    const dpc_pi_cfg_f32_t cfg = {
        .kp      = 0.5f,
        .ki      = 200.0f,
        .ts      = 1.0e-4f, /* 10 kHz 快环周期 */
        .out_min = -1.0f,
        .out_max =  1.0f,
    };
    if (dpc_pi_init_f32(&s_current_pi, &cfg) != DPC_OK) {
        /* 处理参数错误 */
    }
}

/* 确定性快环中断：零动态分配、无除法、条件积分抗饱和 */
dpc_f32_t control_isr_step(dpc_f32_t i_ref, dpc_f32_t i_meas)
{
    return dpc_pi_run_f32(&s_current_pi, i_ref - i_meas);
}
```

### 离线补偿器综合（纯 Python）

一键计算 Buck Type II (`2P2Z`) 补偿器离散系数并输出可直接粘贴的 C99 结构体代码：

```sh
PYTHONPATH=tools python -m dpck_tools.design type2 \
  --fs 100000 --fc 2000 --pm 55 --gain-db -20 --phase-deg -140 --emit-c
```

---

## 目标平台与验证证据

### 跨平台验证矩阵（`v1.5.0`）

| 目标平台 | 工具链 / 环境 | 状态 | 实测证据 |
|---|---|---|---|
| **Xilinx Zynq-7020 实板（PS-only）** | Vitis 2021.1 ARM GCC 10.2（Cortex-A9 VFPv3，666.7 MHz） | **168/168 PASS** | PI `39.09 ns`、FOC `540.71 ns`、20 kHz 100 万中断 0 超期、双核 DDR 竞争 PASS（[实板报告](docs/verification/zynq7020_ps_board.md)） |
| **Linux 主机（GCC 13 / Clang 18）** | `-Werror`、`cppcheck`、`gcov` 覆盖率、ASan/UBSan、浮点陷阱 | **CI PASS** | 全量 117 模块矩阵、非理想效应 SIL、`f64` 镜像与随机 Kconfig 回归 |
| **Windows 主机（GCC & MSVC 2022）** | MinGW GCC / MSVC `/std:c11 /W4 /WX /fp:strict` | **CI PASS** | 零警告严格 C99/C11 编译 + 109/109 单元测试 |
| **Zynq-7000 裸机（QEMU）** | `arm-none-eabi-gcc` + `qemu-system-arm` | **CI PASS** | CPU0/CPU1 静态库（`data=0, bss=0`）+ QEMU 板级回归 |
| **TI TMS320F28377S（C28x + CLA1）** | TI C2000 CGT `25.11.1.LTS`（`--emit_warnings_as_errors`） | **CI PASS** | 全量 CPU + CLA1 静态库、RAM PIL 与自包含 CCS 12.8.0 `.projectspec` |

### 核心热路径性能对比（`-O2`，主机 x86_64 实测参考）

由 `benchmark/bench_all_modules.c` 百万次迭代均值实测（完整 23 模块数据见 [docs/manual/08_performance_benchmarks.md](docs/manual/08_performance_benchmarks.md)）：

| 模块 | 热路径入口 | `libm` (ns) | 内联 `POLY` (ns) | 加速比 |
|---|---|---:|---:|---:|
| Trig `f32` | `dpc_trig_sincos_f32` | 90.20 | **2.60** | **34.7×** |
| SOGI-PLL `f32` | `dpc_sogi_pll_run_f32` | 94.00 | **5.00** | **18.8×** |
| SRF-PLL `f32` | `dpc_srf_pll_run_f32` | 98.50 | **8.50** | **11.6×** |
| SMO 观测器 `f32` | `dpc_smo_run_f32` | 97.50 | **13.50** | **7.2×** |
| 三电平 Vienna PFC | `dpc_vienna_pfc_fast_step_f32` | 102.00 | **20.00** | **5.1×** |
| PMSM FOC `f32` | `dpc_mc_foc_fast_step_f32` | 79.00 | **24.00** | **3.3×** |
| PI 控制器 `f32` / `Q31` | `dpc_pi_run_f32` / `dpc_pi_run_q31` | 0.60 / 2.40 | **0.40 / 2.20** | 1.5× / 1.1× |

> **工程安全声明**
> DPCK 仅输出控制命令与软件级 `pwm_enable` / 故障锁存位。上述 Zynq-7020 实板测试属于 **PS-only 软件上板验收**（真实 Cortex-A9、DDR/Cache、PS 硬件定时中断与软件合成对象），**未驱动真实 ADC/PL/PWM 外设、电机本体或高压功率板**。严禁仅凭软件/SIL/PS-only 通过直接接入高压功率级；真实硬件过流/过压比较器（Trip Zone）、死区、电气隔离、并网认证、形式化 WCET 及 MISRA 外部签收必须独立完成。

---

## 文档导航

- **文档总入口**：[docs/INDEX.md](docs/INDEX.md)
- **用户手册**：[架构原则](docs/manual/01_architecture.md) · [模块全览](docs/manual/02_modules_catalog.md) · [配置与集成](docs/manual/03_configuration_and_integration.md) · [C 编程实战](docs/manual/04_usage_examples.md) · [示例与调试](docs/manual/05_examples_and_debug_tools.md) · [L1/L2 算法详解](docs/manual/06_l1_l2_algorithm_reference.md) · [L3 应用详解](docs/manual/07_l3_application_reference.md) · [性能基准](docs/manual/08_performance_benchmarks.md)
- **平台移植与验证**：[Zynq-7000 移植](docs/porting/zynq7000.md) · [F28377S 移植](docs/porting/f2837xs.md) · [Zynq-7020 实板报告](docs/verification/zynq7020_ps_board.md) · [离线设计与 Python 仿真](docs/verification/design_and_bindings.md) · [MISRA 偏离台账](docs/verification/misra_deviations.md)
- **维护者规范与路线**：[工程决策](docs/spec/DPCK_Decisions.md) · [编码规范](docs/spec/DPCK_Coding_Standard.md) · [开发路线归档](docs/development/l0_l2_roadmap.md) · [更新日志](CHANGELOG.md)

---

## 参与贡献与开源协议

欢迎提交 Issue 与 Pull Request！贡献前请阅读 [CONTRIBUTING.md](CONTRIBUTING.md) 并确保本地静态检查、编码风格、精度镜像与单元测试全部通过。

本项目基于 [Apache License 2.0](LICENSE) 开源，详见 [LICENSE](LICENSE) 与 [NOTICE](NOTICE)。
