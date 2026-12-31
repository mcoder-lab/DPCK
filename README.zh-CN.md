<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/banner-dark.svg">
  <img alt="DPCK — Digital Power Conversion Kit" src="docs/assets/banner-light.svg" width="100%">
</picture>

[![CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml)
[![Docs](https://img.shields.io/badge/docs-在线文档站-009688.svg)](https://mcoder-lab.github.io/DPCK/)
[![Release](https://img.shields.io/github/v/release/mcoder-lab/DPCK?sort=semver)](https://github.com/mcoder-lab/DPCK/releases)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Standard](https://img.shields.io/badge/C-99%20%7C%20MISRA%20C%3A2012%20target-00599C.svg)](docs/verification/misra_deviations.md)
[![Targets](https://img.shields.io/badge/targets-F28377S%20%7C%20Zynq--7000%20%7C%20STM32%20Cortex--M%20%7C%20Host-2ea44f.svg)](#实测性能与跨平台验证)

[English](README.md) · **简体中文**

</div>

---

## 为什么选择 DPCK？

从同步 Buck 到三相逆变器，从 PMSM 矢量控制到工业伺服，工程师反复用到补偿器、观测器、调制与故障保护。把控制器从 PC 移到 MCU 或 DSP 时，如果连控制逻辑也重写了，波形一变，就很难判断差异来自算法、采样还是硬件。

**DPCK 让仿真与固件共用同一套 C99 控制代码。** 应用负责采样和调度，控制器在调用方提供的内存中更新状态，输出占空比等控制指令。通过 Kconfig 可单独选用一个 PI，也可配置整套闭环，目标覆盖 **TI C2000、STM32 Cortex-M、Zynq-7000 和 PC**。

**DPCK 2.1.0** · [125 个模块](docs/manual/02_modules_catalog.md) · [43 个示例](examples/catalog.json) · [虚拟电源实验室](#虚拟电源实验室) · [数值验证](#数值验证) · [快速开始](#快速开始)

| 维度 | DPCK | 芯片厂商 SDK · [TI](https://www.ti.com/tool/C2000WARE-DIGITALPOWER-SDK) / [ST](https://www.st.com/en/embedded-software/x-cube-mcsdk.html) / [NXP](https://mcuxpresso.nxp.com/mcuxsdk/latest/introduction/README.html) | 通用 DSP 库 · [CMSIS-DSP](https://github.com/ARM-software/CMSIS-DSP) |
|---|---|---|---|
| **可移植性** | 同一份 C99 控制代码跨 MCU、DSP、SoC 与 PC 仿真 | 按芯片系列提供外设驱动和板级示例 | 针对 Arm Cortex-M 和 Cortex-A 优化的算子 |
| **应用覆盖** | 21 个电源与储能应用、8 个电机与伺服应用、83 个 L1/L2 模块 | 如 TI 数字电源、STM32 电机控制和 NXP 板级支持 | 滤波、变换、统计和向量运算 |
| **实时内存** | 调用方持有状态，控制环不分配堆内存，初始化与逐拍计算分离 | 外设配置、中断和板级集成 | 状态与缓冲区要求随函数而定 |
| **数值精度** | f32、79 个模块提供 f64 版本，支持 Q15/Q31、POLY 和 TMU0 | 针对芯片提供数学库与硬件加速 | 浮点和定点算子 |
| **工程导出** | Studio 解析依赖，导出 CCS、Vitis、STM32 或 CMake 工程 | TI powerSUITE、ST Motor Control Workbench 和厂商 IDE | 按需将函数库链接到工程中 |

---

## 四层单向架构

DPCK 严格遵循 **L3 → L2 → L1 → L0** 单向依赖约束（由 CI 中的 `tools/ci/check_tree.py` 自动守护），所有芯片指令集与编译器差异均隔离在 `L0` 与 `port/` 中。

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/architecture-dark.svg">
    <img alt="DPCK 四层单向架构图" src="docs/assets/architecture-light.svg" width="100%">
  </picture>
</p>

**2.1.0 新增**多相可编程 CV/CC 同步 Buck 直流源（`APP_BUCK_CVCC` 与 `CLA_MOD_BUCK_CVCC`）、抗毛刺无漂移均值滤波（`MOD_GLITCH_MAVG`）、零停机诊断邮箱（`MOD_DIAG_MAILBOX`）以及内聚硅片级驱动的 F28377S 50 kHz CLA1 真机实战工程。125 个可裁剪模块中，L1 有 25 个，L2 有 58 个，L3 有 39 个，另有 3 个 CLA1 内核。

<details>
<summary><strong>展开查看全部 125 个可裁剪模块（L1 – L3 &amp; CLA1）</strong></summary>

| 层级 | 目录 | 模块与亮点 |
|---|---|---|
| **L0 核心与移植** | `include/L0/core/` · `port/` | 统一 `dpc_f32_t` / `dpc_f64_t` / `dpc_q15_t` / `dpc_q31_t` ABI、非有限值与次正规数保护、RAMFUNC/FASTDATA 段宏、内存屏障、内联 `POLY`/`TMU0`/`VFPv3` 数学后端、版本号与配置 SHA-256 |
| **L1 数学与 DSP（25）** | `include/L1/{math,dsp}/` | 角度回绕、内联 `sincos`、快速数学、1D/2D 查表、3×3 矩阵、Horner 多项式、Welford 统计、零浮点 Q15/Q31 `dpc_qmath` · Clarke/Park、LPF1/HPF1、DF2T Biquad、FIR、滑动平均、**三点中值抗毛刺无漂移均值**、中值、微分、积分、Goertzel、SDFT、对称分量、一维卡尔曼 |
| **L2 控制与电力电子（58）** | `include/L2/{ctrl,pe}/` | PI / PI-Q31 / 2DOF PID / 2P2Z / 3P3Z / PR / Notch（均支持无扰在线改参 `update_cfg`）/ 重复 / ADRC / SMC / 无差拍 / 前馈 / 增益调度 / 斜坡 / S 曲线 / 软启动 / 正弦发生 · SRF/SOGI/DSOGI/DDSRF-PLL、SOGI-FLL、ATO、SMO、磁链、EKF、Luenberger、DOB、FRA、继电自整定 · SVPWM/Q15、SPWM、DPWM、THI、过调制、死区补偿、SPS/EPS、PFM、交错、Burst、最小脉宽、抖频 · ADC 标定、RMS、功率、电能、THD、NTC、过零、I²t、降额、合理性校验、阈值与故障锁存 |
| **L3 框架与应用（39）** | `include/L3/app/` | **公共框架（7）** FSM、RateDiv、ParamShadow、Seq、Scope、**DiagMailbox 零停机诊断**、AppCommon · **DC-DC（11）** Buck、同步 Boost、交错 Buck、**多相可编程 CV/CC 同步 Buck**、FSBB、PSFB、DAB-SPS、DAB-EPS、半桥 LLC、**全桥 LLC（PFM+PSM+半桥切模+SR）**、**双向 CLLC（换向消磁）** · **PFC / 整流（4）** Boost、图腾柱、三电平 Vienna、**三相双向 AFE（SVPWM 四象限回馈）** · **DC-AC（3）** 单相逆变、三相并网、构网型 VSG PCS · **新能源（3）** MPPT、电池充电器、双向 DC-DC · **电机与伺服（8+3）** 编码器/霍尔/SMO/MTPA+弱磁/HFI FOC、三环位置伺服、六步 BLDC、参数自辨识、FOC 电流环与编码器/霍尔传感 |
| **TI CLA1 实时核（3）** | `include/L2/` · `include/L3/` | C28x CLA1 协处理器内核包含 `CLA_MOD_PI`、`CLA_MOD_FOC_CURRENT` 与 `CLA_MOD_BUCK_CVCC` |

</details>

---

## 可视化配置与一键工程导出（`DPCK Studio`）

**DPCK Studio 2.1** 集成示例选择、Kconfig 裁剪、编译验证和工程导出。选择平台后，先查看 L3 → L2 → L1 依赖树，再决定按示例重新配置，还是保留已有模块并补齐依赖。选择 F28377S 后会显示 35 个示例，下面是全桥 LLC 工程。

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/workflow-export-dark.svg">
    <img alt="DPCK Studio 可视化配置与一键导出流程" src="docs/assets/workflow-export-light.svg" width="100%">
  </picture>
</p>

<table align="center">
  <tr>
    <td align="center" width="52%">
      <a href="docs/assets/studio-main.png"><img src="docs/assets/studio-main.png" alt="Studio · 全桥 LLC 的 14 项依赖已就绪" width="100%"></a>
      <br>
      <sub><b>Studio · 全桥 LLC 的 14 项依赖已就绪</b></sub>
    </td>
    <td align="center" width="48%">
      <a href="docs/assets/studio-guiconfig.png"><img src="docs/assets/studio-guiconfig.png" alt="guiconfig · DC–DC 模块裁剪" width="100%"></a>
      <br>
      <sub><b>guiconfig · DC–DC 模块裁剪</b></sub>
    </td>
  </tr>
</table>

已有 9 套板级示例面向 F28377S 和 Zynq-7000。更新已有 Studio 工程时，可保留 `src/` 下的应用代码，更新算法库和构建清单。[配置与集成](docs/manual/03_configuration_and_integration.md) · [示例与调试工具](docs/manual/05_examples_and_debug_tools.md)

<details>
<summary><strong>查看电源、电机与实时调度的主机示例</strong></summary>

| 应用 | 可在 PC 上运行的工程 | 重点观察 |
|---|---|---|
| 电机与伺服 | [PMSM 双环 FOC](examples/host_foc_dual_loop/) · [电机套件](examples/host_motor_suite/) | 转速和电流响应、无感启动、弱磁扩速、参数辨识 |
| DC–DC 变换器 | [Buck 与扫频](examples/host_buck_sim/) · [变换器套件](examples/host_dcdc_suite/) | 预偏置启动、多相均流、轻载切相 |
| 储能与光伏 | [新能源套件](examples/host_energy_suite/) | 分段充电、电流换向、最大功率点跟踪 |
| 整流与逆变 | [PFC 与逆变套件](examples/host_pfc_dcac_suite/) | 并网锁相、低电压穿越、构网控制 |
| 实时调度 | [公共运行框架](examples/host_common_framework/) | 状态切换、多速率调度、参数更新、触发录波 |

</details>

### 虚拟电源实验室

**当输入电压跌落、负载同时加重时，12 V 输出会偏离多少？** 在 10 ms 时，输入从 48 V 降到 43.2 V，负载电阻从 2 Ω 降到 1.6 Ω，20 ms 时二者恢复。两次仿真使用同一份 C 语言 2P2Z 控制器、100 kHz 采样频率、功率级模型和 ADC 噪声序列，仅改变补偿器系数。

[![Buck 输出电压仿真。1 kHz 方案最低 10.42 V，最高 13.77 V。2.5 kHz 方案最低 10.90 V，最高 13.18 V。](docs/assets/buck-comparison.svg)](docs/assets/buck-comparison.svg)

Buck 实验室从 96 套候选参数中筛出 9 套通过阶跃测试的方案，每套再接受 85 个扰动工况和频域检查，最终 4 套合格。把扰动偏差权重提高到 8 后，最大偏差从 **14.72% 降至 9.79%**，代价是最小相位裕度降低、参考阶跃超调增大。

| 整定目标 | 最大输出偏差 | 最小相位裕度 | +0.1 V 阶跃超调 |
|---|---:|---:|---:|
| 各项等权 · 1 kHz | 14.72% | 67.57° | 15.86 mV |
| 峰值偏差权重 ×8 · 2.5 kHz | 9.79% | 31.85° | 27.78 mV |

两种方案的标称相位裕度目标均为 80°。左右图分别以扰动投入和撤除时刻为零点，取两种方案输出偏差最大的同一工况，电感 56.4 µH、电容 80 µF、PWM 延迟 1.5 拍。表中各指标分别取扫描中的最坏值。[模型、约束与评分方法](docs/verification/power_lab.md)

**同步 Boost、双向 Buck/Boost 和半桥 LLC** 各自默认扫描 9 组 PI 增益与 9 组器件参数组合。可先复核最坏工况波形，再导出合格方案的 C 配置。半桥 LLC 使用包络模型，不能据此判断软开关。

<table align="center">
  <tr>
    <td align="center" width="52%">
      <a href="docs/assets/studio-bode.png"><img src="docs/assets/studio-bode.png" alt="Buck · 多工况波特图与稳定裕度" width="100%"></a>
      <br>
      <sub><b>Buck · 多工况波特图与稳定裕度</b></sub>
    </td>
    <td align="center" width="48%">
      <a href="docs/assets/studio-llc.png"><img src="docs/assets/studio-llc.png" alt="半桥 LLC · PI 整定与波形复核" width="100%"></a>
      <br>
      <sub><b>半桥 LLC · PI 整定与波形复核</b></sub>
    </td>
  </tr>
</table>

---

## 实测性能与跨平台验证

左侧是 DPCK 2.0.0 在 Windows x86-64 上两种数学后端的计时，右侧是 **v1.0.0 的 Zynq-7020 处理器实测**。主机耗时无法推算目标板的最坏中断执行时间。

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/benchmark-speedup-dark.svg">
    <img alt="DPCK 内联多项式加速比与 Zynq-7020 实板性能数据" src="docs/assets/benchmark-speedup-light.svg" width="100%">
  </picture>
</p>

两套构建使用 GCC 8.1、Release `-O3` 和 `host_all_defconfig`，仅切换三角函数后端。两种后端交替运行[基准程序](benchmark/bench_all_modules.c)各七轮，以每次调用耗时的中位数计算加速比。[原始数据与迭代次数](docs/assets/benchmark-v2.0.0.csv)

| 目标平台 | 工具链 / 环境 | 状态 | 实测证据 |
|---|---|---|---|
| **Xilinx Zynq-7020 实板（v1.0.0，仅 PS）** | Vitis 2021.1 ARM GCC 10.2（Cortex-A9 VFPv3，666.7 MHz） | **168/168 PASS** | PI `39.09 ns`、FOC `540.71 ns`、20 kHz 100 万中断 0 超期、双核 DDR 竞争 PASS（[实板报告](docs/verification/zynq7020_ps_board.md)） |
| **Linux** | GCC 13 / Clang 18 | [CI](.github/workflows/ci.yml) | 覆盖率、ASan/UBSan、主机测试和闭环仿真 |
| **Windows** | MSVC 2022 | [CI](.github/workflows/ci.yml) | C/C++ 构建、数值回归和 Studio 界面测试 |
| **Zynq-7000** | Arm GCC / QEMU | [CI](.github/workflows/ci.yml) | CPU0 与 CPU1 静态库、QEMU 上的 Cortex-A9 测试 |
| **STM32G4 / F4 / H7** | Arm GCC · M4F / M7F | [CI](.github/workflows/ci.yml) | 交叉编译和 Studio 导出工程构建 |
| **TI F28377S** | C2000 CGT · C28x / CLA1 | [CI](.github/workflows/ci.yml) | CPU 与 CLA1 库、CCS 工程和 RAM 测试镜像构建 |

> [!IMPORTANT]
> DPCK 输出控制指令与软件故障标志。Zynq-7020 实测使用真实处理器与硬件定时器，ADC 和 PWM 信号由软件合成。实际功率级上电前仍需验证时序、采样、驱动与独立硬件保护。

### 数值验证

全量主机配置对 `f32` 和 `f64` **每种精度执行 17,059,210 次检查**。[快速开始](#快速开始)中的主机测试会生成 `numerics-f32.json` 和 `numerics-f64.json`。[用例和误差限](docs/verification/numerics.md) · [性能测试方法](docs/manual/08_performance_benchmarks.md)

| 单精度场景 | 已记录的结果 | 使用代价 |
|---|---|---|
| [双向电能分计](docs/verification/numerics.md#energy-error-budget)，+1000 W 和 −999 W 交替 100 万对，每拍 1 ms | 开启乘积补偿后，净电量绝对误差从 0.07251 J 降至 0.000366 J | 增加运算，复用原有状态 |
| [非均匀查表](docs/verification/numerics.md#相邻区间查询)，相邻区间往返 | Windows x86-64、GCC 8.1 下，缓存查询耗时中位数从 19.4 ns 降至 4.8 ns | 每路保存一个索引，频繁跨段时普通查询可能更快 |
| [滑窗 RMS](docs/verification/numerics.md#强脉冲后的滑窗-rms)，强脉冲过后测小信号 | 131,072 次检查中，超差次数从 129,024 降至 0 | 更新耗时为常数，读取时最多累加 64 项平方值 |

---

## 快速开始

### 1. 启动 DPCK Studio

Studio、实验室和示例都在 **2.1.0** 完整源码中。从[发布页](https://github.com/mcoder-lab/DPCK/releases)下载时请选择 `dpck-v2.1.0-src.zip`，四个平台包用于固件集成。已有源码时可跳过前两行。从 1.x 升级时请替换 M1/M2/M3 旧预设，查看[霍尔映射、故障位与 PWM 许可变更](CHANGELOG.md)。

准备 Python 3.10+ 和 Tk。运行仿真还需要 CMake 3.20+ 和本机 C 编译器，使用 MSVC 时请打开开发者 PowerShell。

```sh
git clone https://github.com/mcoder-lab/DPCK.git
cd DPCK
python -m pip install -r tools/requirements-lab.txt
```

Windows 可双击 **`DPCK_Studio.bat`** 启动。使用终端时，Bash 执行 `export PYTHONPATH=tools`，PowerShell 执行 `$env:PYTHONPATH = "tools"`，然后运行 `python -m dpck_tools.studio`。

打开 **Buck 实验室 → 多目标整定**，先按默认参数运行，再将 **扰动偏差权重** 改为 8。命令行复现时，保持上述 `PYTHONPATH` 设置，每次使用尚不存在的输出目录。

```sh
python -m dpck_tools.lab --robust --out build/readme-buck
python -m dpck_tools.lab --robust --peak-weight 8 --out build/readme-peak
```

在 `tradeoffs.csv`、`stress-combined.csv` 和 `margins.csv` 中查看合格方案、联合扰动波形与裕度。通过验收后生成的 `buck_lab.h` 对应控制器输出**占空比增量**，使用时需加上 `buck_duty_bias`。其他三种 PI 整定可在 **多拓扑实验室** 中运行。

<details>
<summary>运行另外三种拓扑的实验，或重新生成上方对比图</summary>

```sh
python -m dpck_tools.lab.power boost --out build/readme-boost
python -m dpck_tools.lab.power bidir --out build/readme-bidir
python -m dpck_tools.lab.power llc --out build/readme-llc
python tools/docs/plot_buck_readme.py build/readme-buck build/readme-peak --out build/buck-comparison.svg
```

</details>

### 2. CMake 命令行构建与测试

如果跳过了实验室，先在仓库根目录运行 `python -m pip install -r tools/requirements.txt`。以下主机构建需要 Python 3.10+、CMake 3.20+、Ninja 以及支持 C99 和 C++11 的编译器。

```sh
cmake -S . -B build/readme-host -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/readme-host --parallel 4
ctest --test-dir build/readme-host --output-on-failure --no-tests=error
python tools/ci/numerics_report.py --summary build/readme-host
cmake --install build/readme-host --prefix build/dpck-install
```

<details>
<summary>运行独立的 Buck 闭环示例</summary>

示例通过 `find_package(dpck CONFIG REQUIRED)` 查找安装好的库，并链接 `dpck::dpck`。

```sh
cmake -S examples/host_buck_sim -B build/readme-buck_sim -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/readme-buck_sim
./build/readme-buck_sim/dpck_host_buck_sim build/readme-buck_sim
```

预期可看到 `final Vout = 12.0000 V` 和 32 个扫频点。这个示例采用带电流反馈的双环控制，上方的[补偿器整定实验](docs/verification/design_and_bindings.md#buck-lab)研究的是电压单环。

</details>

<details>
<summary>运行 PMSM 双环 FOC 仿真，查看启动波形</summary>

安装库后，按[快速开始](#快速开始)设置 `PYTHONPATH`。示例在 150 ms 时把转速指令从 60 rad/s 提高到 100 rad/s。

```sh
cmake -S examples/host_foc_dual_loop -B build/readme-foc -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/readme-foc
./build/readme-foc/dpck_host_foc_dual_loop build/readme-foc
python -m dpck_tools.debug scope build/readme-foc/foc_scope.dpck --ch-names "Speed_rad_s,Iq_A,Id_A" --out-html build/readme-foc/foc_scope.html
```

用浏览器离线打开 `build/readme-foc/foc_scope.html`。录波文件记录了启动阶段的 256 个采样点，可查看转速和 d、q 轴电流。终端显示的是变更指令后、仿真到 300 ms 时的最终转速。

</details>

<details>
<summary>交叉编译 STM32、Zynq-7000 或 TI F28377S 工程</summary>

在仓库根目录执行目标平台对应的命令。先准备 [Arm Cortex-M](docs/porting/cortex_m.md) 或 [Zynq](docs/porting/zynq7000.md) 工具链。使用 [TI C2000](docs/porting/f2837xs.md) 时，将示例路径替换为本机安装目录。

```sh
cmake -S . -B build/stm32g4 -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=cortex_m4f_all_defconfig -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m4f-none-eabi.cmake
cmake --build build/stm32g4

cmake -S . -B build/stm32h7 -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=cortex_m7f_all_defconfig -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m7f-none-eabi.cmake
cmake --build build/stm32h7

cmake -S . -B build/zynq-cpu0 -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=zynq7000_cpu0_all_defconfig -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error

cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_all_defconfig -DTI_CGT_ROOT="C:/ti/ti-cgt-c2000" -DC2000WARE_ROOT="C:/ti/c2000ware"
cmake --build build/f2837xs
```

</details>

### 3. 最小 C99 示例与离线补偿器设计

启用 `MOD_PI` 并链接 `dpck::dpck`。首次调用输出 `0.260`。在固件中只需初始化一次，按配置每 100 µs 更新一次误差。打印应放在中断之外。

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

在同一终端运行离线设计工具，生成 Type II 补偿器的 C99 配置。

```sh
python -m dpck_tools.design --kind 2p2z --fs 100000 --fc 2000 --boost 45 --gain-db -20
```

---

## 文档导航

- **在线文档站** · [https://mcoder-lab.github.io/DPCK/](https://mcoder-lab.github.io/DPCK/) · [本地文档总入口](docs/index.md)
- **用户手册** · [架构原则](docs/manual/01_architecture.md) · [模块全览](docs/manual/02_modules_catalog.md) · [配置与集成](docs/manual/03_configuration_and_integration.md) · [C 编程实战](docs/manual/04_usage_examples.md) · [示例与调试](docs/manual/05_examples_and_debug_tools.md) · [L1/L2 算法详解](docs/manual/06_l1_l2_algorithm_reference.md) · [L3 应用详解](docs/manual/07_l3_application_reference.md) · [性能基准](docs/manual/08_performance_benchmarks.md)
- **平台移植与验证** · [ARM Cortex-M (STM32) 移植](docs/porting/cortex_m.md) · [Zynq-7000 移植](docs/porting/zynq7000.md) · [F28377S 移植](docs/porting/f2837xs.md) · [Zynq-7020 实板报告](docs/verification/zynq7020_ps_board.md) · [离线设计与 Python 仿真](docs/verification/design_and_bindings.md) · [MISRA 偏离台账](docs/verification/misra_deviations.md)
- **工程规范与策略** · [设计决策 D1–D14](docs/spec/DPCK_Decisions.md) · [C99 编码规范](docs/spec/DPCK_Coding_Standard.md) · [Kconfig 体系规范](docs/spec/DPCK_Kconfig.md) · [安全策略](SECURITY.md) · [更新日志](CHANGELOG.md)
- **实验室与数值验证** · [虚拟电源实验室](docs/verification/power_lab.md) · [精度与误差限](docs/verification/numerics.md) · [Buck 阶跃响应](docs/assets/studio-buck-lab.png) · [联合扰动](docs/assets/studio-buck-stress.png)

---

## 联系作者、参与贡献与开源协议

DPCK 由 [@mcoder-lab](https://github.com/mcoder-lab) 维护。据维护者反馈，已有多家企业在使用。如果方便，欢迎[分享集成经验](https://github.com/mcoder-lab/DPCK/issues/new?template=integration.yml)，写明目标平台、使用模块和验证阶段即可，企业名称可省略。

[贡献指南](CONTRIBUTING.md) · [报告问题](https://github.com/mcoder-lab/DPCK/issues) · [安全策略](SECURITY.md) · [MISRA C 偏离说明](docs/verification/misra_deviations.md) · [更新日志](CHANGELOG.md) · [Apache 2.0](LICENSE) · [NOTICE](NOTICE)
