# DPCK · 数字电源与电机控制算法库

[![CI on main](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml?query=branch%3Amain)
[![Docs](https://img.shields.io/badge/docs-Power%20Lab-007d79)](https://mcoder-lab.github.io/DPCK/verification/power_lab/)
[![Release](https://img.shields.io/github/v/release/mcoder-lab/DPCK?label=release)](https://github.com/mcoder-lab/DPCK/releases)
[![License](https://img.shields.io/badge/license-Apache--2.0-345070)](LICENSE)

[English](README.md) · **简体中文**

**在 PC 上完成闭环仿真，再把同一套 C99 控制算法移植到 TI C2000、STM32 或 Zynq-7000。** 可以单独接入一个 PI 控制器，也可以从完整的变换器或电机驱动示例起步。应用程序负责采样和调度，控制环的状态由调用方提供，无需动态分配内存。

[运行仿真](#快速开始) · [接入 C 库](#接入-c-库) · [121 个模块](docs/manual/02_modules_catalog.md) · [42 个示例](#示例工程) · [Studio 与移植](#配置与移植) · [数值验证](#数值验证) · [在线文档](https://mcoder-lab.github.io/DPCK/)

## 输入跌落、负载加重，Buck 输出会偏离 12 V 多少？

以 48 V 转 12 V、采样频率 100 kHz 的 Buck 为例。仿真到 10 ms 时，输入跌至 43.2 V，负载电阻从 2 Ω 降至 1.6 Ω。到 20 ms 时，两者同时恢复。两次实验使用**同一份 C 语言 2P2Z 控制器代码**、同一个功率级模型和相同的 ADC 噪声序列，只改变整定得到的系数。

[![Buck 输出电压仿真。1 kHz 方案最低 10.42 V，最高 13.77 V。2.5 kHz 方案最低 10.90 V，最高 13.18 V。](docs/assets/buck-comparison.svg)](docs/assets/buck-comparison.svg)

提高峰值偏差的权重后，自动整定选中了交越频率更高的方案。最大输出偏差从 **14.72% 降到 9.79%**，代价是相位裕度变小，参考电压阶跃时的超调增大。

| 整定目标 | 最大输出偏差 | 最小相位裕度 | +0.1 V 阶跃超调 |
|---|---:|---:|---:|
| 各项等权 · 1 kHz | 14.72% | 67.57° | 15.86 mV |
| 峰值偏差权重 ×8 · 2.5 kHz | 9.79% | 31.85° | 27.78 mV |

两种方案的标称相位裕度目标均为 80°。左右图分别以扰动投入和撤除时刻为零点，取两种方案输出偏差最大的同一工况，电感 56.4 µH、电容 80 µF、PWM 延迟 1.5 拍。表中各指标分别取扫描中的最坏值。[模型、约束与评分方法](docs/verification/power_lab.md) · [多工况波特图](docs/assets/studio-bode.png)

## 快速开始

只需构建和安装算法库时，可直接跳到[接入 C 库](#接入-c-库)。

以下实验请使用 [main 分支](https://github.com/mcoder-lab/DPCK/tree/main)源码。源码和 Studio 版本为 **2.0.0**，[v1.6.0 发布包](https://github.com/mcoder-lab/DPCK/releases/tag/v1.6.0)尚未包含虚拟实验室。从 1.x 升级时，请先查看[旧版 M1/M2/M3 预设的迁移说明](CHANGELOG.md)。

准备 Python 3.10+、CMake 3.20+ 和本机 C 编译器。使用 MSVC 时请打开开发者 PowerShell。已有仓库可跳过前两行，在仓库根目录执行后续命令。

```sh
git clone https://github.com/mcoder-lab/DPCK.git
cd DPCK
python -m pip install -r tools/requirements-lab.txt
```

在当前终端设置一次 `PYTHONPATH`。Bash 用 `export PYTHONPATH=tools`，PowerShell 用 `$env:PYTHONPATH = "tools"`。第一条命令运行等权整定，第二条提高峰值偏差的权重。每次运行请指定尚不存在的输出目录。

```sh
python -m dpck_tools.lab --robust --out build/readme-buck
python -m dpck_tools.lab --robust --peak-weight 8 --out build/readme-peak
```

默认搜索 96 套候选参数，其中 9 套通过阶跃筛选，各自接受 85 个扰动工况和频域检查，最终 4 套满足全部约束。用 `tradeoffs.csv` 比较合格方案，查看 `stress-combined.csv` 中的波形，再从 `margins.csv` 找出裕度最小的工况。只有通过验收的方案才会生成 `buck_lab.h`。控制器输出的是**占空比增量**，使用时需要加上 `buck_duty_bias`。

<details>
<summary>运行另外三种拓扑的实验，或重新生成上方对比图</summary>

```sh
python -m dpck_tools.lab.power boost --out build/readme-boost
python -m dpck_tools.lab.power bidir --out build/readme-bidir
python -m dpck_tools.lab.power llc --out build/readme-llc
python tools/docs/plot_buck_readme.py build/readme-buck build/readme-peak --out build/buck-comparison.svg
```

每种拓扑默认测试 9 组 PI 增益，每组覆盖 9 种器件参数组合。整定通过后会导出 `power_pi.h`、标称波形和最坏工况波形。加 `--check` 可只复核指定增益。[半桥 LLC 实验](docs/assets/studio-llc.png)使用基波近似和输出包络模型，无法据此判断是否实现软开关。

</details>

## 接入 C 库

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
<summary>在 C 程序中接入 PI 控制器</summary>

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

</details>

## 示例工程

| 应用 | 可在 PC 上运行的工程 | 重点观察 |
|---|---|---|
| 电机与伺服 | [PMSM 双环 FOC](examples/host_foc_dual_loop/) · [电机套件](examples/host_motor_suite/) | 转速和电流响应、无感启动、弱磁扩速、参数辨识 |
| DC–DC 变换器 | [Buck 与扫频](examples/host_buck_sim/) · [变换器套件](examples/host_dcdc_suite/) | 预偏置启动、多相均流、轻载切相 |
| 储能与光伏 | [新能源套件](examples/host_energy_suite/) | 分段充电、电流换向、最大功率点跟踪 |
| 整流与逆变 | [PFC 与逆变套件](examples/host_pfc_dcac_suite/) | 并网锁相、低电压穿越、构网控制 |
| 实时调度 | [公共运行框架](examples/host_common_framework/) | 状态切换、多速率调度、参数更新、触发录波 |

## 配置与移植

安装 Tk 后，在已设置 `PYTHONPATH` 的终端运行 `python -m dpck_tools.studio`，Windows 也可双击 `DPCK_Studio.bat`。进入 **Buck 实验室 → 多目标整定**，先按默认权重运行，再将 **扰动偏差权重** 改为 8 重新运行，即可复现前面的对比。进入 **多拓扑实验室** 可整定 Boost、双向 Buck/Boost 和半桥 LLC。

在 **工程示例** 中选择目标芯片，查看依赖树并导出工程。Studio 会按平台筛选[示例目录](examples/catalog.json)，例如选择 F28377S 后显示 34 个示例。更新已有工程时，Studio 可更新算法库和构建清单，并保留 `src/` 下的应用代码。

[![Studio 选择 F28377S 全桥 LLC 工程，依赖树显示 14 项依赖均已就绪](docs/assets/studio-main.png)](docs/assets/studio-main.png)

通过 [Kconfig](docs/manual/03_configuration_and_integration.md) 选取要编译的模块。库中有 78 个模块提供双精度版本，另有两个 CLA1 内核。[分层架构](docs/assets/architecture-light.svg) · [C 接口示例](docs/manual/04_usage_examples.md) · [调试工具](docs/manual/05_examples_and_debug_tools.md)

| 目标平台 | [CI](.github/workflows/ci.yml) 验证内容 |
|---|---|
| [TI F28377S](docs/porting/f2837xs.md) | C28x CPU 与 CLA1 静态库、CCS 工程、RAM 测试镜像构建 |
| [STM32G4/F4/H7](docs/porting/cortex_m.md) | Cortex-M4F/M7F 交叉编译、Studio 导出工程编译 |
| [Zynq-7000](docs/porting/zynq7000.md) | CPU0 与 CPU1 构建、QEMU 上的 Cortex-A9 测试 |
| Windows 与 Linux | MSVC、GCC 和 Clang 主机测试、闭环仿真、Windows 上的 Studio 界面检查 |

[Zynq-7020 实板报告](docs/verification/zynq7020_ps_board.md)记录了 **v1.0.0** 基线在真实处理器上通过的 168 项软件测试，ADC 和 PWM 信号由软件合成。另一次 20 kHz 定时测试中，处理器完成了 100 万次中断，未出现积压。

仿真和交叉编译无法证明实际功率级或电机的表现，也无法给出开关损耗和最坏中断耗时。实机仍需验证时序、采样和独立硬件保护。

## 数值验证

全量主机配置对 `f32` 和 `f64` **每种精度执行 17,059,210 次检查**。上面的测试会生成 `numerics-f32.json` 和 `numerics-f64.json`。[用例和误差限](docs/verification/numerics.md) · [性能测试方法](docs/manual/08_performance_benchmarks.md)

| 单精度场景 | 已记录的结果 | 使用代价 |
|---|---|---|
| [双向电能分计](docs/verification/numerics.md#energy-error-budget)，+1000 W 和 −999 W 交替 100 万对，每拍 1 ms | 开启乘积补偿后，净电量绝对误差从 0.07251 J 降至 0.000366 J | 增加运算，复用原有状态 |
| [非均匀查表](docs/verification/numerics.md#相邻区间查询)，相邻区间往返 | Windows x86-64、GCC 8.1 下，缓存查询耗时中位数从 19.4 ns 降至 4.8 ns | 每路保存一个索引，频繁跨段时普通查询可能更快 |
| [滑窗 RMS](docs/verification/numerics.md#强脉冲后的滑窗-rms)，强脉冲过后测小信号 | 131,072 次检查中，超差次数从 129,024 降至 0 | 更新耗时为常数，读取时最多累加 64 项平方值 |

## 维护与应用

DPCK 由 [@mcoder-lab](https://github.com/mcoder-lab) 维护。据维护者反馈，已有多家企业在使用。如果方便，欢迎[分享集成经验](https://github.com/mcoder-lab/DPCK/issues/new?template=integration.yml)，写明目标平台、使用模块和验证阶段即可，企业名称可省略。

[贡献指南](CONTRIBUTING.md) · [报告问题](https://github.com/mcoder-lab/DPCK/issues) · [安全策略](SECURITY.md) · [MISRA C 偏离说明](docs/verification/misra_deviations.md) · [更新日志](CHANGELOG.md) · [Apache 2.0](LICENSE) · [NOTICE](NOTICE)
