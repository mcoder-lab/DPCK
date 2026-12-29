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

[快速开始](#快速开始) · [示例工程](examples/) · [数值验证](#数值验证) · [平台移植](#配置与移植) · [维护与应用](#维护与应用) · [版本发布](https://github.com/mcoder-lab/DPCK/releases)

</div>

# DPCK · 数字电源与电机控制算法库

用 **C99** 编写控制逻辑，在 PC 上验证闭环，再将同一套算法移植到 **TI C2000、STM32 Cortex-M 或 Zynq-7000**。
固件负责采样、调度和外设驱动。DPCK 将状态保存在调用方提供的结构体中，控制环无需动态分配内存。

从 [121 个可配置模块](docs/manual/02_modules_catalog.md)和 [42 个 Studio 示例](examples/catalog.json)中按需选用。
既可以单独接入一个 PI 控制器，也可以从完整闭环开始。

| 应用场景 | 示例入口 | 可以观察什么 |
|---|---|---|
| 48 V 转 12 V 降压变换器 | [同步 Buck 闭环](examples/host_buck_sim/) | 输出电压、电感电流和频率响应 |
| 永磁同步电机 | [FOC 双环](examples/host_foc_dual_loop/) | 电流环、速度环、分频调度和在线调参 |
| 电池与光伏系统 | [储能示例](examples/host_energy_suite/) | MPPT、充电时序和双向电流过零换向 |
| 电网变换器 | [PFC 与逆变示例](examples/host_pfc_dcac_suite/) | 整流、并网同步与构网控制 |

## 快速开始

准备 Python 3.10+、CMake 3.20+、Ninja，以及支持 C99 和 C++11 的编译器。
以下命令适用于 Bash 和 PowerShell。Windows 使用 MSVC 时请打开 Developer PowerShell。
已有仓库的用户从根目录执行，跳过前两行。

```sh
git clone https://github.com/mcoder-lab/DPCK.git
cd DPCK
python -m pip install -r tools/requirements.txt
cmake -S . -B build/try-dpck -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/try-dpck --parallel 4
ctest --test-dir build/try-dpck --output-on-failure --no-tests=error
python tools/ci/numerics_report.py --summary build/try-dpck
```

最后一条命令打印单、双精度误差和电能误差分项。无需开发板即可继续验证独立工程接入。
将库安装到本地目录，再单独构建 Buck 闭环仿真。

```sh
cmake --install build/try-dpck --prefix build/dpck-install
cmake -S examples/host_buck_sim -B build/try-buck -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/try-buck
./build/try-buck/dpck_host_buck_sim build/try-buck
```

预期输出包含 `final Vout = 12.0000 V` 和 `PASS: dpck_host_buck_sim completed.`。
仿真还会在 200 至 6250 Hz 之间完成 32 点扫频。按[示例说明](examples/host_buck_sim/)绘制
`build/try-buck` 中的 `buck_scope.dpck` 和 `buck_fra.dpck`，即可查看波形和频率响应。
[离线设计复核](docs/verification/design_and_bindings.md#buck-fra)展示了一个容易漏掉的问题。即使在 2 kHz 达到了 55° 的设计目标，
同一环路在约 2.43 kHz 仍有另一次下降穿越，相位裕度仅约 11°。

### 虚拟数字电源实验室

运行 `python -m pip install -r tools/requirements-lab.txt`，打开 DPCK Studio 的 **Buck 实验室**。
也可设置 `PYTHONPATH=tools` 后运行 `python -m dpck_tools.lab --out build/buck-tuned`。
每个通过极点检查的方案接受 324 组 C 阶跃测试，可对比标称与最大超调波形。
参阅[操作指南与验收条件](docs/verification/design_and_bindings.md#buck-lab)和[实际界面](docs/assets/studio-buck-lab.png)。

选择[扰动整定](docs/verification/design_and_bindings.md#buck-transients)或在命令中加 `--stress`，
可在导出系数前检查负载突变、输入跌落、ADC 量化噪声和小数拍 PWM 延迟，
并在 [Studio](docs/assets/studio-buck-stress.png) 查看不同器件容差下的最坏偏差与恢复时间。

使用[多目标整定](docs/verification/power_lab.md)或 `--robust`，可加入电容 ESR、死区、PWM 量化和采样抖动，
对比[多工况波特图](docs/assets/studio-bode.png)、增益与延迟裕度、灵敏度峰值和时域性能。
[多拓扑实验室](docs/assets/studio-llc.png)还支持同步 Boost、双向 Buck/Boost 和半桥 LLC。
每种拓扑默认用库中的 C 快环验证 81 个组合，通过后可导出 PI 配置。

**从 1.x 升级时请注意**，2.x 已移除 M1/M2/M3 预设，改为按模块和应用选择。
请先阅读[迁移说明](CHANGELOG.md)，从[当前预设](configs/)中选择合适的配置重新构建。

## 数值验证

完整主机配置下每种精度执行 **17,059,210 次检查**。更换编译器或修改算法后，可运行
`cmake --build build/try-dpck --target check_numerics` 复测。
构建目录中的 `numerics-f32.json` 和 `numerics-f64.json` 分别记录单、双精度结果。

| 测试工况 | 实测结果 | 使用代价 |
|---|---|---|
| [双向电能分计](docs/verification/numerics.md#energy-error-budget)，1 ms 采样，+1000 W 与 −999 W 交替百万轮 | 净电量绝对误差从 0.07251 降至 0.000366 J | 乘积补偿增加运算量，状态大小不变 |
| [非等距插值](docs/verification/numerics.md#连续查表的误差与性能)，在相邻区间双向往返 | 缓存查询耗时中位数从 19.4 降至 4.8 ns | 每路保存一个下标，频繁大幅跳段时建议使用普通查询 |
| [一阶高通衰减](docs/verification/numerics.md#high-pass-filter)，大直流偏置上的单位阶跃 | 524,288 次检查中，偏离解析值的次数从 516,096 降至 0 | 状态大小不变，增加符号判断以保留换向时的原计算顺序 |
| [强脉冲移出后的滑窗 RMS](docs/verification/numerics.md#强脉冲后的滑窗-rms)，窗长 1 至 64 | 131,072 次读取中，超差次数从 129,024 降至 0 | 每拍更新仍为常数时间，读取时最多汇总 64 个平方值 |

上表是 Windows 主机、GCC 8.1、单精度下的特定工况结果。
比较不同平台前请查看[输入与容差](docs/verification/numerics.md)，最坏执行时间需在目标板上实测。

<details>
<summary>计量接口与使用示例</summary>

**直流偏置上的交流有效值。** 启用 `MOD_RMS`，调用 `dpc_rms_ac_block_f32` 计算 1 至 64 个原始有符号样本去均值后的 RMS。
详见[纹波测量示例](docs/verification/numerics.md#ac-rms)。

**滑窗峰值因数。** 启用 `MOD_RMS` 后，直接在完整 RMS 窗口上读取峰值与有效值之比，无需额外采样状态。
详见[可运行示例](docs/verification/numerics.md#window-crest-factor)。

**双向电能分计。** 启用 `MOD_ENERGY` 后，使用 `dpc_energy_split_run_f32` 将正、负功率分别计入两个非负计数器。
单侧超限时另一侧仍可独立累计。若正反向电量接近，可选用 `dpc_energy_split_precise_f32` 补偿单拍乘法误差。
该接口复用分计状态，增加运算量，需禁用快速数学优化和浮点收缩。详见[可运行示例和性能对比](docs/verification/numerics.md#energy-split)。

</details>

## 维护与应用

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

DPCK Studio 可以从空白配置、已有 `.config` 或示例开始。选择应用后，先查看从 L3 到 L1 的依赖树，
再选择替换当前配置或仅补齐依赖。导出支持 TI CCS、Xilinx Vitis、STM32 和主机 CMake。
更新已导出的工程时，Studio 刷新 `dpck/` 和构建清单，保留 `src/` 下的业务代码。

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/workflow-export-dark.svg">
    <img alt="DPCK Studio 可视化配置与一键导出流程" src="docs/assets/workflow-export-light.svg" width="100%">
  </picture>
</p>

**DPCK Studio 2.0 · F28377S 全桥 LLC 工程**

选择示例后，点击「仅按此示例配置」即可启用全部 14 个依赖模块。若需保留已选模块，请用「补齐缺失依赖」。

[![DPCK Studio 2.0 · F28377S 全桥 LLC 工程](docs/assets/studio-main.png)](docs/assets/studio-main.png)

[查看 Kconfig 模块配置界面](docs/assets/studio-guiconfig.png)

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
| **Xilinx Zynq-7020 实板（v1.0.0，PS-only）** | Vitis 2021.1 ARM GCC 10.2（Cortex-A9 VFPv3，666.7 MHz） | **168/168 PASS** | PI `39.09 ns`、FOC `540.71 ns`、20 kHz 定时器 100 万次中断 0 超期、双核 DDR 竞争 PASS（[实板报告](docs/verification/zynq7020_ps_board.md)） |
| **Linux 主机（GCC 13 / Clang 18）** | `-Werror`、`cppcheck`、`gcov` 覆盖率、ASan/UBSan、浮点陷阱 | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | 主机配置矩阵、非理想效应 SIL、`f64` 镜像与随机 Kconfig 回归 |
| **Windows 主机（MSVC 2022）** | MSVC `/std:c11 /W4 /WX /fp:strict` | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | 零警告严格 C99/C11 编译与全量单元测试 |
| **Zynq-7000 裸机（QEMU）** | `arm-none-eabi-gcc` + `qemu-system-arm` | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | CPU0/CPU1 静态库（`data=0, bss=0`）与 QEMU 回归 |
| **ARM Cortex-M（STM32G4/F4/H7）** | `arm-none-eabi-gcc`（M4F FPv4-SP 与 M7F FPv5-D16） | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | M4F（`f32`）与 M7F（`f32+f64`）静态库 + Studio STM32 导出实编 |
| **TI TMS320F28377S（C28x + CLA1）** | TI C2000 CGT `25.11.1.LTS`（`--emit_warnings_as_errors`） | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | 全量 CPU + CLA1 静态库、RAM PIL 与自包含 CCS 12.8.0 `.projectspec` |

> [!IMPORTANT]
> **工程安全声明**
> DPCK 仅计算控制命令与软件级 `pwm_enable` / 故障锁存位。上述 Zynq-7020 实板测试属于 **PS-only 软件实板验证**（真实 Cortex-A9、DDR/Cache、PS 硬件定时中断与软件合成对象），**未驱动真实 ADC/PL/PWM 外设、电机本体或高压功率板**。严禁仅凭软件/SIL/PS-only 结果直接接入高压功率级；硬件过流/过压比较器（Trip Zone）、门极死区、电气隔离、并网认证、形式化 WCET 及 MISRA 外部签收必须独立完成。

---

## 配置与移植

安装快速开始中的 Python 依赖后，Windows 可双击 `DPCK_Studio.bat`。
也可以从仓库根目录启动 Studio，后面的离线设计命令沿用同一个终端。

**PowerShell**

```powershell
$env:PYTHONPATH = "tools"
python -m dpck_tools.studio
```

**Bash**

```sh
export PYTHONPATH=tools
python -m dpck_tools.studio
```

### 交叉编译

选择目标平台，按移植指南配置工具链和 SDK。

- [STM32G4 / F4 / H7](docs/porting/cortex_m.md) · Cortex-M4F 与 M7F 配置
- [Zynq-7000](docs/porting/zynq7000.md) · Cortex-A9 双核与 QEMU 验证
- [TI F28377S](docs/porting/f2837xs.md) · C2000 CGT、C2000Ware 和 CLA1

### 运行一个 PI 控制器

```c
#include "dpck.h"
#include <stdio.h>

int main(void)
{
    const dpc_pi_cfg_f32_t cfg = {
        .kp = 0.5f, .ki = 200.0f, .ts = 0.0001f,
        .out_min = -1.0f, .out_max = 1.0f
    };
    dpc_pi_f32_t pi;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_OK)
    {
        return 1;
    }
    const dpc_f32_t error = 1.0f - 0.5f;
    printf("%.3f\n", (double)dpc_pi_run_f32(&pi, error));
    return 0;
}
```

在启用 `MOD_PI` 的工程中链接 `dpck::dpck`，首拍输出为 `0.260`。实际控制环只初始化一次，
每 100 µs 更新一次误差，打印放在中断外。以下命令在设置过 `PYTHONPATH` 的终端中生成 2P2Z 配置。

```sh
python -m dpck_tools.design --kind 2p2z --name buck_vloop --fs 100000 --fc 400 --boost 60 --gain-db -33.6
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
