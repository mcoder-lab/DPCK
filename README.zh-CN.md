<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/banner-dark.svg">
  <img alt="DPCK — Digital Power Conversion Kit" src="docs/assets/banner-light.svg" width="100%">
</picture>

<br/>

[![CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml/badge.svg)](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml)
[![Docs](https://img.shields.io/badge/docs-在线文档站-009688.svg)](https://mcoder-lab.github.io/DPCK/)
[![Release](https://img.shields.io/github/v/release/mcoder-lab/DPCK?include_prereleases&sort=semver)](https://github.com/mcoder-lab/DPCK/releases)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Standard](https://img.shields.io/badge/C-99%20%7C%20MISRA%20C%3A2012%20target-00599C.svg)](docs/verification/misra_deviations.md)
[![Targets](https://img.shields.io/badge/targets-F2837x%20%7C%20Zynq--7000%20%7C%20STM32%20Cortex--M%20%7C%20Host-2ea44f.svg)](#实测性能与跨平台验证)

<br/>

[English](README.md) · **简体中文**

[快速开始](#快速开始) · [维护与应用](#维护与应用) · [版本发布](https://github.com/mcoder-lab/DPCK/releases)

</div>

---

## 为什么选择 DPCK？

数字电源（DC-DC、PFC、并网逆变、构网型 PCS）与电机伺服（PMSM FOC、工业三环伺服、BLDC）共享相同的核心控制算法——离散补偿器、锁相环、滑模/磁链观测器、空间矢量调制与故障锁存，但工程团队每次切换 MCU、DSP 或 SoC 时都不得不推倒重写。

**DPCK** 将经过严格数值验证的电力电子与电机控制算法沉淀为**芯片无关、零动态内存分配的纯 C99 源码**，通过单一 Kconfig 配置源按需裁剪，同一套代码直接跑在 **PC 闭环仿真**、**TI TMS320F2837x（C28x + TMU0 + CLA1）**、**Xilinx Zynq-7000（ARM Cortex-A9）** 与 **ARM Cortex-M（STM32G4 / F4 / H7）** 上。

| 维度 | DPCK | 芯片厂商 SDK *(TI / ST / NXP)* | 通用 DSP 库 *(CMSIS-DSP)* |
|---|---|---|---|
| **芯片可移植性** | 纯 C99，零外设寄存器耦合 | 强绑定单一芯片家族 | 偏重 ARM Cortex-M/A |
| **领域覆盖** | **20 个电源/新能源 + 8 个电机伺服应用 + 82 个 L1/L2 模块** | 按电源/电机拆分为多套独立 SDK | 仅含底层数学与滤波原语 |
| **实时与内存契约** | 零 `malloc`、定长可重入结构体、初始化与快环严格分离 | 各参考例程风格不一 | 仅底层算子 |
| **精度与加速后端** | `f32` 主源、78 模块自动镜像 `f64`、Q15/Q31 定点核、内联 `POLY`/`TMU0` | 绑定厂商 IQmath / TMU | `f32` / `f64` / Q15 / Q31 |
| **可视化配置导出** | Kconfig 单一事实源 + **DPCK Studio** → CCS / Vitis / STM32 / CMake（默认 UTF-8） | 依赖厂商 IDE / SysConfig | 手工挑选源文件 |

---

## 维护与应用

**在自己的编译器上验证数值精度。** 按下方快速开始配置主机工程后，运行
`cmake --build build/host --config Release --target check_numerics`。
[验证指南](docs/verification/numerics.md)列出了插值、大脉冲滑动平均、滑窗 RMS 恢复、直流偏置下的方差和双向电能计量的参考值与通过条件。
完整配置下每种精度执行 15,992,346 次检查。
单精度与双精度分别生成 JSON 报告，记录样本数、最大绝对误差和失败数。
[电能误差分析](docs/verification/numerics.md#energy-error-budget)分别量化周期、乘法、累加和净值读取的误差。

**直流偏置上的交流有效值。** 启用 `MOD_RMS`，调用 `dpc_rms_ac_block_f32` 计算 1 至 64 个原始有符号样本去均值后的 RMS。
详见[纹波测量示例](docs/verification/numerics.md#ac-rms)。

**滑窗峰值因数。** 启用 `MOD_RMS` 后，直接在完整 RMS 窗口上读取峰值与有效值之比，无需额外采样状态。
详见[可运行示例](docs/verification/numerics.md#window-crest-factor)。

**双向电能分计。** 启用 `MOD_ENERGY` 后，使用 `dpc_energy_split_run_f32` 将正、负功率分别计入两个非负计数器。
单侧超限时另一侧仍可独立累计。若正反向电量接近，可选用 `dpc_energy_split_precise_f32` 补偿单拍乘法误差。
该接口复用分计状态，增加运算量，需禁用快速数学优化和浮点收缩。详见[可运行示例和性能对比](docs/verification/numerics.md#energy-split)。

[@mcoder-lab](https://github.com/mcoder-lab) 负责维护 DPCK、审查变更和发布版本。
例如，[v1.6.0](https://github.com/mcoder-lab/DPCK/releases/tag/v1.6.0) 增加了 PI 在线无扰调参接口，
并修复了充电控制器长时间运行时的计时问题。详见[更新日志](CHANGELOG.md)和[该版本的六项 CI 检查](https://github.com/mcoder-lab/DPCK/actions/runs/45532044002)。

[Zynq-7020 实板报告](docs/verification/zynq7020_ps_board.md)记录了 v1.0.0 基线的 168 项软件测试，全部通过。
测试在真实处理器上运行，ADC 和 PWM 信号由软件模拟，未接入实体电机或功率级。

据维护者反馈，已有多家企业使用 DPCK。欢迎在获得授权后[分享集成经验](https://github.com/mcoder-lab/DPCK/issues/new?template=integration.yml)。
目标平台、使用的模块和验证阶段能帮助维护者安排回归测试。无需填写企业名称。

## 四层单向架构

DPCK 严格遵循 **L3 → L2 → L1 → L0** 单向依赖约束（由 CI 中的 `tools/ci/check_tree.py` 自动守护），所有芯片指令集与编译器差异均隔离在 `L0` 与 `port/` 中。

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/architecture-dark.svg">
    <img alt="DPCK 四层单向架构图" src="docs/assets/architecture-light.svg" width="100%">
  </picture>
</p>

<details>
<summary><strong>展开查看全部 121 个可裁剪模块（L0 – L3 &amp; CLA1）</strong></summary>

| 层级 | 目录 | 模块与亮点 |
|---|---|---|
| **L0 核心与移植** | `include/L0/core/` · `port/` | 统一 `dpc_f32_t` / `dpc_f64_t` / `dpc_q15_t` / `dpc_q31_t` ABI、非有限值与次正规数保护、RAMFUNC/FASTDATA 段宏、内存屏障、内联 `POLY`/`TMU0`/`VFPv3` 数学后端、版本号与配置 SHA-256 |
| **L1 数学与 DSP（24）** | `include/L1/{math,dsp}/` | 角度回绕、内联 `sincos`、快速数学、1D/2D 查表、3×3 矩阵、Horner 多项式、Welford 统计、零浮点 Q15/Q31 `dpc_qmath`；Clarke/Park、LPF1/HPF1、DF2T Biquad、FIR、滑动平均、中值、微分、积分、Goertzel、SDFT、对称分量、一维卡尔曼 |
| **L2 控制与电力电子（58）** | `include/L2/{ctrl,pe}/` | PI / PI-Q31 / 2DOF PID / 2P2Z / 3P3Z / PR / Notch（均支持无扰在线改参 `update_cfg`）/ 重复 / ADRC / SMC / 无差拍 / 前馈 / 增益调度 / 斜坡 / S 曲线 / 软启动 / 正弦发生；SRF/SOGI/DSOGI/DDSRF-PLL、SOGI-FLL、ATO、SMO、磁链、EKF、Luenberger、DOB、FRA、继电自整定；SVPWM/Q15、SPWM、DPWM、THI、过调制、死区补偿、SPS/EPS、PFM、交错、Burst、最小脉宽、抖频；ADC 标定、RMS、功率、电能、THD、NTC、过零、I²t、降额、合理性校验、阈值与故障锁存 |
| **L3 框架与应用（37）** | `include/L3/app/` | **公共框架（6）**：FSM、RateDiv、ParamShadow、Seq、Scope、AppCommon · **DC-DC（10）**：Buck、同步 Boost、交错 Buck、FSBB、PSFB、DAB-SPS、DAB-EPS、半桥 LLC、**全桥 LLC（PFM+PSM+半桥切模+SR）**、**双向 CLLC（换向消磁）** · **PFC / 整流（4）**：Boost、图腾柱、三电平 Vienna、**三相双向 AFE（SVPWM 四象限回馈）** · **DC-AC（3）**：单相逆变、三相并网、构网型 VSG PCS · **新能源（3）**：MPPT、电池充电器、双向 DC-DC · **电机与伺服（8+3）**：编码器/霍尔/SMO/MTPA+弱磁/HFI FOC、三环位置伺服、六步 BLDC、参数自辨识、FOC 电流环与编码器/霍尔传感 |
| **TI CLA1 实时核（2）** | `include/L2/` · `include/L3/` | C28x CLA1 协处理器零开销实时核：`CLA_MOD_PI`（`dpc_cla_pi_run_f32`）与 `CLA_MOD_FOC_CURRENT`（`dpc_cla_foc_current_run_f32`） |

</details>

---

## 可视化配置与一键工程导出（`DPCK Studio`）

告别冗长的命令行和手工整理文件清单。**DPCK Studio** 采用清爽的左右双栏工作台界面：**默认以 0 模块干净基线起步**（支持一键「清空配置」、导入已有 `.config` 或进入 Kconfig `guiconfig` 自由增删模块）；右侧整合 **42 套纯 C99 源码示例**（全部源码位于 `examples/`，含 **8 套面向 TI F28377S 与 Xilinx Zynq-7000 的准上板电源实战工程** + 30 套全平台单拓扑应用 + 4 套综合仿真套件），选中任意示例即实时展示 **L3 → L2 → L1 全层递归依赖树**并支持「仅按此示例纯净配置」或「保留已选补齐缺失依赖」；同时支持**已有工程无损增量更新**（带防路径穿越安全校验，只刷新 `dpck/` 与构建清单，绝不覆盖用户 `src/` 业务代码），导出的 **TI CCS**、**Xilinx Vitis** 与 **STM32CubeIDE** 工程**默认配置 UTF-8 编码**，导入即编。

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/workflow-export-dark.svg">
    <img alt="DPCK Studio 可视化配置与一键导出流程" src="docs/assets/workflow-export-light.svg" width="100%">
  </picture>
</p>

<table align="center">
  <tr>
    <td align="center" width="52%">
      <img src="docs/assets/studio-main.png" alt="DPCK Studio 主界面" width="100%"/>
      <br/>
      <sub><b>DPCK Studio 主界面</b> — 三步选芯片、实时模块统计与一键导出工程</sub>
    </td>
    <td align="center" width="48%">
      <img src="docs/assets/studio-guiconfig.png" alt="Kconfig guiconfig 可视化配置窗口" width="100%"/>
      <br/>
      <sub><b>Kconfig <code>guiconfig</code> 窗口</b> — 树形勾选模块，自动处理依赖与校验</sub>
    </td>
  </tr>
</table>

---

## 实测性能与跨平台验证

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/benchmark-speedup-dark.svg">
    <img alt="DPCK 内联多项式加速比与 Zynq-7020 实板性能数据" src="docs/assets/benchmark-speedup-light.svg" width="100%">
  </picture>
</p>

| 目标平台 | 工具链 / 环境 | 状态 | 实测证据 |
|---|---|---|---|
| **Xilinx Zynq-7020 实板（PS-only）** | Vitis 2021.1 ARM GCC 10.2（Cortex-A9 VFPv3，666.7 MHz） | **168/168 PASS** | PI `39.09 ns`、FOC `540.71 ns`、20 kHz 100 万中断 0 超期、双核 DDR 竞争 PASS（[实板报告](docs/verification/zynq7020_ps_board.md)） |
| **Linux 主机（GCC 13 / Clang 18）** | `-Werror`、`cppcheck`、`gcov` 覆盖率、ASan/UBSan、浮点陷阱 | **CI PASS** | 全量 121 模块矩阵、非理想效应 SIL、`f64` 镜像与随机 Kconfig 回归 |
| **Windows 主机（GCC & MSVC 2022）** | MinGW GCC / MSVC `/std:c11 /W4 /WX /fp:strict` | **CI PASS** | 零警告严格 C99/C11 编译与全量单元测试 |
| **Zynq-7000 裸机（QEMU）** | `arm-none-eabi-gcc` + `qemu-system-arm` | **CI PASS** | CPU0/CPU1 静态库（`data=0, bss=0`）与 QEMU 回归 |
| **ARM Cortex-M（STM32G4/F4/H7）** | `arm-none-eabi-gcc`（M4F FPv4-SP 与 M7F FPv5-D16） | **CI PASS** | 全量 121 模块 M4F（`f32`）与 M7F（`f32+f64`）静态库 + Studio STM32 导出实编 |
| **TI TMS320F28377S（C28x + CLA1）** | TI C2000 CGT `25.11.1.LTS`（`--emit_warnings_as_errors`） | **CI PASS** | 全量 CPU + CLA1 静态库、RAM PIL 与自包含 CCS 12.8.0 `.projectspec` |

> [!IMPORTANT]
> **工程安全声明**
> DPCK 仅计算控制命令与软件级 `pwm_enable` / 故障锁存位。上述 Zynq-7020 实板测试属于 **PS-only 软件实板验证**（真实 Cortex-A9、DDR/Cache、PS 硬件定时中断与软件合成对象），**未驱动真实 ADC/PL/PWM 外设、电机本体或高压功率板**。严禁仅凭软件/SIL/PS-only 结果直接接入高压功率级；硬件过流/过压比较器（Trip Zone）、门极死区、电气隔离、并网认证、形式化 WCET 及 MISRA 外部签收必须独立完成。

---

## 快速开始

### 1. 启动 DPCK Studio（零命令行，推荐）

需要 **Python 3.10+**，首次安装依赖：

```sh
python -m pip install -r tools/requirements.txt
```

- **Windows**：直接双击仓库根目录的 **`DPCK_Studio.bat`**（无黑框启动）。
- **PowerShell / Linux / macOS**：
  ```powershell
  $env:PYTHONPATH="tools"; python -m dpck_tools.studio
  ```

导出即可获得 100% 自包含 **TI CCS 12.x `.projectspec`**、开箱即用的 **Xilinx Vitis 工作空间**（附一键启动 `open_in_vitis.bat`）、**ARM Cortex-M / STM32 工程包**（CubeIDE / CMake / Keil / IAR）、**PC 独立 CMake 工程**或通用裁剪源码包。

### 2. CMake 命令行构建与测试

需要 **CMake 3.20+** 与 C99 编译器：

```sh
# PC 主机构建与单元测试
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/host --config Release
ctest --test-dir build/host -C Release --output-on-failure --no-tests=error

# ARM Cortex-M4F (STM32G4 / F4) 或 Cortex-M7F (STM32H7) 交叉编译
cmake -S . -B build/stm32g4 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=cortex_m4f_all_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m4f-none-eabi.cmake
cmake --build build/stm32g4

# Zynq-7000 裸机交叉编译 + QEMU 验证
cmake -S . -B build/zynq-cpu0 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=zynq7000_cpu0_all_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error

# TI TMS320F28377S（C28x + TMU0 + CLA1）交叉编译
cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_all_defconfig
cmake --build build/f2837xs
```

### 3. 最小 C99 示例与离线补偿器设计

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

纯 Python 离线综合 Buck Type II (`2P2Z`) 补偿器并生成 C99 结构体代码：

```sh
PYTHONPATH=tools python -m dpck_tools.design type2 \
  --fs 100000 --fc 2000 --pm 55 --gain-db -20 --phase-deg -140 --emit-c
```

---

## 文档导航

- **在线文档站**：[https://mcoder-lab.github.io/DPCK/](https://mcoder-lab.github.io/DPCK/) · [本地文档总入口](docs/index.md)
- **用户手册**：[架构原则](docs/manual/01_architecture.md) · [模块全览](docs/manual/02_modules_catalog.md) · [配置与集成](docs/manual/03_configuration_and_integration.md) · [C 编程实战](docs/manual/04_usage_examples.md) · [示例与调试](docs/manual/05_examples_and_debug_tools.md) · [L1/L2 算法详解](docs/manual/06_l1_l2_algorithm_reference.md) · [L3 应用详解](docs/manual/07_l3_application_reference.md) · [性能基准](docs/manual/08_performance_benchmarks.md)
- **平台移植与验证**：[ARM Cortex-M (STM32) 移植](docs/porting/cortex_m.md) · [Zynq-7000 移植](docs/porting/zynq7000.md) · [F28377S 移植](docs/porting/f2837xs.md) · [Zynq-7020 实板报告](docs/verification/zynq7020_ps_board.md) · [离线设计与 Python 仿真](docs/verification/design_and_bindings.md) · [MISRA 偏离台账](docs/verification/misra_deviations.md)
- **工程规范与策略**：[设计决策 D1–D14](docs/spec/DPCK_Decisions.md) · [C99 编码规范](docs/spec/DPCK_Coding_Standard.md) · [Kconfig 体系规范](docs/spec/DPCK_Kconfig.md) · [安全策略](SECURITY.md) · [更新日志](CHANGELOG.md)

---

## 参与贡献与开源协议

欢迎提交 Issue、Pull Request，也欢迎电力电子与电机控制同行交流合作！贡献前请先阅读 [CONTRIBUTING.md](CONTRIBUTING.md)。

- **问题反馈与交流**：[GitHub Issues](https://github.com/mcoder-lab/DPCK/issues)
- **安全漏洞上报**：详见 [SECURITY.md](SECURITY.md)

本项目基于 [Apache License 2.0](LICENSE) 开源，详见 [LICENSE](LICENSE) 与 [NOTICE](NOTICE)。
