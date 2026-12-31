# DPCK — Digital Power Conversion Kit (v2.1.0)

<p align="center">
  <img alt="DPCK — Digital Power Conversion Kit" src="assets/banner-light.svg" width="100%">
</p>

欢迎查阅 **DPCK（Digital Power Conversion Kit）** 官方技术文档。DPCK 是一套面向数字电源（DC-DC / PFC / 逆变 / 储能 PCS）与电机伺服（PMSM FOC / 工业三环伺服 / BLDC）的**跨平台、零动态内存分配、纯 C99 硬实时控制算法库**，原生支持 **TI TMS320F28377S (C28x + CLA1)**、**Xilinx Zynq-7000 (Cortex-A9)**、**ARM Cortex-M (STM32G4 / F4 / H7)** 与 **PC 主机仿真**。

## 选择下载包

在 [DPCK 2.0.0 发布页](https://github.com/mcoder-lab/DPCK/releases/tag/v2.0.0)下载 `dpck-v2.0.0-src.zip`，即可获得 Studio、虚拟电源实验室、示例和完整的 C 库。已有固件工程可选择 F2837xS、Cortex-M4F、Cortex-M7F 或 Zynq-7000 的预配置源码包。升级前请查看[迁移说明](https://github.com/mcoder-lab/DPCK/blob/v2.0.0/CHANGELOG.md)。

## 用 DPCK Studio 导出第一个工程

首次使用请先[安装工具依赖](manual/03_configuration_and_integration.md)。Windows 用户可双击仓库根目录的 `DPCK_Studio.bat` 启动工作台。使用 Bash 时，在仓库根目录运行 `PYTHONPATH=tools python -m dpck_tools.studio`。

下图展示了 **F28377S 全桥 LLC** 示例配置完成后的工作台。左侧选择平台和导出格式，中间选择示例，右侧检查依赖。点击截图可查看原图。

[![DPCK Studio 2.0 工作台，F28377S 全桥 LLC 示例的 14 个依赖模块均已启用](assets/studio-main.png)](assets/studio-main.png)

[查看配置步骤、依赖选项与工程更新方法](manual/03_configuration_and_integration.md)

---

## 在电脑上运行电源闭环实验

打开[虚拟电源实验室](verification/power_lab.md)比较 Buck 时域和频域指标，或给 Boost、双向 Buck/Boost、半桥 LLC 整定 PI。[查看多工况波特图](assets/studio-bode.png)和[半桥 LLC 实验界面](assets/studio-llc.png)。

## 四层单向架构一览

<p align="center">
  <img alt="DPCK Four-Layer Unidirectional Architecture" src="assets/architecture-light.svg" width="100%">
</p>

---

## 第一部分：用户手册（推荐按顺序阅读）

| 序号 | 文档 | 核心内容 |
|---:|---|---|
| 1 | [1. 库架构与设计原则](manual/01_architecture.md) | 四层单向架构、实时内存契约、目录结构与硬件安全边界 |
| 2 | [2. 模块功能全览（L0–L3）](manual/02_modules_catalog.md) | 121 个 L1/L2/L3 与 CLA1 模块按 Kconfig 分类速查 |
| 3 | [3. 配置裁剪与工程集成](manual/03_configuration_and_integration.md) | DPCK Studio 图形导出、Kconfig 裁剪、CMake 与四大平台集成 |
| 4 | [4. C 语言编程实战与示例](manual/04_usage_examples.md) | PI、同步 Buck、编码器 FOC、无锁调参 + 触发录波完整代码 |
| 5 | [5. 端到端示例工程与调试工具](manual/05_examples_and_debug_tools.md) | 8 套 F28377S/Zynq 准上板电源工程、统一示例框架与 `dpck_tools.debug` |
| 6 | [6. L1/L2 核心算法原理与整定详解](manual/06_l1_l2_algorithm_reference.md) | 每个 L1/L2 算法背后的数学公式、离散化边界与整定法则 |
| 7 | [7. L3 框架与电源/新能源/电机应用详解](manual/07_l3_application_reference.md) | 6 个运行框架与 28 个电源/新能源/电机拓扑闭环结构与时序 |
| 8 | [8. 离线补偿器设计与 Python 仿真](verification/design_and_bindings.md) | 纯 Python 综合 Type II/III/PI/PR/Notch 并生成 C99 结构体 |
| 9 | [9. 性能基准与 CPU 周期预算](manual/08_performance_benchmarks.md) | 23 个核心热路径 `libm` vs 内联 `POLY` 实测耗时与加速比 |

---

## 第二部分：L3 专题控制设计

| 专题 | 文档 | 内容概要 |
|---|---|---|
| **L3 公共运行框架** | [common.md](algorithms/L3/app/common.md) | FSM 状态机、RateDiv 分频、ParamShadow 无锁调参、上电时序与触发录波 |
| **电源拓扑扩展** | [power_ext.md](algorithms/L3/app/power_ext.md) | FSBB、交错 Buck、PSFB、单相逆变、三相构网型 VSG-PCS |
| **新能源与 Vienna 整流** | [energy_vienna.md](algorithms/L3/app/energy_vienna.md) | 光伏 MPPT、多段电池充电器、双向 DC-DC、三电平 Vienna PFC |
| **高端电机与工业伺服** | [motor_ext.md](algorithms/L3/app/motor_ext.md) | IPMSM MTPA+弱磁、三环位置伺服、HFI 高频注入无感、BLDC 六步 |
| **并联 PI 专题** | [pi.md](algorithms/L2/ctrl/controller/pi.md) | 条件积分抗饱和、高级回算/钳位与无扰在线改参推导 |

---

## 第三部分：目标平台移植、实板验证与合规声明

| 主题 | 文档 | 说明 |
|---|---|---|
| **ARM Cortex-M (STM32)** | [cortex_m.md](porting/cortex_m.md) | STM32G4 / F4 (M4F) 与 STM32H7 (M7F DP)、`.RamFunc`、CubeIDE / CMake / Keil / IAR 集成 |
| **Zynq-7000 移植** | [zynq7000.md](porting/zynq7000.md) | ARM Cortex-A9 + VFPv3、CPU0/CPU1 裸机、QEMU 与 Vitis 集成要点 |
| **TI F28377S 移植** | [f2837xs.md](porting/f2837xs.md) | C28x EABI + FPU32 + TMU0 + CLA1、`.TI.ramfunc` 与 CCS 12.x 集成 |
| **Zynq-7020 实板报告** | [zynq7020_ps_board.md](verification/zynq7020_ps_board.md) | `XC7Z020` 实板 168/168 用例、20 kHz 100 万中断长跑、双核竞争与安全边界 |
| **MISRA 偏离声明** | [misra_deviations.md](verification/misra_deviations.md) | MISRA C:2012 偏离项台账（DEV-01..DEV-05）与缓解措施 |
| **数值精度回归** | [numerics.md](verification/numerics.md) | 复现插值、滑动平均、交流 RMS 和双向电能分计测试，查看单、双精度误差与性能开销 |

---

## 第四部分：工程规范与社区链接

- **仓库规范**：[模块扩展审查清单](verification/extension_checklist.md) · [设计决策 D1–D14](spec/DPCK_Decisions.md) · [C99 编码与注释规范](spec/DPCK_Coding_Standard.md) · [Kconfig 配置体系规范](spec/DPCK_Kconfig.md)
- **GitHub 仓库**：[源码主页](https://github.com/mcoder-lab/DPCK) · [Releases 下载](https://github.com/mcoder-lab/DPCK/releases) · [更新日志 (CHANGELOG)](https://github.com/mcoder-lab/DPCK/blob/main/CHANGELOG.md) · [贡献指南](https://github.com/mcoder-lab/DPCK/blob/main/CONTRIBUTING.md) · [安全策略](https://github.com/mcoder-lab/DPCK/blob/main/SECURITY.md)
- **社区与反馈**：[GitHub Issues](https://github.com/mcoder-lab/DPCK/issues) · [安全策略 (SECURITY)](https://github.com/mcoder-lab/DPCK/blob/main/SECURITY.md)
