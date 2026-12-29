# 6. L1 / L2 核心算法原理与工程整定详解

本章按工程功能深入讲解 DPCK 中 L1（23 个基础数学与 DSP 模块）和 L2（56 个控制、同步观测、调制、测量保护模块）的**核心原理、关键数学公式、参数整定要点与调用时序**。所有 L1/L2 数值模块均提供单精度 `*_f32.h` 主源与自动生成的双精度 `*_f64.h` 镜像，可在 Kconfig 中按单模块独立裁剪。

---

## 6.1 L1 基础数学（10 个模块，`include/L1/math/`）

### 常用数学与安全运算（`MOD_CONST` / `MOD_BASIC` / `MOD_FASTMATH`）

- **核心机制**：`MOD_BASIC` 提供无分支限幅 `dpc_clamp_f32`、对称死区 `dpc_deadband_f32` 与变化率限幅 `dpc_slew_f32`；`MOD_FASTMATH` 提供 `dpc_sqrt_f32` / `dpc_rsqrt_f32` / `dpc_hypot_f32`（基于 L0 移植层，在 Zynq Cortex-A9 映射至 VFPv3 硬件指令，在 TI F28377S 映射至 TMU0 硬件指令，且对负输入与非有限输入做零安全钳位）。
- **工程注意**：快环内对电压圆归一化或向量幅值限幅时，优先使用 `dpc_port_rsqrt_f32(sq)` 避免 `sqrt + 除法` 双高延迟指令。

### 角度与三角函数（`MOD_ANGLE` / `MOD_TRIG`）

- **角度回绕约定**：
  - `dpc_angle_wrap_0_2pi_f32(θ)`：归一化至 `[0, 2π)`，适用于电机电角度、PLL 相位与查表索引。
  - `dpc_angle_wrap_pm_pi_f32(θ)` 与 `dpc_angle_diff_f32(a, b)`：归一化至 `[-π, π)`，用于计算周期角差（如 ATO / 预同步相角差），彻底消除 `0 ↔ 2π` 跨零跳变。
- **三角计算**：`dpc_trig_sincos_f32(θ, &sc)` 同拍输出正交 `sc.sin` 与 `sc.cos`（单次查表/硬件指令，供 Park / 逆 Park 复用）；`dpc_trig_atan2_f32(y, x)` 支持全象限角度解算。

### 查表、多项式、矩阵与统计（`MOD_INTERP1D` / `MOD_INTERP2D` / `MOD_POLY` / `MOD_MATRIX` / `MOD_STAT`）

- **1D/2D 查表**：用于磁链饱和曲线 `Ld(id, iq)`、效率图、NTC 温度非线性修正与死区电流映射。要求节点数组严格单调递增，初始化时校验边界，越界自动钳位在端点，绝不越界读内存。
- **Horner 多项式与小维矩阵**：`MOD_POLY` 采用霍纳法则降低乘加次数并抑制舍入误差；`MOD_MATRIX` 提供定长 2×2 / 3×3 / 4×4 矩阵乘法与求逆（零堆内存，供 EKF / 状态观测器使用）。
- **Welford 在线统计（`MOD_STAT`）**：普通接口单遍计算均值和总体方差。若直流偏置远大于纹波，
  普通更新的均值增量可能小于一个浮点间隔。此时可用补偿接口保留均值和平方和的舍入残差。

### 连续采样的非等距查表

温度、转速等缓变信号常在同一段内连续采样。对已初始化的非等距表，每个采样流保留一个独立的
`uint32_t segment = 0u;`，每拍调用 `dpc_interp1d_irregular_cached_f32(&table, x, &segment)`。
段下标应跨采样周期保存。双精度接口为 `dpc_interp1d_irregular_cached_f64`。

命中时只需确认查询点位于左闭右开区间。跨过一个边界时，检查移动方向上相邻区间的外侧边界即可确定新下标。内部节点归右段。跨越多个区间或缓存下标无效时，表内查询仍需最多 16 次二分比较。
缓存与表数据分开存放，不能在并发采样流之间共享可写下标。若每拍大幅跳段，
可直接调用 `dpc_interp1d_irregular_run_f32`，避免每次检查缓存。实时预算须覆盖未命中路径。

### 大直流偏置下的纹波统计

使用 `dpc_stat_compensated_init_f32(&s)` 初始化 `dpc_stat_compensated_f32_t`，逐点调用
`dpc_stat_compensated_update_f32(&s, sample)`。通过 `dpc_stat_variance_f32(&s.stats, &variance)`
读取总体方差。扣除已知偏置时按 `(s.stats.mean - bias) + s.mean_tail` 的顺序计算，避免低位再次丢失。
每次调用都应检查状态码，累计到一百万点后须读取结果并重新初始化。普通接口和补偿接口不能混用更新同一实例。

百万点测试的前半段为 799999.75，后半段为 800000.25。解析总体方差为 0.0625。
本机 GCC 8.1 单精度实测，普通接口返回 0.125，补偿接口返回约 0.062499985。
复测命令为 `python tools/ci/check_b2_longrun.py --generator Ninja`。

补偿实例比普通实例多两个同精度浮点数。每步仍只需一次除法，但增加了加减法，适用于后台测量。
它无法恢复采样时已被量化掉的信号。双精度接口使用相同的 `_f64` 后缀约定。

---

## 6.2 L1 数字信号处理（13 个模块，`include/L1/dsp/`）

### 坐标变换（`MOD_TRANSFORM`）

- **等幅 Clarke / Park 约定**（所有三相电源与电机模块统一遵循）：
  - `α = (2/3)·[a - 0.5·(b + c)]`，`β = (1/√3)·(b - c)`（保留三相含零序时的正确正交投影）。
  - `d = α·cosθ + β·sinθ`，`q = -α·sinθ + β·cosθ`（当 `α = V·cosθ, β = V·sinθ` 时，`d = V, q = 0`）。
  - 三相有功/无功功率公式：`P = 1.5·(vd·id + vq·iq)`，`Q = 1.5·(vq·id - vd·iq)`。

### IIR / FIR 滤波与抗脉冲（`MOD_LPF1` / `MOD_HPF1` / `MOD_BIQUAD` / `MOD_FIR` / `MOD_MAVG` / `MOD_MEDIAN`）

- **`MOD_LPF1`**：支持后向欧拉（`α = Ts / (τ + Ts)`，支持 CLA）与双线性 Tustin（`dpc_lpf1_tustin_*`，高频衰减更陡）。时间常数 `τ = 1 / (2π·fc)`。
- **`MOD_HPF1`** 在大直流偏置上提取小纹波时，先用 `dpc_hpf1_reset_f32(&hp, dc)` 将前一输入设为已知工作点。
  输入同号时先求相邻采样值的差，保留衰减中的小信号。异号时先将历史输出与当前输入相加，避免直接计算可能溢出的差值。
  输入和中间运算仍须有限且可表示。双精度接口使用 `_f64` 后缀。
- **`MOD_BIQUAD`**：Direct Form II Transposed（DF2T）结构，内部执行次正规数冲零与 Jury 稳定性校验，极点全部严格位于单位圆内；是 `MOD_PR` 与 `MOD_NOTCH` 的底层内核。
- **`MOD_MEDIAN`** 使用 3/5 点中值滤波剔除 ADC 开关毛刺。
- **`MOD_MAVG`** 支持 1 至 64 点窗口。窗口未满时，分母为实际采样数。每次更新用 TwoSum
  保留新旧样本之差的舍入残差，再按操作数的绝对值选择 FastTwoSum 的顺序，补偿窗口求和及归一化
  的舍入误差。这样可以在大脉冲移出后恢复小信号。
  例如，单点窗口依次输入 `1000000` 和 `0.015625`，第二次输出应为 `0.015625`。
  更新保持 O(1)，补偿会增加浮点运算量。请保留严格浮点运算顺序，并在目标平台复测快环耗时。
  如需定期重算窗口和，可在慢速维护路径调用 `dpc_mavg_rebase_f32` 或 `dpc_mavg_rebase_f64`。
  运行 `python tools/ci/check_b3_longrun.py --generator Ninja` 可复测混合幅值输入和一亿步长程漂移。

### 微分、积分与频域分析（`MOD_DIFF` / `MOD_INTEGRATOR` / `MOD_KALMAN1` / `MOD_GOERTZEL` / `MOD_SDFT` / `MOD_SYMCOMP`）

- **`MOD_DIFF`（带低通平滑微分）**：传递函数 `s / (τ·s + 1)`，用于编码器差分测速或前馈微分，典型取 `τ ≥ 5·Ts` 以抑制量化噪声放大。
- **`MOD_GOERTZEL` 与 `MOD_SDFT`**：精准提取单频（如基波 50 Hz 及 3/5/7/11 次谐波）复数幅值与相位，供 `MOD_THD` 与谐波抑制控制使用。
- **`MOD_SYMCOMP`（三相对称分量）**：基于 90° 移相（SOGI 输出）实时分解三相不平衡电网的正序、负序与零序分量，是电网不平衡穿越与负序抑制的核心基础。

---

## 6.3 L2 控制器与参考发生器（16 个模块，`include/L2/ctrl/`）

### 经典与电源数字补偿器（`MOD_PI` / `MOD_PID` / `MOD_2P2Z` / `MOD_3P3Z`）

| 模块 | 离散结构与特点 | 典型整定准则 |
|---|---|---|
| `MOD_PI` | 并联型抗饱和 PI（`u = kp·e + integ`），支持积分限幅、外部反计算跟踪与 CLA 加速 | 电机电流环：`kp = L·ωc`，`ki = Rs·ωc`（`ωc = 2π·fc`，通常 `fc ≤ fs/10`） |
| `MOD_PID` | 二自由度 2DOF PID（设定值加权 `b/c` + 微分不完全低通滤波 `N`） | 设定值阶跃要求低超调、同时要求强抗负载扰动时取 `b ∈ [0.3, 0.7]` |
| `MOD_2P2Z` / `MOD_3P3Z` | Type II（2 极 2 零）与 Type III（3 极 3 零）差分方程，可直接导入离线工具 `dpck_tools.design` 生成的 C99 结构体 | 电压模式 Buck 选 `3P3Z`（提供最高 140° 相位提升补偿 LC 双极点）；峰值/平均电流模式选 `2P2Z` |

### 交流谐振与周期抑制（`MOD_PR` / `MOD_NOTCH` / `MOD_REPETITIVE`）

- **准比例谐振（`MOD_PR`）**：`G(s) = kp + 2·kr·ωc·s / (s² + 2·ωc·s + ω0²)`，采用预畸变 Tustin 离散化，可在基波 `50/60 Hz` 或特定谐波频率处提供高增益实现交流正弦信号零静差跟踪（无须 dq 坐标变换，适用于单相逆变与单相 PFC）。
- **二阶陷波器（`MOD_NOTCH`）**：`G(s) = (s² + 2·ζz·ω0·s + ω0²) / (s² + 2·ζp·ω0·s + ω0²)`，其中 `ζz < ζp` 决定陷波深度（`20·log10(ζz/ζp)` dB），广泛用于抑制电机机械轴系谐振峰与单相母线二倍频 `100 Hz` 纹波。
- **周期重复控制（`MOD_REPETITIVE`）**：基于内模原理，以整工频周期延迟队列 `N = fs / f0` 一次性抑制所有整数次周期谐波，配合低通 Q 滤波器保证高频鲁棒稳定。

### 现代与非线性控制（`MOD_ADRC` / `MOD_SMC` / `MOD_DEADBEAT` / `MOD_FF` / `MOD_GAINSCHED`）

- **`MOD_ADRC`（线性自抗扰）**：一阶/二阶扩张状态观测器（LESO）实时估计总扰动（模型误差 + 未知负载）并前馈抵消，仅需整定控制带宽 `ωc` 与观测器带宽 `ωo ≈ (3~5)·ωc`。
- **`MOD_DEADBEAT`（无差拍）**：基于电感电流离散方程一步预测下一拍最优电压/占空比，动态响应达理论最快（1–2 拍），要求电感参数准确且有饱和限幅。
- **`MOD_GAINSCHED`（增益调度）**：随工况（如输入电压、负载电流或转速）分段线性插值切换 PI 增益，无须修改环路结构。

### 参考波形发生器（`MOD_RAMP` / `MOD_SOFTSTART` / `MOD_SCURVE` / `MOD_SINEGEN`）

- **`MOD_RAMP`**：独立配置上升/下降斜率，适用于电流、电压、速度参考限速。
- **`MOD_SOFTSTART`**：受控软启动参考发生器，`enable == 0` 自动归零，`enable == 1` 按斜率抬升并输出 `done` 到位标志。
- **`MOD_SCURVE`**：三阶限加加速度（Jerk）/加速度/速度 S 曲线规划，同拍输出平滑 `position`、`velocity`、`accel`，直接喂给伺服位置环与速度/加速度前馈。
- **`MOD_SINEGEN`**：相位连续正弦发生器，支持在线无跳变变频/变幅，供离网逆变参考与开环扫频使用。

---

<a id="l2-observer-tuning"></a>

## 6.4 L2 电网同步、状态观测与系统辨识（15 个模块，`include/L2/ctrl/observer/`）

### 电网锁相与测频（7 个：`MOD_SRF_PLL` / `MOD_SOGI` / `MOD_SOGI_PLL` / `MOD_SOGI_FLL` / `MOD_DSOGI_PLL` / `MOD_DDSRF_PLL` / `MOD_FREQMEAS`）

- **选型指南**：
  - 理想或轻度畸变三相电网 → `MOD_SRF_PLL`（开销最小，典型带宽 `20–35 Hz`）。
  - 单相电网（单相 PFC / 单相并网逆变） → `MOD_SOGI_PLL`（`k_sogi ≈ 1.414` 兼顾动态响应与谐波衰减）或 `MOD_SOGI_FLL`（直接锁频，频率大范围波动更稳健）。
  - 不平衡/跌落三相电网（构网 PCS / LVRT / APF） → `MOD_DSOGI_PLL` 或 `MOD_DDSRF_PLL`（滤除二倍频负序脉动，精准提取正序相位）。
- **锁定资格规范**：所有 L3 并网/整流应用均要求 `|q_error| < lock_tol` 且 `d_axis > 0.4` 连续保持 `lock_samples` 拍后才允许发波，避免合闸冲击。

### 角度与状态观测器（6 个：`MOD_ATO` / `MOD_SMO` / `MOD_FLUX` / `MOD_EKF` / `MOD_LUENBERGER` / `MOD_DOB`）

- **`MOD_ATO`**：二阶角度跟踪观测器，将含噪声的周期角度测量值平滑滤波并提取无滞后角速度，广泛用于编码器、霍尔与 HFI 解调输出。
- **`MOD_SMO` 与 `MOD_FLUX`**：中高速 PMSM 无感观测核心。`MOD_SMO` 内置边界层饱和函数、反电势低通与相位超前补偿 `ω·τ`，并在反电势不足时自动撤销 `valid` 资格；`MOD_FLUX` 在中高速下在线估算永磁磁链 `ψf` 供参数监测与无感辅助。
- **`MOD_EKF` / `MOD_LUENBERGER` / `MOD_DOB`**：分别用于非线性角度-速度最优滤波、一般二阶线性系统状态估计，以及负载扰动前馈观测补偿。

### 频率响应与自整定（2 个：`MOD_FRA` / `MOD_RELAY_TUNE`）

- **`MOD_FRA`**：在闭环运行中注入微小正弦扰动并执行整周期相关解调，在线测得任意频点的开环/闭环幅值（dB）与相位（deg），可配合 `dpck_tools.debug fra` 自动绘制 Bode 图并综合 Type II/III 补偿器。
- **`MOD_RELAY_TUNE`**：继电反馈辨识临界增益 `Ku` 与临界周期 `Tu`，辅助自动计算初始 PI/PID 参数。

---

## 6.5 L2 通用调制（13 个模块，`include/L2/pe/modulation/`）

| 分组 | 模块 | 核心原理与使用要点 |
|---|---|---|
| **三相逆变调制** | `MOD_SVPWM` / `MOD_THI` / `MOD_DPWM` / `MOD_OVERMOD` | `SVPWM` / `THI` 将直流母线电压利用率提升 15.47%（线性上限 `Vdc/√3`）；`DPWM` 每相每周期钳位 120° 降低约 33% 开关损耗；`OVERMOD` 实现线性区 → 模式 I → 模式 II → 六步平滑扩压 |
| **单相与脉冲修正** | `MOD_SPWM` / `MOD_MINPULSE` / `MOD_DEADTIME_COMP` | `SPWM` 支持单极性与双极性输出；`MINPULSE` 消除硬件无法响应的窄脉冲；`DEADTIME_COMP` 按相电流极性与线性过零带补偿死区电压损失，显著降低电机低速电流畸变 |
| **隔离与谐振调制** | `MOD_PHASE_SHIFT` / `MOD_PHASE_SHIFT_EPS` / `MOD_PFM` / `MOD_BURST` | `SPS/EPS` 生成双有源桥四桥臂移相起点；`PFM` 输出变频周期（用于 LLC）；`BURST` 以迟滞门控 + 最小驻留时间提升轻载效率并防音频噪声 |
| **并联与 EMI** | `MOD_INTERLEAVE` / `MOD_DITHER` | `INTERLEAVE` 为 2–4 相交错并联生成均匀相位偏移并在动态切相时自动重排；`DITHER` 周期性微调开关频率展宽 EMI 频谱峰值 |

---

## 6.6 L2 测量分析与软件保护（12 个模块，`include/L2/pe/`）

- **测量分析（7 个）**：
  - `MOD_ADC_CAL`：`phys = gain · (raw - offset)`，支持运行中零点校准；
  - `MOD_RMS` / `MOD_POWER` 的快环更新不执行开方。固定滑窗 RMS 每次更新为常数时间。
    慢环调用 `dpc_rms_window_read_f32` 或 `dpc_rms_window_read_f64` 时重新汇总当前窗口的平方值，
    再除以窗长并开方。读取耗时随窗长变化，最多读取 64 项。调用方须保证读取期间没有并发更新。
    在完整窗口上调用 `dpc_rms_window_crest_f32` 或 `dpc_rms_window_crest_f64` 可读取含直流分量的峰值因数。
    此慢环操作不修改状态，最多两遍扫描 64 项。窗口未满返回 `DPC_ERR_STATE`，全部平方值为零时返回
    `DPC_ERR_RANGE`。详见[峰值因数示例](../verification/numerics.md#window-crest-factor)。
    若要测量去掉直流后的纹波，用 `dpc_rms_ac_block_f32` 或 `dpc_rms_ac_block_f64` 处理 1 至 64 个有符号原始样本。
    该接口在后台两遍扫描样本，输入块在调用期间应保持不变，输出不得与输入重叠。
    现有 RMS 环只保留平方值，无法恢复原始符号。见[交流 RMS 示例](../verification/numerics.md#ac-rms)。
    `square_sum` 是滚动估计，可能因强脉冲抵消丢失低位，不能代替读取接口。
  - `MOD_ENERGY`：按幅值排序，用 FastTwoSum 分别保存单拍累加与补偿归并的舍入残差。扩展值为 `joule - compensation`，无法消除输入采样或乘法本身的误差。恰好达到 ±10⁹ J 不报警，超过边界即钳位并返回 `DPC_ERR_RANGE`。反向功率可使累计值离开边界，`saturated` 保持置位直到复位。单拍更新无循环、无除法；
    需要保留两个方向的总量时，使用 `dpc_energy_split_f32_t` 或 `dpc_energy_split_f64_t`。
    每个方向各占一个原计量实例。正功率计入 `forward`，负功率的绝对值计入 `reverse`，正负零不改变状态。
    两侧单独限幅到 10⁹ J。任一侧超限后应检查该侧的 `saturated`，另一侧仍可累计。
    只关心有符号净电能且两个方向的总量可能超过单侧上限时，继续使用原接口。
    若净电量远小于两个方向的累计量，可用 `dpc_energy_split_precise_f32` 或 `dpc_energy_split_precise_f64`
    替代普通更新。它分解功率和采样周期的高低位，将乘积残差并入累加器，要求严格浮点运算。
    该接口不能修复此前丢失的精度，建议从初始化开始使用同一更新方式。
    见[分计示例与测试](../verification/numerics.md#energy-split)。
  - `MOD_THD`：整周期 Goertzel 计算基波与 2–8 次谐波总畸变率；
  - `MOD_NTC`：5 点单调分段线性查表并内置开路/短路异常判定；
  - `MOD_ZCD`：带滞回窗口的交流过零点脉冲检测。
- **软件级保护（5 个）**：
  - `MOD_FAULT`：单写者 32 位故障位掩码锁存（`DPC_FAULT_INPUT/BUS/OVERCURRENT/OVERVOLTAGE/ENCODER/NUMERIC/ESTIMATOR`）与分级恢复策略；
  - `MOD_THRESH`：带滞回回差与连续超限计数滤波的阈值保护；
  - `MOD_I2T`：模拟功率器件/线缆热积累与冷却的反时限过流保护；
  - `MOD_DERATE`：在 `[start_c, end_c]` 温度区间内单调线性降额，非有限输入强制输出 `0`（安全关断）；
  - `MOD_PLAUSIBILITY`：双路冗余传感器一致性检查与去抖恢复判定。
