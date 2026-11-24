# DPCK 文档总导航（v1.5.0）

欢迎查阅 **DPCK（Digital Power Conversion Kit）** 技术文档。所有文档按「用户手册 → L3 专题设计 → 平台移植与实板报告 → 工程规范」四个部分组织，方便快速上手与深度定制。

---

## 第一部分：用户手册（推荐按顺序阅读）

| 序号 | 文档 | 解决的问题 |
|---:|---|---|
| 1 | [1. 库架构与设计原则](manual/01_architecture.md) | 这个库是什么？四层架构、设计原则、目录结构与硬件安全边界 |
| 2 | [2. 模块功能全览（L0–L3）](manual/02_modules_catalog.md) | 库里有什么？117 个 L1/L2/L3 与 CLA1 模块按 Kconfig 分类速查 |
| 3 | [3. 配置裁剪与工程集成](manual/03_configuration_and_integration.md) | 怎么配置和集成？DPCK Studio 图形导出、Kconfig 裁剪与 CMake 集成 |
| 4 | [4. C 语言编程实战与示例](manual/04_usage_examples.md) | 怎么写代码调用？PI、同步 Buck、编码器 FOC、无锁调参+触发录波完整示例 |
| 5 | [5. 端到端示例工程与调试工具](manual/05_examples_and_debug_tools.md) | 如何在 Vitis / CCS 直接打开示例工程并用 `dpck_tools.debug` 看波形/扫 Bode |
| 6 | [6. L1/L2 核心算法原理与工程整定详解](manual/06_l1_l2_algorithm_reference.md) | 每个 L1/L2 算法背后的公式、离散化边界、选型指南与参数整定方法 |
| 7 | [7. L3 公共框架与电源/新能源/电机应用详解](manual/07_l3_application_reference.md) | 6 个框架与 24 个电源/新能源/电机应用的闭环结构、调用时序与硬件边界 |
| 8 | [8. 离线补偿器设计与 Python 仿真](verification/design_and_bindings.md) | 如何用纯 Python 算好 Type II/III/PI/PR/Notch 参数并在 PC 上联合仿真 |
| 9 | [9. 性能基准与 CPU 周期预算](manual/08_performance_benchmarks.md) | 23 个 L1/L2/L3 与 Q15/Q31 核心热路径实测耗时与加速比 |

---

## 第二部分：L3 拓扑与专题控制设计

| 专题 | 文档 | 内容概要 |
|---|---|---|
| **L3 公共运行框架** | [common.md](algorithms/L3/app/common.md) | 状态机、分频调度、参数影子、上电时序与触发录波设计 |
| **电源拓扑扩展** | [power_ext.md](algorithms/L3/app/power_ext.md) | FSBB、交错 Buck、PSFB、单相逆变、三相构网型 VSG-PCS |
| **新能源与 Vienna 整流** | [energy_vienna.md](algorithms/L3/app/energy_vienna.md) | 光伏 MPPT、多段充电器、双向 DC-DC、三电平 Vienna PFC |
| **高端电机与工业伺服** | [motor_ext.md](algorithms/L3/app/motor_ext.md) | IPMSM MTPA+弱磁、三环位置伺服、HFI 高频注入无感、BLDC 六步 |
| **并联 PI 专题** | [pi.md](algorithms/L2/ctrl/controller/pi.md) | 条件积分抗饱和、高级回算/钳位与无扰在线改参推导 |

---

## 第三部分：目标平台移植、实板验证与合规声明

| 主题 | 文档 | 说明 |
|---|---|---|
| **Zynq-7000 移植** | [zynq7000.md](porting/zynq7000.md) | ARM Cortex-A9 + VFPv3、CPU0/CPU1 裸机、QEMU 与 Vitis 集成要点 |
| **TI F28377S 移植** | [f2837xs.md](porting/f2837xs.md) | C28x EABI + FPU32 + TMU0 + CLA1、RAMFUNC 与 CCS 集成要点 |
| **Zynq-7020 实板报告** | [zynq7020_ps_board.md](verification/zynq7020_ps_board.md) | `XC7Z020` 真实开发板 168/168 用例、100 万中断长跑、双核竞争与安全边界 |
| **MISRA 偏离声明** | [misra_deviations.md](verification/misra_deviations.md) | MISRA C:2012 偏离项清单（DEV-01..DEV-05）与缓解措施 |

---

## 第四部分：工程规范与版本记录

- [设计决策 D1–D13](spec/DPCK_Decisions.md) · [C99 编码与注释规范](spec/DPCK_Coding_Standard.md) · [Kconfig 配置体系规范](spec/DPCK_Kconfig.md)
- [贡献指南](../CONTRIBUTING.md) · [安全策略](../SECURITY.md) · [更新日志](../CHANGELOG.md) · [英文首页](../README.md) · [中文首页](../README.zh-CN.md)
