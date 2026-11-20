# L0/L1/L2 模块台账与规范差异（基线审计）

> 审计基线：`main@77cd099`（2026-11-20）。依据源文件、现行 Kconfig 菜单和公开 API 逐项记录。
> **状态含义：** “已有”表示文件及接口存在；“部分”表示与既定架构规划的功能集相比尚有缺口；“规划”表示没有独立实现文件。**均不代表已经达到 D8 正式验收。**
> 所有新开发须更新本表，并按 [总路线](l0_l2_roadmap.md) 和 [核对单](development_checklist.md) 记证据。

## L0：基础设施（不增加平台）

| 模块/领域 | 当前状态 | 本轮重点 | 批次 |
|---|---|---|---|
| `dpc_types.h` | B1 软件实现 | f32/f64、q15/q31、status、CHAR_BIT 编译期断言 | B1 |
| `dpc_compiler.h` | B1 软件实现 | C99 内联、分支预测、段/对齐及编译器偏离约束 | B1 |
| `dpc_assert.h` | B1 软件实现 | 0/1/2 等级矩阵验证；等级 2 失败路径禁止自动运行 | B1 |
| `dpc_config.h` / `dpc_config_check.h` | B1 软件实现 | 唯一后端、开关值域、断言等级和现有平台配置约束 | B1 |
| `dpc_barrier.h` | 已有 | 屏障语义；不增加 IPC 或多核实例共享 | B1 |
| `dpc_finite.h` | 已有 | CPU f32/f64 finite、非有限输入策略 | B1 |
| `dpc_numeric.h`（新增） | B1 软件实现 | 默认开启的有限状态 tiny 清理；实际状态接入归 B3/B6 | B1 |
| `dpc_math_backend.h` / `_f64.h` | 已有 | 数值边界、三角/平方根误差、现有实现比较 | B1 |
| `dpc_version.h` / `.c` | B1 软件实现 | 版本编码 API 与 64 字符配置 SHA-256 哈希区分 | B1 |
| Host/Zynq/C28x 现有移植 | 已有 | 只维护回归，不新增硬件后端 | B1/B8 |

L0 的非正规数清理原语已在 B1 引入；**并未自动接入**所有旧 L1/L2 状态，滤波器/观测器使用和长跑验收保留 B3/B6。L3 的 NaN 安全输出不能由 L0 冒充完成。B1 的 Host 验证不等于实板 WCET/人工评审通过。

## L1：7 个现有 Kconfig 模块

| Kconfig 符号 | 当前能力 | 差距/计划 | 批次 |
|---|---|---|---|
| `MOD_BASIC` | Clamp，头文件内联 | Abs、Sign、Min/Max、Deadband、安全限幅 | B2 |
| `MOD_ANGLE` | 部分角度回绕与角差 | 正角区间、有限域和转换 | B2 |
| `MOD_TRIG` | Sincos 和现有后端 | Sin/Cos/Atan2 的误差与输入域 | B2 |
| `MOD_INTERP1D` | 等间距一维线性插值 | 非等距表与端点契约 | B2 |
| `MOD_LPF1` | 后向欧拉低通 | 离散方法扩展、状态切换 | B3 |
| `MOD_BIQUAD` | DF2T 二阶节 | DF1、级联、设计和换系数 | B3 |
| `MOD_TRANSFORM` | Clarke/Park、逆变换 | 两相输入、合成和旋转 API | B3 |

## L1：尚未独立实现的规划项

| 批次/级别 | 模块 |
|---|---|
| B2 / P0 | Const、Fastmath |
| B2 / P1 | Poly、Interp2D、Matrix（固定尺寸） |
| 后置 / P1 | Fixed Q15/Q31 |
| B3 / P0 | HPF1、Moving Average、Integrator |
| B3 / P1 | Median、Diff、Goertzel、Symcomp |
| B3 / P2 | FIR、SDFT、Kalman1 |
| B2 / P2 | Stat |

## L2：26 个现有通用 Kconfig 模块

| 模块配置 | 当前实现/限制（不是 D8 验收声明） | 本轮工作批次 |
|---|---|---|
| `MOD_PI` | 后向欧拉、条件积分抗饱和；更多策略/动态限幅待补 | B4 |
| `MOD_2P2Z` | 两段式补偿、执行输出反馈 | B4 |
| `MOD_3P3Z` | 两段式三阶补偿 | B4 |
| `MOD_PR` | 单个准 PR；多谐波/自适应待补 | B4 |
| `MOD_NOTCH` | 二阶陷波；在线换中心频率待完善 | B4 |
| `MOD_SRF_PLL` | 基础 SRF 锁相 | B6 |
| `MOD_SOGI_PLL` | 单相固定频率 SOGI-PLL | B6 |
| `MOD_ATO` | 角度跟踪 | B6 |
| `MOD_SMO` | 反电势滑模与有效资格 | B6 |
| `MOD_FLUX` | 中高速磁链电压模型 | B6 |
| `MOD_FRA` | 单频同步注入与复数增益测量 | B6 |
| `MOD_RAMP` | 上下斜率限制 | B4 |
| `MOD_SOFTSTART` | 线性软启动 | B4 |
| `MOD_ADC_CAL` | 线性增益/偏置校准 | B5 |
| `MOD_RMS` | 指数平方均值，非严格周期 RMS | B5 |
| `MOD_POWER` | 单相指数平均功率/PF | B5 |
| `MOD_ZCD` | 滞回过零检测 | B5 |
| `MOD_SVPWM` | min-max 两电平调制 | B7 |
| `MOD_DEADTIME_COMP` | 电流极性过零补偿 | B7 |
| `MOD_PHASE_SHIFT` | SPS 软件周期偏移 | B7 |
| `MOD_PHASE_SHIFT_EPS` | EPS 四桥臂逻辑偏移 | B7 |
| `MOD_PFM` | 频率命令限幅/限速 | B7 |
| `MOD_INTERLEAVE` | 2–16 相均匀相位 | B7 |
| `MOD_BURST` | 带滞回突发许可 | B7 |
| `MOD_THRESH` | 高阈值去抖与恢复 | B5 |
| `MOD_FAULT` | 故障位锁存/清除 | B5 |

注：`CLA_MOD_PI` 是已存在的目标架构单独构建功能，不是新的 L1/L2 通用 `MOD_*` 模块；`MOD_ENC_INC`、`MOD_HALL` 等在 L3 定义的符号**不得**列入本批次单模块矩阵。

## L2：尚未独立实现的规划项

| 批次/级别 | 模块 |
|---|---|
| B4 / P0 | PID、Sinegen |
| B4 / P1 | S-curve、Gain Scheduling、FF、ADRC |
| B4 / P2 | Repetitive、Deadbeat、SMC |
| B5 / P0 | NTC；现有 ADC/RMS/Power/Threshold/Fault 完善 |
| B5 / P1 | Energy、I²t、Derate |
| B5 / P2 | THD、Plausibility |
| B6 / P0 | 独立 SOGI 组件 |
| B6 / P1 | DSOGI-PLL、Freqmeas、DOB |
| B6 / P2 | DDSRF-PLL、SOGI-FLL、EKF、Luenberger、Relay Tune |
| B7 / P0 | SPWM |
| B7 / P1 | Minpulse、DPWM、THI、Overmod |
| B7 / P2 | Dither；三电平 SVPWM 本轮暂缓 |

## 已确认的规范/实现差异与处理决定

| 编号 | 对照事实/差距 | 处置 |
|---|---|---|
| G01 | D1/D3/D10 早期路径 `include/dpck/...` 与当前源码不同 | **D13 优先**，维持 `include/L0–L3`，禁止回迁 |
| G02 | D4/D9 曾列 STM32/F2837xD | **D12 优先**，只维护 Zynq-7000/F28377S |
| G03 | 规范示例称 `ASSERT_LEVEL`，Kconfig 当前为 `DEBUG_ASSERT_LEVEL` | B1 先做配置/文档对照，不因示例擅自重命名现行宏 |
| G04 | 编码规范规定非正规数处理，当前缺少统一开关与策略 | B1/B3 提供可验证实现 |
| G05 | 编码规范所述 NaN 安全限幅尚无通用基础 API | B2 实现并验证；B8 检查 L3 现有使用边界 |
| G06 | L1 多项 P0 规划只有局部实现或尚未实现 | B2/B3 按依赖补齐 |
| G07 | L2 部分控制/测量能力较规划仍为子集 | B4–B7 兼容扩展 |
| G08 | 旧主机单元/集成测试依赖累计 M 系列旗标，`HOST_BUILD_TESTS` 原先依赖 `MOD_PI` | B0 解除不必要依赖；按 Kconfig 源位置注册独立模块烟测；保留历史回归 |
| G09 | `ENABLE_F64=y` 的导出源文件原先匹配不到对应头文件 | B0 修复并增加外部消费端编译/链接测试 |
| G10 | 文档/参考实现/单测/基准的模块级镜像覆盖不完整 | B0 建立模板；B1–B7 每个触达模块按 D8 补齐 |
| G11 | D8 长跑、静态分析、真实目标板 WCET、评审与历史报告属于不同证据类别 | B8 按本轮新版本重新记录，不能继承旧版“通过” |
| G12 | 规划曾描述高级调制和新硬件假设 | 用户明确本轮不扩平台/拓扑，延后需更改功率级假设的项目 |

## 更新规则

- 发现文件新增不代表“完成”；更新任务、API、测试、性能/硬件记录之后才调整状态。
- 每次修改台账必须对应 Bx 任务，报告未验证项，必要时引用具体配置、命令及构建记录。
- Kconfig 下的模块总数以 `tools/ci/check_module_matrix.py` 检测结果为准；静态表是给人的规划注释，不充当配置源。
