# DPCK 文档总导航（v1.5.0）

本页将文档明确分为**用户手册（推荐所有使用者阅读）**与**维护者内部档案（仅库开发与审计人员查阅）**。打包生成的 Windows 离线 CHM 手册（`build/docs/dpck_v1.5.0_manual.chm`）默认收录用户手册、L1–L3 算法原理与整定详解、性能基准、L3 专题控制设计、平台移植、实板报告与按功能分层分类的全部头文件 C API 参考，不包含内部批次过程归档。

---

## 第一部分：用户手册（推荐按顺序阅读）

| 序号 | 文档 | 解决的问题 |
|---:|---|---|
| 1 | [1. 库架构与设计原则](manual/01_architecture.md) | 这个库是什么？四层架构、设计原则、目录结构与硬件安全边界 |
| 2 | [2. 模块功能全览（L0–L3）](manual/02_modules_catalog.md) | 库里有什么？79 个 L1/L2 模块、5 个公共框架、24 个电源/新能源/电机应用按 Kconfig 分类速查 |
| 3 | [3. 配置裁剪与工程集成](manual/03_configuration_and_integration.md) | 怎么配置和集成？Kconfig 裁剪、一键导出接入 TI CCS / Xilinx Vitis、CMake 集成 |
| 4 | [4. C 语言编程实战与示例](manual/04_usage_examples.md) | 怎么写代码调用？PI、同步 Buck、编码器 FOC、无锁调参+触发录波完整可编译示例 |
| 5 | [5. 端到端示例工程与调试工具](manual/05_examples_and_debug_tools.md) | 如何在 Vitis 2021.1 / CCS 12.8.0 直接打开示例工程并用 `dpck_tools.debug` 看波形/扫 Bode？ |
| 6 | [6. L1/L2 核心算法原理与工程整定详解](manual/06_l1_l2_algorithm_reference.md) | 每个 L1/L2 算法背后的公式、离散化边界、选型指南与参数整定方法 |
| 7 | [7. L3 公共框架与电源/新能源/电机应用详解](manual/07_l3_application_reference.md) | 5 个框架与 24 个电源/新能源/电机应用的闭环结构、调用时序与硬件边界 |
| 8 | [8. 离线补偿器设计与 Python 仿真](verification/design_and_bindings.md) | 如何用纯 Python 算好 Type II/III/PI 参数并先在 PC 上联合仿真？ |
| 9 | [9. 性能基准与 CPU 周期预算](manual/08_performance_benchmarks.md) | 23 个 L1/L2/L3 与 Q15/Q31 核心热路径实测耗时与周期数 |

### 目标平台移植、实板验证与合规声明

| 主题 | 文档 | 说明 |
|---|---|---|
| **Zynq-7000 移植** | [zynq7000.md](porting/zynq7000.md) | ARM Cortex-A9 + VFPv3、CPU0/CPU1 裸机、QEMU 与 Vitis 集成要点 |
| **TI F28377S 移植** | [f2837xs.md](porting/f2837xs.md) | C28x EABI + FPU32 + TMU0 + CLA1、RAMFUNC 与 CCS 集成要点 |
| **Zynq-7020 实板报告** | [zynq7020_ps_board.md](verification/zynq7020_ps_board.md) | `XC7Z020` 真实开发板 168/168 主用例、100 万中断长跑、双核竞争与安全边界 |
| **MISRA 偏离声明** | [misra_deviations.md](verification/misra_deviations.md) | MISRA C:2012 偏离项清单（DEV-01..DEV-05）与缓解措施 |
| **版本与首页** | [README.md](../README.md) · [CHANGELOG.md](../CHANGELOG.md) | 项目首页与 `v1.5.0` 变更记录 |

---

## 第二部分：维护者内部档案（规范、单批次算法笔记与历史过程验收）

> **说明**：以下文档用于库内部研发追踪、算法公式推导溯源与 CI 一致性审计，普通使用者无需阅读。

### 内部工程规范（`docs/spec/`）

- [总体架构规划](spec/DPCK_Architecture_Plan.md) · [设计决策 D1–D13](spec/DPCK_Decisions.md) · [C99 编码与注释规范](spec/DPCK_Coding_Standard.md) · [Kconfig 体系设计规范](spec/DPCK_Kconfig.md)

### 详细算法推导笔记（`docs/algorithms/`）

- L0/L1：[L0 基础契约](algorithms/L0/core/foundations.md) · [L1 数学公式](algorithms/L1/math/b2.md) · [L1 DSP 公式](algorithms/L1/dsp/b3.md)
- L2：[控制器与参考](algorithms/L2/ctrl/b4.md) · [并联 PI](algorithms/L2/ctrl/controller/pi.md) · [测量与保护](algorithms/L2/pe/b5.md) · [同步与观测器](algorithms/L2/ctrl/observer/b6.md) · [通用调制](algorithms/L2/pe/b7.md)
- L3：[L3 公共运行框架设计](algorithms/L3/app/common.md) · [L3 电源拓扑扩展（FSBB/交错/PSFB/单相逆变/VSG-PCS）](algorithms/L3/app/power_ext.md) · [L3 新能源与 Vienna 整流（MPPT/充电器/双向DC-DC/Vienna）](algorithms/L3/app/energy_vienna.md) · [L3 高端电机与工业伺服（MTPA/伺服/HFI/BLDC）](algorithms/L3/app/motor_ext.md) · [M1 应用](algorithms/m1.md) · [M2 电网](algorithms/m2_grid.md) · [M2 扩展](algorithms/m2.md) · [M3 DAB](algorithms/m3.md) · [M3 全量](algorithms/m3_full.md)

### 开发路线与历史阶段验收记录（`docs/development/` & `docs/verification/`）

- 规划台账：[B0–B8 总路线](development/l0_l2_roadmap.md) · [79 模块台账](development/l0_l2_module_inventory.md) · [提交核对单](development/development_checklist.md) · [模块交付模板](development/module_delivery_template.md)
- 批次验收：[B0](development/b0_acceptance.md) · [B1](development/b1_acceptance.md) · [B2](development/b2_acceptance.md) · [B3](development/b3_acceptance.md) · [B4](development/b4_acceptance.md) · [B5](development/b5_acceptance.md) · [B6](development/b6_acceptance.md) · [B7](development/b7_acceptance.md) · [B8](development/b8_acceptance.md)
- 里程碑记录：[M0](verification/m0.md) · [M1](verification/m1.md) · [M2 电网](verification/m2_grid.md) · [M2 全量](verification/m2.md) · [M3 DAB](verification/m3.md) · [M3 全量](verification/m3_full.md)
