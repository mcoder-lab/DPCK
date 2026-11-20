# DPCK 文档总导航（v1.0.0）

本页为 DPCK 全部文档的统一入口，按**用户使用**与**架构规范/过程归档**两层组织。离线阅读可直接打开打包生成的 Windows CHM 手册（`build/docs/dpck_v1.0.0_manual.chm`）。

---

## 一、快速上手与版本信息

| 文档 | 内容说明 |
|---|---|
| [README.md](../README.md) | 项目总览、架构层级、快速构建、Kconfig 裁剪与安全边界 |
| [CHANGELOG.md](../CHANGELOG.md) | 版本变更记录、已验证范围与已知限制 |

---

## 二、用户指南（集成、配置、工具链与实板验证）

| 主题 | 文档 | 说明 |
|---|---|---|
| **Zynq-7020 实板报告** | [zynq7020_ps_board.md](verification/zynq7020_ps_board.md) | `XC7Z020` 真实开发板 168/168 主用例、100 万中断长跑、双核竞争与安全边界 |
| **Zynq-7000 移植** | [zynq7000.md](porting/zynq7000.md) | ARM Cortex-A9 + VFPv3、CPU0/CPU1 裸机、QEMU 与板级 PIL 集成 |
| **F28377S 移植** | [f2837xs.md](porting/f2837xs.md) | TI C28x EABI + FPU32 + TMU0 + CLA1、RAMFUNC 与 C2000Ware RAM PIL |
| **Kconfig 配置体系** | [DPCK_Kconfig.md](spec/DPCK_Kconfig.md) | 菜单结构、`menuconfig/guiconfig`、`exportdefconfig` 与源码导出 |
| **L3 公共运行框架** | [common.md](algorithms/L3/app/common.md) | FSM 状态机、RateDiv 分频、ParamShadow 影子参数、Seq 时序、Scope 录波 |
| **离线设计与 Python 仿真** | [design_and_bindings.md](verification/design_and_bindings.md) | `dpck_tools.design` 补偿器综合、C99 结构体生成与 `ctypes` 闭环联合仿真 |

---

## 三、算法设计参考（L0 – L3）

### L0 – L2 基础算法库（79 个可独立裁剪模块）

| 层级与批次 | 文档 | 覆盖范围 |
|---|---|---|
| L0 核心基础（B1） | [foundations.md](algorithms/L0/core/foundations.md) | ABI、数值保护、次正规数冲零、数学后端、版本与配置哈希 |
| L1 基础数学（B2） | [b2.md](algorithms/L1/math/b2.md) | 限幅/死区、三角/开方、查表插值、复数、矩阵、Welford 统计、滞回 |
| L1 数字信号处理（B3） | [b3.md](algorithms/L1/dsp/b3.md) | Clarke/Park、LPF1、Biquad/SOS、FIR、滑动平均、中值、SOGI、陷波、SDFT |
| L2 控制器与参考（B4） | [b4.md](algorithms/L2/ctrl/b4.md) · [pi.md](algorithms/L2/ctrl/controller/pi.md) | PI/PID、2DOF PID、2P2Z、3P3Z、PR、重复控制、SMC、MPC、斜坡与软启动 |
| L2 测量与软件保护（B5） | [b5.md](algorithms/L2/pe/b5.md) | ADC 标定、RMS、单/三相功率、过零、THD、阈值告警与分级故障状态机 |
| L2 同步与观测器（B6） | [b6.md](algorithms/L2/ctrl/observer/b6.md) | SOGI-PLL、SRF-PLL、DDSRF-PLL、ATO、SMO、磁链观测、EKF、FRA 扫频 |
| L2 通用调制（B7） | [b7.md](algorithms/L2/pe/b7.md) | SVPWM、SPWM、最小脉宽、死区补偿、DPWM、THI、Holtz 过调制、SPS/EPS、PFM、交错、Burst、Dither |

### L3 电源与电机参考应用

| 阶段切片 | 文档 | 覆盖应用 |
|---|---|---|
| M1 电机与 Buck | [m1.md](algorithms/m1.md) | 有感（编码器）PMSM FOC、同步 Buck 电压/电流模式 |
| M2 电网同步切片 | [m2_grid.md](algorithms/m2_grid.md) | 单相电网同步、测量与安全边界 |
| M2 扩展应用 | [m2.md](algorithms/m2.md) | 桥式 Boost PFC、Hall 与 SMO/I/f 无感 PMSM FOC |
| M3 首批切片 | [m3.md](algorithms/m3.md) | 隔离式 DAB SPS、FRA、PFM、Burst、交错基础 |
| M3 全量软件应用 | [m3_full.md](algorithms/m3_full.md) | DAB EPS、LLC、图腾柱 PFC、三相并网电流环、磁链观测与电机参数自整定 |

---

## 四、工程规范、合规与质量台账

| 文档 | 内容说明 |
|---|---|
| [DPCK_Architecture_Plan.md](spec/DPCK_Architecture_Plan.md) | 总体四层架构规划、目录结构与长期路线 |
| [DPCK_Decisions.md](spec/DPCK_Decisions.md) | 设计决策记录 D1–D13（冲突时最高优先级） |
| [DPCK_Coding_Standard.md](spec/DPCK_Coding_Standard.md) | C99 编码规范、中文注释约定、两阶段格式与 MISRA 目标 |
| [misra_deviations.md](verification/misra_deviations.md) | MISRA C:2012 偏离正式登记台账（DEV-01..DEV-05） |

---

## 五、开发规划与历史阶段验收归档

### 规划与模块台账

- [B0–B8 开发总路线](development/l0_l2_roadmap.md)
- [L0–L2 79 模块台账](development/l0_l2_module_inventory.md)
- [提交前开发核对清单](development/development_checklist.md)
- [单模块交付模板](development/module_delivery_template.md)

### B0–B8 批次软件验收记录

- [B0 基线与规范](development/b0_acceptance.md) · [B1 L0 核心](development/b1_acceptance.md) · [B2 L1 数学](development/b2_acceptance.md) · [B3 L1 DSP](development/b3_acceptance.md)
- [B4 L2 控制器](development/b4_acceptance.md) · [B5 L2 测量与保护](development/b5_acceptance.md) · [B6 L2 同步与观测](development/b6_acceptance.md) · [B7 L2 通用调制](development/b7_acceptance.md) · [B8 跨平台全量回归](development/b8_acceptance.md)

### M0–M3 里程碑软件验证记录

- [M0 验证](verification/m0.md) · [M1 验证](verification/m1.md) · [M2 电网切片](verification/m2_grid.md) · [M2 全量](verification/m2.md) · [M3 首批切片](verification/m3.md) · [M3 全量](verification/m3_full.md)
