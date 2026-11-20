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

## L1：23 个现行 Kconfig 模块（B2 数学 10 个，B3 DSP 13 个）

| Kconfig 符号 | 当前能力 | 差距/计划 | 批次 |
|---|---|---|---|
| `MOD_CONST` | B2 软件实现 | f32/f64 数学常量，原 `DPC_M_*` 别名兼容 | B2 |
| `MOD_BASIC` | B2 软件实现 | Clamp、Abs、Sign、Min/Max、Deadband、CPU 非有限安全限幅 | B2 |
| `MOD_ANGLE` | B2 软件实现 | 保留旧回绕/角差，增加正区间及角度单位转换 | B2 |
| `MOD_TRIG` | B2 软件实现 | Sin/Cos/Sincos、CPU Atan2 数学后端及异常边界 | B2 |
| `MOD_FASTMATH` | B2 软件实现 | Reciprocal/Sqrt/Rsqrt、缩放 Hypot | B2 |
| `MOD_INTERP1D` | B2 软件实现 | 保留等距表，增加非等距预计算/有界二分 | B2 |
| `MOD_POLY` | B2 软件实现 | 16 系数内 Horner、数值边界检查 | B2 |
| `MOD_INTERP2D` | B2 软件实现 | 2–64 各轴等距二维双线性表 | B2 |
| `MOD_MATRIX` | B2 软件实现 | 固定阶 2/3/4 行优先方阵基本运算 | B2 |
| `MOD_STAT` | B2 软件实现 | Welford 均值/总体方差/极值，1e8 步测试 | B2 |
| `MOD_LPF1` | B3 软件实现 | 兼容后向欧拉，新增 Tustin/复位/极小状态清理 | B3 |
| `MOD_HPF1` | B3 软件实现 | 后向欧拉/Tustin 高通与状态重置 | B3 |
| `MOD_BIQUAD` | B3 软件实现 | DF2T 兼容，DF1、四节级联、RBJ 低通设计及重置式换系数 | B3 |
| `MOD_MAVG` | B3 软件实现 | 64 点滑窗、Kahan 补偿与 1e8 步重基准长跑 | B3 |
| `MOD_INTEGRATOR` | B3 软件实现 | 欧拉/Tustin、有界饱和/角度回绕 | B3 |
| `MOD_TRANSFORM` | B3 软件实现 | 保留三相 Clarke/Park，补两相与平面旋转 | B3 |
| `MOD_MEDIAN` | B3 软件实现 | 3/5 点确定时间中值和启动填充语义 | B3 |
| `MOD_DIFF` | B3 软件实现 | 预计算倒数采样周期、平滑微分 | B3 |
| `MOD_GOERTZEL` | B3 软件实现 | 最多 256 点单频 DFT 与结果相位契约 | B3 |
| `MOD_SYMCOMP` | B3 软件实现 | 三相复数正/负/零序 | B3 |
| `MOD_FIR` | B3 软件实现 | 最多 32 抽头有限冲激响应滤波 | B3 |
| `MOD_SDFT` | B3 软件实现 | 最多 64 点单频滑动 DFT/重基准 | B3 |
| `MOD_KALMAN1` | B3 软件实现 | 标量卡尔曼预测/更新、有界 CPU 路径 | B3 |

## L1：保留待后续正式批准的规划项

| 批次/级别 | 模块 |
|---|---|
| 后置 / P1 | Fixed Q15/Q31（不属于 B2/B3 浮点交付） |

B3 预定 P0、P1、P2 DSP 模块均已提供 Host 软件实现；尚需目标板 CLA/TMU、WCET、静态分析及人工评审证据，详见 [B3 验收记录](b3_acceptance.md)。

## L2：41 个通用 Kconfig 模块（B4 新增 9 个，B5 新增 6 个）

| 模块配置 | 当前实现/限制（不是 D8 验收声明） | 本轮工作批次 |
|---|---|---|
| `MOD_PI` | B4 兼容扩展：旧条件积分 API 不变；独立高级 PI 模式、积分冻结、无扰跟踪、动态限幅 | B4 |
| `MOD_PID` | B4 软件实现：二自由度测量微分 PID、滤波、抗饱和、冻结、无扰预置 | B4 |
| `MOD_2P2Z` | B4 兼容扩展：两阶段实际输出反馈，新增状态预置和清状态换系数 | B4 |
| `MOD_3P3Z` | B4 兼容扩展：两阶段实际输出反馈，新增状态预置和清状态换系数 | B4 |
| `MOD_PR` | B4 兼容扩展：单节旧 API 保留；至多 4 谐波、基频重整定与显式状态清零 | B4 |
| `MOD_NOTCH` | B4 兼容扩展：设计参数重整定（清状态）与复位；不假设无扰变更 | B4 |
| `MOD_GAINSCHED` | B4 软件实现：两节点有界线性 Kp/Ki 增益调度 | B4 |
| `MOD_FF` | B4 软件实现：参考/速度/加速度线性前馈及输出限幅 | B4 |
| `MOD_ADRC` | B4 软件实现：一阶线性 ADRC / 二状态 LESO 与实际施加值追踪 | B4 |
| `MOD_REPETITIVE` | B4 软件实现：固定 64 点内周期误差记忆、泄漏学习与限幅 | B4 |
| `MOD_DEADBEAT` | B4 软件实现：一阶离散模型无差拍控制、倒数预计算 | B4 |
| `MOD_SMC` | B4 软件实现：边界层滑模输出、受限误差积分、冻结与复位 | B4 |
| `MOD_SRF_PLL` | 基础 SRF 锁相 | B6 |
| `MOD_SOGI_PLL` | 单相固定频率 SOGI-PLL | B6 |
| `MOD_ATO` | 角度跟踪 | B6 |
| `MOD_SMO` | 反电势滑模与有效资格 | B6 |
| `MOD_FLUX` | 中高速磁链电压模型 | B6 |
| `MOD_FRA` | 单频同步注入与复数增益测量 | B6 |
| `MOD_RAMP` | B4 兼容扩展：原升降斜率 API 保留，新增预置输出和保留状态换速率 | B4 |
| `MOD_SOFTSTART` | B4 兼容扩展：原 enable=0 清零语义保留，新增复位/动态速率 | B4 |
| `MOD_SINEGEN` | B4 软件实现：连续相位正弦参考、负频率与有界回绕 | B4 |
| `MOD_SCURVE` | B4 软件实现：限 jerk/加速度/速度轨迹，目标截取与显式终点限制 | B4 |
| `MOD_ADC_CAL` | B5 兼容扩展：原增益/零偏运行不变；新增最多 4096 拍零偏采集与发布资格 | B5 |
| `MOD_RMS` | B5 兼容扩展：指数平方均值原 API 保留；滑窗与整周期 RMS 独立结构 | B5 |
| `MOD_POWER` | B5 兼容扩展：旧单相 P/PF 保留；三相有功/无功/视在/PF 独立 API | B5 |
| `MOD_ZCD` | B5 验证：继续保留未知初相位和滞回首穿越语义 | B5 |
| `MOD_NTC` | B5 软件实现：五点单调 NTC 比值/温度查表；开路/短路拒绝 | B5 |
| `MOD_ENERGY` | B5 软件实现：双向电能 Kahan 累积 [J]、Wh 读取及容量锁存 | B5 |
| `MOD_THD` | B5 软件实现：同步整周期窗 Goertzel 基波/谐波 THD | B5 |
| `MOD_I2T` | B5 软件实现：超额平方电流热预算及锁存保护 | B5 |
| `MOD_DERATE` | B5 软件实现：温度线性降额与非有限安全零许可 | B5 |
| `MOD_PLAUSIBILITY` | B5 软件实现：两路传感器一致性及双向恢复资格 | B5 |

| `MOD_SVPWM` | min-max 两电平调制 | B7 |
| `MOD_DEADTIME_COMP` | 电流极性过零补偿 | B7 |
| `MOD_PHASE_SHIFT` | SPS 软件周期偏移 | B7 |
| `MOD_PHASE_SHIFT_EPS` | EPS 四桥臂逻辑偏移 | B7 |
| `MOD_PFM` | 频率命令限幅/限速 | B7 |
| `MOD_INTERLEAVE` | 2–16 相均匀相位 | B7 |
| `MOD_BURST` | 带滞回突发许可 | B7 |
| `MOD_THRESH` | B5 兼容扩展：原高限不变；新增独立高低双向阈值及非有限锁存 | B5 |
| `MOD_FAULT` | B5 兼容扩展：原锁存位 API 不变；优先级、可恢复掩码、重试额度 | B5 |

注：`CLA_MOD_PI` 是已存在的目标架构单独构建功能，不是新的 L1/L2 通用 `MOD_*` 模块；`MOD_ENC_INC`、`MOD_HALL` 等在 L3 定义的符号**不得**列入本批次单模块矩阵。

## L2：尚未独立实现的规划项

| 批次/级别 | 模块 |
|---|---|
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
| G05 | 编码规范所述 NaN 安全限幅原先缺少通用基础 API | B2 已加入 `dpc_sat_nan_safe_f32/f64`；L3 安全输出归后续 B8 验收 |
| G06 | L1/math 旧 P0/P1 规划曾缺失或部分实现 | B2 数学 10 模块全部软件实现；L1/dsp 留 B3 处理 |
| G07 | L2 部分控制/测量能力较规划仍为子集 | B4 完成 16 个控制/参考；B5 完成 12 个测量/保护软件组件；B6–B7 继续处理剩余领域 |
| G08 | 旧主机单元/集成测试依赖累计 M 系列旗标，`HOST_BUILD_TESTS` 原先依赖 `MOD_PI` | B0 解除不必要依赖；按 Kconfig 源位置注册独立模块烟测；保留历史回归 |
| G09 | `ENABLE_F64=y` 的导出源文件原先匹配不到对应头文件 | B0 修复并增加外部消费端编译/链接测试 |
| G10 | 文档/参考实现/单测/基准的模块级镜像覆盖不完整 | B0 建立模板；B1–B7 每个触达模块按 D8 补齐 |
| G11 | D8 长跑、静态分析、真实目标板 WCET、评审与历史报告属于不同证据类别 | B8 按本轮新版本重新记录，不能继承旧版“通过” |
| G12 | 规划曾描述高级调制和新硬件假设 | 用户明确本轮不扩平台/拓扑，延后需更改功率级假设的项目 |

## 更新规则

- 发现文件新增不代表“完成”；更新任务、API、测试、性能/硬件记录之后才调整状态。
- 每次修改台账必须对应 Bx 任务，报告未验证项，必要时引用具体配置、命令及构建记录。
- Kconfig 下的模块总数以 `tools/ci/check_module_matrix.py` 检测结果为准；静态表是给人的规划注释，不充当配置源。
