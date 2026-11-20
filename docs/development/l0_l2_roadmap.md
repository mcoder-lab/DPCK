# DPCK L0/L1/L2 基础能力完善计划（B0–B8）

> 计划版本：1.0（2026-11-20） · 基线：`main@77cd099` · 范围：L0/L1/L2 及支撑工具与测试。
> 重要：本文件是执行计划，**不是新设计决策**。遇到冲突时依次执行 `docs/spec/DPCK_Decisions.md`（后修订优先）、`docs/spec/DPCK_Coding_Standard.md`、`docs/spec/DPCK_Kconfig.md`、`docs/spec/DPCK_Architecture_Plan.md`。修改已决定事项必须新增 D 条款，不能悄悄覆盖。
> 后续每次 L0–L2 开发均需先打开本计划、[模块台账](l0_l2_module_inventory.md)和[提交前核对单](development_checklist.md)，明确批次、任务和验证记录。

## 目标、范围及不可变约束

目标：L0 数值/ABI/编译器/配置基础可靠，L1 通用数学/DSP 完整，L2 控制/同步/观测/测量/保护/调制组件成熟，可独立裁剪、验证、长期维护。

- **不扩展**平台（只维持现有 Host、Zynq-7000、F28377S C28x/CLA），不增加 L3 电机与电源拓扑，不在本系列新增或修改 BSP/PWM 硬件安全互锁。
- 保留 C99、公开头兼容 C++、`dpc_`/`DPC_` 前缀、数值 API 明确精度后缀、`include/L0–L3` 和 `src/L0–L3` 镜像目录、单写者无动态分配、快环计算有界。
- `f32` 为唯一手写主源，L1/L2 `f64` 由 `tools/codegen/gen_precision.py` 自动生成并入库；`q15/q31` 的工程化实现独立评估，不能混入浮点回归。
- Kconfig 是唯一配置来源；`DPC_CFG_*` 只能由生成器产生；模块独立选择，无意外累计激活 L3 旧阶段。
- 原有 API 行为保持兼容；变更设计前列出调用方影响、明确失效输入、运行态和状态迁移规则。
- 已有 M0–M3 软件与历史上板成果均需保护。用户说明 M3 之前做过上板测试；此信息为用户反馈，**不等价于本次变更后的板级回归证据**。

## 优先级定义

- **本轮 P0：** 基础设施正确性、现有核心组件缺口和依赖基础；先于高级功能。
- **本轮 P1：** 高复用通用组件，P0 稳定后逐个完成。
- **本轮 P2：** 高复杂度的研究/增强项，先保留规范和架构，不承诺本轮全部完成。
- 本轮优先级仅用于排期，不改写旧规划 P0/P1/P2 的历史含义。

## 开发批次及明确交付

### B0 — 基线冻结、质量工程和模块台账

- **B0-01** 建立当前 L0/L1/L2 实现/规划/缺口的可维护台账（[模块台账](l0_l2_module_inventory.md)）。
- **B0-02** 建立规范差异与裁决表：接口、目录、配置、功能差距均有责任批次，避免因旧文档文字而改动已有决策。
- **B0-03** 修复 `ENABLE_F64=y` 源码导出缺少 `*_f64.h`，并以导出目录本身独立编译/链接验证；关闭 f64 时不导出 f64 公共头。
- **B0-04** 改造主机单模块测试入口：`HOST_BUILD_TESTS` 不依赖 PI/历史 M 阶段；针对实际选中模块注册独立测试探针；已有 M 阶段完整集成测试继续保留。基础探针属于烟测，**不能替代以后模块的 D8 单元/黄金向量验收**。
- **B0-05** 为每个已定义的 `MOD_*` 生成单独 Host 配置并核验依赖/源码清单/无累计 L3；支持按需编译、链接和运行选中模块探针；执行 f64 生成器一致性检查。
- **B0-06** 建立算法文档、Python 参考、黄金向量、单位测试、基准的镜像模板和每次开发核对流程。
- 完成判据及可复现命令见 [B0 验收记录](b0_acceptance.md)。

### B1 — L0 基础可靠性（本轮 P0）

核对 `dpc_types`（ABI、CHAR_BIT、f32/f64、q 类型）、`dpc_compiler`、`dpc_assert`、`dpc_config`、`dpc_finite`、`dpc_math_backend`、`dpc_barrier`，完善非正规数策略、数学函数输入域与误差界、异常处理和配置一致性。维持现有平台后端，不扩平台。数值安全限幅属 L1 原语，硬件安全职责不转移到 L0。

B1 的完整实现范围与软件验证证据见 [B1 验收记录](b1_acceptance.md) 和 [L0 基础算法设计](../algorithms/L0/core/foundations.md)。

### B2 — L1/math（先基础、后扩展）

| 级别 | 模块 | 计划内容 |
|---|---|---|
| P0 | const / basic | 数学常量；Abs、Min/Max、Sign、Deadband、限幅、NaN 安全饱和 |
| P0 | angle / trig | 完善角度区间、短弧角差、角度转换；Sin/Cos/Sincos/Atan2 的域与误差界 |
| P0 | fastmath / interp1d | Reciprocal、Sqrt/Rsqrt、Hypot；等距与非等距 1D 表 |
| P1 | poly / interp2d / matrix | Horner；双线性插值；固定尺寸 2×2/3×3/4×4 |
| P1（后置） | fixed | Q15/Q31 饱和算术与转换单独设计 |
| P2 | stat | Welford 统计、极值 |

不得把单位、电力电子语义或 L2 组件下沉到 L1。

B2 完整数学模块的软件交付、黄金向量和验证范围见 [B2 验收记录](b2_acceptance.md) 与 [B2 数学设计](../algorithms/L1/math/b2.md)。Fixed Q15/Q31 继续后置，不作为本轮浮点算法验收项。

### B3 — L1/dsp（数据与运行态）

| 级别 | 模块 | 计划内容 |
|---|---|---|
| P0 | lpf1 / hpf1 | 离散方法、系数预计算、重置/稳定性 |
| P0 | biquad | DF1/DF2T、级联、滤波器系数设计、在线换系数语义 |
| P0 | mavg / integrator | 递推滑动平均及漂移管理；欧拉/梯形积分、饱和和角度回绕 |
| P0 | transform | 两相/三相 Clarke、逆变换、Park 和旋转 |
| P1 | median / diff / goertzel / symcomp | 毛刺抑制、滤波微分、单频 DFT、对称分量 |
| P2 | fir / sdft / kalman1 | 高级 DSP |

快环不能出现不受控的窗口重算；对有界但周期性较慢的路径必须记录最坏执行时间。滤波器在线换系数须保证状态连续性或明确重置策略。

B3 DSP P0/P1/P2 的 Host 软件实现、离散公式、函数边界和验证证据见 [B3 验收记录](b3_acceptance.md) 与 [B3 DSP 设计](../algorithms/L1/dsp/b3.md)。现有 DF2T/后向欧拉/Clarke-Park API 保留；新 DF1/Tustin 使用独立状态结构，换系数明确重置而非未经证明的无扰迁移。

### B4 — L2 控制器和参考

P0：PI（抗饱和策略、积分冻结、限幅、无扰切换）、PID（微分滤波、2DOF）、2P2Z/3P3Z（两段式、实际执行输出反馈）、PR（多谐波、自适应频率）、Notch、Ramp、Softstart、Sinegen。P1：S-curve、Gain Scheduling、Feedforward、线性 ADRC。P2：Repetitive、Deadbeat、SMC。保持现有函数默认语义不变。

B4 控制器与参考算法设计、状态切换契约和当前软件验收证据见 [B4 设计](../algorithms/L2/ctrl/b4.md) 与 [B4 验收](b4_acceptance.md)。原 PI/2P2Z/3P3Z/PR/Notch/Ramp/Softstart 默认计算路径保持不变；新高级模式采用独立状态或新显式函数。

### B5 — L2 测量与软件保护

P0：ADC Cal 上电偏置流程；RMS 明确分开指数估计、滑窗和同步整周期；Power 有功/无功/视在/功率因数及多相；ZCD；NTC；Threshold 高/低阈值；Fault 优先级、可恢复属性和重试。P1：Energy、I²t、Derate。P2：THD、Plausibility。软件保护不替代硬件比较器、Trip Zone/Break。

完整 B5 设计、原 API 兼容性、数值安全及验收留痕分别见 [B5 设计](../algorithms/L2/pe/b5.md) 与 [B5 验收](b5_acceptance.md)。本批次仅增加 L2 通用测量/软件保护，不新建平台和功率拓扑。

### B6 — L2 同步、观测和辨识

P0：SRF-PLL、独立 SOGI/SOGI-PLL、ATO、SMO、Flux 的有效区间、限幅、失锁、复位、漂移。P1：FRA 完整注入/分析、DSOGI-PLL、Freqmeas、DOB。P2：DDSRF-PLL、SOGI-FLL、EKF、Luenberger。保留当前头文件层级，目录迁移须另经正式决策。
完整 B6 交付同时包含模块台账明确的 Relay Tune（P2），其软件注入许可需由上层安全仲裁。数学和边界契约见 [B6 同步/观测设计](../algorithms/L2/ctrl/observer/b6.md)，可复现软件验证与剩余硬件证据见 [B6 验收](b6_acceptance.md)。既有六个 API 保持默认快环兼容；新增九个模块均可由独立 Kconfig 裁剪。

### B7 — L2 通用调制

P0：SVPWM、SPWM、Deadtime Comp、PFM/Burst/Interleave、SPS/EPS 的软件原语和数值边界。P1：Minpulse、DPWM、THI、Overmod。P2：Dither。三电平 SVPWM 涉及新功率级假设，本轮暂缓。BSP 独立执行寄存器更新、互锁、死区和硬件保护。
B7 完整交付包含 7 个既有调制模块加固及 6 个新增独立模块（共 13 个，全局 L1 23 + L2 56 = 79 个通用模块）。算法模型、线电压守恒、Holtz 双模过调制及硬件边界见 [B7 通用调制设计](../algorithms/L2/pe/b7.md)，主机软件验收与待目标板证据见 [B7 验收](b7_acceptance.md)。

### B8 — 全量回归与阶段验收

- D8 的 **L0–L2 语句 ≥95%、分支 ≥90%**；新/重大修改模块单独统计，避免总量掩盖缺口。
- 参考算法与黄金向量逐点对比；NaN/Inf、边界参数、失败后实例安全状态；适用状态算法至少 10⁸ 步长跑。
- 全工具链零警告；cppcheck/MISRA、clang-tidy、GCC -fanalyzer 零未登记告警；ASan/UBSan、浮点异常陷阱；文档、代码评审。
- Host/Zynq/F28377S CPU/CLA 构建与适用测试、现有 M0–M3 软件回归；实际目标板 WCET 基准为独立验收项。
- `ENABLE_F64=y/n` 安装/导出包可独立使用；随机配置、独立裁剪、公开 C/C++ 头检查。
B8 无板可闭环的跨平台交叉编译（Zynq CPU0/CPU1 + QEMU、F28377S C28x/CLA1 + RAM PIL）、Host GCC/MSVC 全量 98 项回归、安装消费端验证、B4–B7 联合覆盖率门禁及 MISRA 偏离台账见 [B8 验收](b8_acceptance.md) 与 [MISRA 偏离台账](../verification/misra_deviations.md)。远端静态分析与实板 WCET 明确标注待闭环。

## 每次开发的强制流程

1. 选择且只选择一个 Bx 任务，登记变更范围、风险与受影响依赖。
2. 对照 D1–D13 和编码规范，确定签名、单位、输入域、运行上下文、配置关系及兼容策略。
3. 编写/更新算法文档、参考实现、黄金向量、Kconfig、f32 代码及 f64 生成结果。
4. 执行独立模块和相关 M0–M3 回归，记录覆盖率、静态分析、性能与平台证据；缺少硬件条件时标识“待目标板验收”。
5. 更新 [模块台账](l0_l2_module_inventory.md)、[核对清单](development_checklist.md)、对应批次验收记录，完成评审后方可关闭。

## 接受标准与变更管理

- “实现”、“软件验证”、“目标板验证”、“D8 完成”必须分开记账。
- 历史数据不得挪作新增代码的验收证据；用户报告的历史上板结果保留为背景。
- 不擅改已决定的 D 条款，不为增加某算法强推新平台或 L3 拓扑。
- 重要接口变化必须明确 API 兼容清单与迁移测试。
