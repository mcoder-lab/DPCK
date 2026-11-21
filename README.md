# DPCK（Digital Power Conversion Kit）v1.5.0

> **版本**：`v1.5.0` · **许可证**：Apache-2.0 · **标准**：C99（目标兼容 MISRA C:2012）

**DPCK** 是面向数字电源（DC-DC / AC-DC / DC-AC / 新能源储能）与电机伺服（PMSM FOC / MTPA 弱磁 / 工业伺服 / HFI 无感 / BLDC）的跨平台 **C99 实时算法库**。全库零动态内存分配、面向硬实时中断确定性设计、单一 Kconfig + `modules.json` 配置源驱动按需裁剪，提供 `f32` 主源、自动镜像 `f64` 与零浮点 Q15/Q31 定点核心核。

> **用户手册与详解**：
> [1. 架构原则](docs/manual/01_architecture.md) ·
> [2. 模块全览](docs/manual/02_modules_catalog.md) ·
> [3. 配置集成](docs/manual/03_configuration_and_integration.md) ·
> [4. 编程实战](docs/manual/04_usage_examples.md) ·
> [5. 示例与调试](docs/manual/05_examples_and_debug_tools.md) ·
> [6. L1/L2 算法详解](docs/manual/06_l1_l2_algorithm_reference.md) ·
> [7. L3 应用详解](docs/manual/07_l3_application_reference.md) ·
> [9. 性能基准](docs/manual/08_performance_benchmarks.md)
>
> **更多入口**：[文档总导航](docs/INDEX.md) · [更新日志](CHANGELOG.md) · [Zynq-7020 实板报告](docs/verification/zynq7020_ps_board.md) · [离线设计与仿真](docs/verification/design_and_bindings.md)

---

## 核心能力一览

| 层级 | 目录 | 内容概览 |
|---|---|---|
| **L0 核心与移植层** | `include/L0/core` · `src/L0/core` · `port/` | ABI、非有限值/次正规数数值保护、内联数学后端（`libm` / 多项式 / VFPv3 / TMU0 原生 `sincos`）、内存屏障、版本与配置 SHA-256 哈希 |
| **L1 基础算法（24 模块）** | `include/L1/{math,dsp}` · `src/L1/` | 数学/三角/查表/多项式/矩阵/Welford 统计/Q15-Q31 定点核（`MOD_QMATH`）；Clarke/Park、LPF1/HPF1、Biquad、FIR、滑动平均、中值、Goertzel/SDFT、对称分量 |
| **L2 通用控制与电力电子（58 模块）** | `include/L2/{ctrl,pe}` · `src/L2/` | PI/PI-Q31/2DOF PID/2P2Z/3P3Z/PR/Notch（均支持无扰在线改参 `update_cfg`）/重复/ADRC/SMC/无差拍/斜坡/S曲线/软启动；SOGI/SRF/DSOGI/DDSRF-PLL、ATO/SMO/Flux/EKF/DOB/FRA；SVPWM/SVPWM-Q15/SPWM/DPWM/THI/过调制/死区/SPS/EPS/PFM/交错/Burst/Dither；ADC/RMS/功率/电能/THD/NTC/I²t/故障锁存 |
| **L3 公共框架与应用（6 + 24）** | `include/L3/app/` · `src/L3/app/` | 公共运行框架（FSM、RateDiv、ParamShadow、Seq、Scope、统一生命周期与故障契约 `AppCommon`）；16 个电源与新能源应用（DC-DC 7 / PFC 3 / DC-AC 3 / 新能源 3）与 8 个电机及伺服应用（编码器/霍尔/SMO/MTPA+弱磁/HFI 无感融合 FOC、三环伺服、BLDC 六步、参数辨识） |
| **离线工具与绑定** | `tools/` · `bindings/python/` | Kconfig 配置、`modules.json` SSOT 同步与 CCS/Vitis 源码导出、纯 Python 补偿器综合（`dpck_tools.design`）、Python `ctypes` 实时联合仿真、23 模块性能基准与 CHM 手册打包 |

---

## 目标平台与验证矩阵（v1.5.0）

| 目标平台 | 工具链 / 环境 | 验证状态 | 关键证据 |
|---|---|---|---|
| **Xilinx Zynq-7020 真实开发板（PS-only）** | Vitis 2021.1 ARM GCC 10.2（Cortex-A9 hard-float VFPv3） | **实板 PASS（168/168）** | PI `39.09 ns`、FOC `540.71 ns`、20 kHz 100 万中断 0 超期、双核 DDR 竞争 PASS（基线 `4525081`，见 [实板报告](docs/verification/zynq7020_ps_board.md)） |
| **Host Windows (GCC)** | MinGW GCC 8.1.0（`-Werror` + 浮点陷阱 + `DEBUG_ASSERT=1`） | **109/109 CTest PASS** | 全量 117 模块（82 L1/L2 + 6+24 L3 + Q15/Q31 + f64）+ 非理想硬件效应 SIL + 内联 `POLY` 提速 **27.5×** |
| **Host Windows (MSVC)** | Visual Studio 2019（`/std:c11 /W4 /WX /fp:strict`） | **全量 PASS** | 全量严格 C11/C99 编译与单元测试零警告通过 |
| **Zynq-7000 裸机（ARMv7-A）** | Vitis 2021.1 `arm-none-eabi-gcc 10.2` + `xsct` | **全量编译 + Vitis 工程 PASS** | 全量 117 模块 + f64 `libdpck.a`（`data=0, bss=0`）、`dpck_zynq_pil.elf` 与 `dpck_zynq7020_demo.elf` 编译通过 |
| **TI F28377S (C28x + TMU0 + CLA1)** | TI C2000 CGT 25.11.1.LTS（`--emit_warnings_as_errors`） | **全量编译 + 独立 CCS 12.8.0 工程 PASS** | 全量 117 模块（含 Q15/Q31 与内联 TMU0）零警告编链通过，自包含 `dpck_f28377s_demo.out`（零外链、零 C2000Ware 依赖） |

> **工程安全声明**：以上 Zynq-7020 实板验收属于 **PS-only 软件上板验收**（真实 Cortex-A9、DDR/Cache、PS 硬件定时中断与软件合成对象），**未运行真实 ADC/PL/PWM 外设、电机或高压功率板**。DPCK 仅计算控制命令与软件许可，**严禁仅凭软件/SIL/PS-only 通过直接接入高压功率级**；真实功率硬件安全联锁、Trip Zone、死区、ZVS、并网认证、形式化 WCET 及 MISRA 外部签收必须独立完成。

---

## 快速开始

需要 **Python 3.10+** 与 **CMake 3.20+**。以 `include/` 为头文件搜索根，使用 `#include "dpck.h"` 或 `#include "L2/ctrl/controller/dpc_pi.h"`，并将构建目录的 `generated/` 加入包含路径（存放 Kconfig 生成的 `L0/core/dpc_autoconf.h`）。

### 1. 安装 Python 依赖并运行主机测试

```sh
python -m pip install -r tools/requirements.txt
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_m3_defconfig
cmake --build build/host --config Release
ctest --test-dir build/host -C Release --output-on-failure --no-tests=error
```

Windows 使用 MinGW 时可追加 `-G "MinGW Makefiles"`；如需全量 79 模块 + L3 + 覆盖率回归，运行：

```sh
python -B tools/ci/check_b8_release.py --target host-full --generator "MinGW Makefiles" --coverage
```

### 2. 交叉编译（Zynq-7000 / TI F28377S）

```sh
# Zynq-7000 CPU0（支持 QEMU 仿真）
cmake -S . -B build/zynq-cpu0 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=zynq7000_cpu0_m3_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error

# TI F28377S（C28x + CLA1，设置 TI_CGT_ROOT 与可选 C2000WARE_ROOT）
cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_m3_defconfig
cmake --build build/f2837xs
```

详细说明见 [Zynq-7000 移植指南](docs/porting/zynq7000.md) 与 [F28377S 移植指南](docs/porting/f2837xs.md)。

---

## 配置与源码导出

DPCK 以 **Kconfig** 为唯一配置源，禁止手工编辑自动生成的 `dpc_autoconf.h`。`DPC_DEFCONFIG` 选择 `configs/` 内预设，`DPC_CONFIG_FILE` 可指向外部配置文件；不同目标平台请使用独立构建目录。

### 交互式裁剪配置

```sh
cmake -S . -B build/host -DDPC_DEFCONFIG=host_m3_defconfig
cmake --build build/host --target guiconfig      # 或 menuconfig
cmake --build build/host --target exportdefconfig # 安全输出至 build/host/exported_defconfig
```

> `exportdefconfig` 不会修改仓库预设；`savedefconfig` 会回写当前种子文件，请确认后再执行。菜单结构与依赖约束见 [Kconfig 配置指南](docs/spec/DPCK_Kconfig.md)。

### 一键导出至 CCS / Vitis 工程

```sh
python tools/export/dpc_export.py -c configs/f2837xs_m3_defconfig -o build/export-f2837xs
python tools/export/dpc_export.py -c configs/zynq7000_cpu0_m3_defconfig -o build/export-zynq
```

导出目录自包含 `include/`（含 `L0/core/dpc_autoconf.h`）、按需筛选的源码、`dpc_sources.txt` / `dpc_sources_cla.txt` 清单及 `LICENSE` / `NOTICE`。CMake 工程亦支持 `cmake --install` 后通过 `find_package(dpck CONFIG REQUIRED)` 链接 `dpck::dpck`。

---

## 离线补偿器设计、手册与发布打包

```sh
# 1. 离线综合 Buck Type II (2P2Z) 补偿器并生成 C99 结构体代码
PYTHONPATH=tools python -m dpck_tools.design type2 --fs 100000 --fc 2000 --pm 55 --gain-db -20 --phase-deg -140 --emit-c

# 2. 生成 Windows 离线 CHM 技术参考手册（需安装 HTML Help Workshop）
python -B tools/docs/build_chm.py

# 3. 一键生成正式发布包（源码包、Zynq/F28377S 导出包、CHM 手册与 SHA256SUMS）
python -B tools/release/make_release.py
```

---

## 质量门禁与代码规范

```sh
python -B tools/ci/check_tree.py                   # 编码、头文件镜像、单向分层依赖
python -B tools/ci/check_code_style.py --check     # 120 列宽与结构体 /**< 注释对齐
python -B tools/codegen/gen_precision.py --check   # f32 -> f64 镜像一致性
python -B tools/ci/check_development_plan.py       # 79 模块台账与 B0-B8 文档一致
python -B -m unittest discover -s tools/ci -p "test_*.py"
```

更多文档与维护者开发规范请参阅 [文档总导航](docs/INDEX.md)、[工程规范](docs/spec/DPCK_Decisions.md)、[开发路线归档](docs/development/l0_l2_roadmap.md) 与 [MISRA C:2012 偏离台账](docs/verification/misra_deviations.md)。
