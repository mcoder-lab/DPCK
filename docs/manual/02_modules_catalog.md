# 2. 模块功能全览

DPCK 采用模块化按需裁剪设计，当前 `v2.0.0` 版本完整包含（共 **121 个可配置模块**，由 `modules.json` 单点真相源同步）：

- **L0 核心与移植层**：统一数据类型、数值安全与跨平台内联数学后端；
- **82 个独立可裁剪的 L1/L2 通用算法模块**（78 个 `f32`/`f64` 双精度镜像模块 + 1 个通用整数故障锁存 `MOD_FAULT` + 3 个零浮点 Q15/Q31 定点核心模块）；
- **6 个 L3 公共运行框架模块**（状态机、多速率分频、无锁参数影子、电源时序、触发示波器、统一生命周期与故障契约）；
- **28 个 L3 控制应用**（20 个数字电源与新能源应用 + 8 个电机与工业伺服应用）+ **3 个电机专用可复用子模块** + **2 个 TI CLA 加速模块**。

所有模块均可单独勾选，也可在勾选 L3 应用时自动拉起其依赖的 L1/L2 模块。需要查看某个函数的完整参数说明时，直接点击左侧「**四、C API 参考手册**」中对应的头文件，或阅读第 6、7 章原理与整定详解。

---

## 2.1 L0 核心与平台移植层（始终内置）

| 头文件 | 核心能力 |
|---|---|
| `L0/core/dpc_types.h` | 统一数值类型（`dpc_f32_t`、`dpc_f64_t`、`dpc_q15_t`、`dpc_q31_t`）、坐标结构体（`abc`/`ab`/`dq`）与状态码（`DPC_OK`、`DPC_ERR_PARAM`、`DPC_ERR_RANGE`、`DPC_ERR_STATE`、`DPC_ERR_NUMERIC`） |
| `L0/core/dpc_config.h` | Kconfig 唯一配置入口（自动包含生成的 `L0/core/dpc_autoconf.h` 与编译期校验 `dpc_config_check.h`） |
| `L0/core/dpc_finite.h` / `dpc_numeric.h` | 浮点有限值判定（`dpc_isfinite_*`）与可配置极小次正规数冲零（`dpc_flush_tiny_*`） |
| `L0/core/dpc_math_backend.h` | 三角/开方/倒数开方跨平台后端（支持标准 `libm`、多项式、ARM VFPv3、TI TMU0） |
| `L0/core/dpc_compiler.h` / `dpc_barrier.h` | 强制内联、`RAMFUNC` / `FASTDATA` 段放置宏与内存排序屏障 |
| `L0/core/dpc_assert.h` / `dpc_version.h` | 分级调试断言、库版本号查询 `dpc_version_get()` 与配置 SHA-256 哈希 `dpc_config_hash()` |

---

## 2.2 L1 基础数学（10 个模块，均支持 f32 / f64）

| Kconfig 开关 | 头文件（`L1/math/`） | 核心功能说明 |
|---|---|---|
| `MOD_CONST` | `dpc_const_f32.h` | 常用数学常量（π、2π、√3、√3/2 等高精度常量） |
| `MOD_BASIC` | `dpc_basic_f32.h` | 数值安全限幅（`clamp`）、死区（`deadband`）、符号、饱和加减与安全除法 |
| `MOD_ANGLE` | `dpc_angle_f32.h` | 有界电角度回绕（`[0, 2π)` / `[-π, π)`）、最短周期角差与度/弧度换算 |
| `MOD_TRIG` | `dpc_trig_f32.h` | 有界 `sin` / `cos` / `sincos` 与 `atan2`（自动对接 L0 硬件/多项式后端） |
| `MOD_FASTMATH` | `dpc_fastmath_f32.h` | 基于 L0 后端的 `sqrt` / `rsqrt`、幅值与常用快速数值函数 |
| `MOD_INTERP1D` | `dpc_interp1d_f32.h` | 等距与非等距只读查表一维线性插值（用于传感器标定、增益表等） |
| `MOD_INTERP2D` | `dpc_interp2d_f32.h` | 等距二维查表双线性插值（如 MTPA 电流表、效率/补偿曲面） |
| `MOD_POLY` | `dpc_poly_f32.h` | 有界系数多项式 Horner 升幂求值 |
| `MOD_MATRIX` | `dpc_matrix_f32.h` | 固定尺寸 `2×2`、`3×3`、`4×4` 矩阵加减、乘法、转置与求逆 |
| `MOD_STAT` | `dpc_stat_f32.h` | 在线统计：Welford 递推均值、方差、标准差与最小/最大值追踪 |

---

## 2.3 L1 数字信号处理 DSP（13 个模块，均支持 f32 / f64）

| Kconfig 开关 | 头文件（`L1/dsp/`） | 核心功能说明 |
|---|---|---|
| `MOD_TRANSFORM` | `dpc_transform_f32.h` | 等幅 Clarke / 反 Clarke 与正交 Park / 反 Park 坐标变换 |
| `MOD_LPF1` | `dpc_lpf1_f32.h` | 一阶低通滤波器（初始化预计算离散系数，支持动态复位） |
| `MOD_HPF1` | `dpc_hpf1_f32.h` | 一阶高通滤波器（支持后向欧拉与 Tustin 离散化） |
| `MOD_BIQUAD` | `dpc_biquad_f32.h` | 通用 DF2T 二阶节滤波器（低通/高通/带通/全通/级联基础） |
| `MOD_FIR` | `dpc_fir_f32.h` | 最多 32 抽头的定长有限冲激响应滤波器（零动态分配） |
| `MOD_MAVG` | `dpc_mavg_f32.h` | 最多 64 点的 O(1) 递推滑动平均滤波器 |
| `MOD_MEDIAN` | `dpc_median_f32.h` | 3 点与 5 点窗口中值滤波（滤除 ADC 尖峰毛刺） |
| `MOD_DIFF` | `dpc_diff_f32.h` | 一阶低通滤波平滑微分器 |
| `MOD_INTEGRATOR` | `dpc_integrator_f32.h` | 离散积分器（欧拉/梯形，支持限幅与角度回绕模式） |
| `MOD_KALMAN1` | `dpc_kalman1_f32.h` | 一维标量随机游走卡尔曼滤波器 |
| `MOD_GOERTZEL` | `dpc_goertzel_f32.h` | 最多 256 点的单频点 Goertzel DFT 谐波幅相提取 |
| `MOD_SDFT` | `dpc_sdft_f32.h` | 最多 64 点的单频滑动 DFT（支持显式重基准消除累积漂移） |
| `MOD_SYMCOMP` | `dpc_symcomp_f32.h` | 三相对称分量分解（正序 / 负序 / 零序提取） |

---

## 2.4 L2 控制器与参考生成（16 个模块，均支持 f32 / f64）

### 反馈与前馈控制器（12 个）

| Kconfig 开关 | 头文件（`L2/ctrl/controller/`） | 核心功能说明 |
|---|---|---|
| `MOD_PI` | `dpc_pi_f32.h`（及 `dpc_pi.h`） | 并联抗饱和 PI（条件积分）与独立高级 PI（支持钳位/反算抗饱和、冻结、无扰跟踪）；另有 `CLA_MOD_PI` |
| `MOD_PID` | `dpc_pid_f32.h` | 二自由度（2DOF）带滤波微分抗饱和 PID 控制器 |
| `MOD_2P2Z` | `dpc_2p2z_f32.h` | 二极二零（Type II）DF2T 限幅补偿器，支持 `immediate` + `precompute` 两阶段超低延时计算 |
| `MOD_3P3Z` | `dpc_3p3z_f32.h` | 三极三零（Type III）DF2T 限幅补偿器，适用于电压模式 Buck/Boost 等高相位裕度需求 |
| `MOD_PR` | `dpc_pr_f32.h` | 准比例谐振控制器（PR），用于单相/三相交流正弦电流无静差跟踪 |
| `MOD_NOTCH` | `dpc_notch_f32.h` | 二阶 Tustin 陷波器（抑制 2 倍工频纹波、LCL 谐振峰或机械共振） |
| `MOD_REPETITIVE` | `dpc_repetitive_f32.h` | 有限窗口周期重复控制器（最多 64 槽，抑制周期性谐波畸变） |
| `MOD_ADRC` | `dpc_adrc_f32.h` | 一阶线性自抗扰控制器（含二阶线性扩张状态观测器 LESO） |
| `MOD_SMC` | `dpc_smc_f32.h` | 边界层滑模控制器（削弱抖振、抗参数摄动） |
| `MOD_DEADBEAT` | `dpc_deadbeat_f32.h` | 一阶离散对象无差拍预测控制器 |
| `MOD_FF` | `dpc_ff_f32.h` | 三通道线性前馈叠加与输出限幅（如母线前馈、负载电流前馈） |
| `MOD_GAINSCHED` | `dpc_gainsched_f32.h` | 两节点线性增益调度器（随工况点平滑切换控制器参数） |

### 参考轨迹生成器（4 个）

| Kconfig 开关 | 头文件（`L2/ctrl/ref/`） | 核心功能说明 |
|---|---|---|
| `MOD_RAMP` | `dpc_ramp_f32.h` | 上升/下降速率独立可调的斜坡限制器 |
| `MOD_SOFTSTART` | `dpc_softstart_f32.h` | 从零起步的线性软启动参考生成器（电源/电机启动防冲击） |
| `MOD_SCURVE` | `dpc_scurve_f32.h` | 限制加加速度（Jerk）/加速度/速度的 S 曲线轨迹规划器 |
| `MOD_SINEGEN` | `dpc_sinegen_f32.h` | 相位连续的正弦参考波形发生器（扫频、开环测试、逆变参考） |

---

## 2.5 L2 电网同步、观测器与系统辨识（15 个模块，均支持 f32 / f64）

> 详细原理与整定公式见 [6. L1 / L2 核心算法原理与工程整定详解](06_l1_l2_algorithm_reference.md#64-l2-电网同步状态观测与系统辨识15-个模块includel2ctrlobserver)。

### 电网锁相与测频（7 个）

| Kconfig 开关 | 头文件（`L2/ctrl/observer/`） | 核心功能说明 |
|---|---|---|
| `MOD_SRF_PLL` | `dpc_srf_pll_f32.h` | 三相同步旋转坐标系锁相环（SRF-PLL） |
| `MOD_SOGI` | `dpc_sogi_f32.h` | 独立双线性二阶广义积分器（SOGI）正交信号发生器 |
| `MOD_SOGI_PLL` | `dpc_sogi_pll_f32.h` | 单相 SOGI-PLL 电网锁相环 |
| `MOD_SOGI_FLL` | `dpc_sogi_fll_f32.h` | 带幅值资格判定与限幅的 SOGI 频率锁定环（SOGI-FLL） |
| `MOD_DSOGI_PLL` | `dpc_dsogi_pll_f32.h` | 三相双 SOGI 正负序分离锁相环（抗电网不平衡与谐波） |
| `MOD_DDSRF_PLL` | `dpc_ddsrf_pll_f32.h` | 双同步参考系解耦锁相环（2θ 交叉耦合消除，强电网不平衡场景） |
| `MOD_FREQMEAS` | `dpc_freqmeas_f32.h` | 带滞回与超时丢脉冲判定的过零周期频率计 |

### 角度与电机/状态观测（6 个）

| Kconfig 开关 | 头文件（`L2/ctrl/observer/`） | 核心功能说明 |
|---|---|---|
| `MOD_ATO` | `dpc_ato_f32.h` | 角度跟踪观测器（从正余弦或编码器/反电势角度平滑提取角度与转速） |
| `MOD_SMO` | `dpc_smo_f32.h` | PMSM αβ 轴滑模反电势观测器（无感电机控制核心） |
| `MOD_FLUX` | `dpc_flux_f32.h` | 中高速 PMSM 永磁磁链电压模型观测器 |
| `MOD_EKF` | `dpc_ekf_f32.h` | 电角度/电角速度二状态扩展卡尔曼观测器（EKF） |
| `MOD_LUENBERGER` | `dpc_luenberger_f32.h` | 二状态离散线性 Luenberger 状态观测器 |
| `MOD_DOB` | `dpc_dob_f32.h` | 一阶离散对象输入端扰动观测器（负载扰动补偿） |

### 频率响应与自整定辨识（2 个）

| Kconfig 开关 | 头文件（`L2/ctrl/observer/`） | 核心功能说明 |
|---|---|---|
| `MOD_FRA` | `dpc_fra_f32.h` | 单频同步注入与锁相频率响应分析仪（在线扫 Bode 图） |
| `MOD_RELAY_TUNE` | `dpc_relay_tune_f32.h` | 带滞回的继电反馈临界增益/周期辨识（PID 整定辅助） |

---

## 2.6 L2 通用调制（13 个模块，均支持 f32 / f64）

| Kconfig 开关 | 头文件（`L2/pe/modulation/`） | 核心功能说明 |
|---|---|---|
| `MOD_SVPWM` | `dpc_svpwm_f32.h` | 三相两电平空间矢量脉宽调制（零序注入与扇区时间计算） |
| `MOD_SPWM` | `dpc_spwm_f32.h` | 单相双极性/单极性与三相归一化正弦脉宽调制（SPWM） |
| `MOD_DPWM` | `dpc_dpwm_f32.h` | 三相两电平不连续脉宽调制（DPWMMIN/MAX、DPWM0..3，降低开关损耗） |
| `MOD_THI` | `dpc_thi_f32.h` | 三相三次谐波注入调制（提升母线电压利用率 15.47%） |
| `MOD_OVERMOD` | `dpc_overmod_f32.h` | Holtz 双模空间矢量过调制（线性区 → 模式 I → 模式 II → 六步平滑过渡） |
| `MOD_MINPULSE` | `dpc_minpulse_f32.h` | 单相/三相最小脉宽限制与窄脉冲消除 |
| `MOD_DEADTIME_COMP` | `dpc_deadtime_comp_f32.h` | 按相电流极性与过零过渡区补偿逆变桥死区电压畸变 |
| `MOD_PHASE_SHIFT` | `dpc_phase_shift_f32.h` | 双有源桥（DAB）单移相（SPS）双桥相位指令计算 |
| `MOD_PHASE_SHIFT_EPS` | `dpc_phase_shift_eps_f32.h` | 双有源桥扩展移相（EPS）四桥臂周期起点计算 |
| `MOD_PFM` | `dpc_pfm_f32.h` | 变频脉冲频率调制（PFM，含频率平滑与周期换算，适用于 LLC） |
| `MOD_INTERLEAVE` | `dpc_interleave_f32.h` | 多相交错并联 PWM 均匀相位偏移与动态切相 |
| `MOD_BURST` | `dpc_burst_f32.h` | 轻载间歇运行（Burst Mode）迟滞门控与最小驻留时间控制 |
| `MOD_DITHER` | `dpc_dither_f32.h` | 开关频率展频抖动调制（三角波与伪随机，降低 EMI 峰值） |

---

## 2.7 L2 测量分析与软件保护（12 个模块，均支持 f32 / f64）

### 测量与信号标定（7 个）

| Kconfig 开关 | 头文件（`L2/pe/measure/`） | 核心功能说明 |
|---|---|---|
| `MOD_ADC_CAL` | `dpc_adc_cal_f32.h` | ADC 原始码到物理量的偏置扣除与增益标定 |
| `MOD_RMS` | `dpc_rms_f32.h` | 均方根有效值估计（快环仅做平方平均，开方延迟到慢环读取） |
| `MOD_POWER` | `dpc_power_f32.h` | 单相有功功率、视在功率与功率因数（PF）估计 |
| `MOD_ENERGY` | `dpc_energy_f32.h` | 基于 Kahan 补偿的有功电能双向累积（防长时浮点精度丢失） |
| `MOD_ZCD` | `dpc_zcd_f32.h` | 带滞回窗口的交流过零点检测（ZCD） |
| `MOD_THD` | `dpc_thd_f32.h` | 同步整周期 Goertzel 总谐波畸变率（THD，最高支持 8 次谐波） |
| `MOD_NTC` | `dpc_ntc_f32.h` | 单调 5 节点 NTC 分压查表温度换算，内置传感器断路/短路故障检测 |

### 软件级保护（5 个）

| Kconfig 开关 | 头文件（`L2/pe/protect/`） | 核心功能说明 |
|---|---|---|
| `MOD_FAULT` | `dpc_fault.h` | 单写者位掩码故障锁存与受控清除 |
| `MOD_THRESH` | `dpc_thresh_f32.h` | 高阈值滞回比较与连续超限滤波计数判定 |
| `MOD_I2T` | `dpc_i2t_f32.h` | 反时限 I²t 过流热模型积累、散热冷却与锁存保护 |
| `MOD_DERATE` | `dpc_derate_f32.h` | 随温度升高单调削减功率/电流限幅系数（异常输入强制归零） |
| `MOD_PLAUSIBILITY` | `dpc_plausibility_f32.h` | 双路冗余传感器差值合理性检查、去抖与恢复资格判定 |

---

## 2.8 L3 公共运行框架（6 个独立基础设施模块）

无需绑定任何具体电源或电机拓扑，所有工程均可直接选用 `include/L3/app/common/` 中的实时框架组件：

| Kconfig 开关 | 头文件（`L3/app/common/`） | 核心功能说明 |
|---|---|---|
| `MOD_APP_COMMON` | `dpc_app_common.h` | 统一应用生命周期状态机（IDLE→INIT→SOFTSTART→RUN→STOPPING→FAULT）与白名单发波门控 |
| `MOD_FSM` | `dpc_fsm.h` | 表驱动有限状态机（无函数指针、支持最多 64 状态 / 128 规则，兼容 MISRA 与 CLA） |
| `MOD_RATEDIV` | `dpc_ratediv.h` | 多速率分频调度器，支持初始相位错峰以削平快速中断峰值 CPU 占用 |
| `MOD_PARAM_SHADOW` | `dpc_param_shadow.h` | 跨上下文（后台写、快环读）无锁双缓冲参数影子更新，在线调参不关中断、不撕裂 |
| `MOD_SEQ` | `dpc_seq.h` | 通用电源生命周期时序器（初始化 → 自检 → 预充电 → 软启动 → 运行 → 停机 → 故障 → 受限恢复） |
| `MOD_SCOPE` | `dpc_scope_f32.h` | 4 通道 × 256 点静态环形触发示波录波器（支持预触发、抽取与边沿触发，方便 JTAG/串口导波形） |

---

## 2.9 L3 数字电源与新能源参考应用（20 个，`include/L3/app/power/`）

勾选下列任一应用开关时，Kconfig 会自动启用其所需的 L1/L2 依赖模块。各应用控制架构、参数整定与安全边界详解见 [7. L3 公共框架与电源/新能源/电机应用控制详解](07_l3_application_reference.md)。

### 2.9.1 DC-DC 变换器（10 个，`power/dcdc/`）

| Kconfig 开关 | 头文件 | 拓扑与控制特性 |
|---|---|---|
| `APP_BUCK` | `power/dcdc/dpc_buck_f32.h` | 同步 Buck：支持电压模式（2P2Z）与平均电流模式（双 PI）、软启动、过压/欠压/过流锁存 |
| `APP_BOOST` | `power/dcdc/dpc_boost_f32.h` | 同步 Boost：电压/电感电流双环、解析占空比前馈 `1-Vin/Vout`、预偏置软启动与 RHPZ 上限保护 |
| `APP_FSBB` | `power/dcdc/dpc_fsbb_f32.h` | 四开关升降压（FSBB）：Buck / Buck-Boost / Boost 三区平滑无扰切换与双环控制 |
| `APP_BUCK_IL` | `power/dcdc/dpc_buck_il_f32.h` | 多相交错并联 Buck（2–4 相）：公共电压外环、每相独立均流、L2 交错相位分配与动态切相/加相 |
| `APP_PSFB` | `power/dcdc/dpc_psfb_f32.h` | 移相全桥隔离 DC-DC（PSFB）：移相双环、软启动、轻载 Burst 门控与原副边过流保护 |
| `APP_DAB_SPS` | `power/dcdc/dpc_dab_sps_f32.h` | 隔离式双有源桥 DAB（单移相 SPS）：双向电压闭环、软启动与故障互锁 |
| `APP_DAB_EPS` | `power/dcdc/dpc_dab_eps_f32.h` | 隔离式双有源桥 DAB（扩展移相 EPS）：保留 SPS 安全电压环，增加桥臂内移相自由度 |
| `APP_LLC` | `power/dcdc/dpc_llc_f32.h` | 半桥 LLC 谐振变换器：高频安全软启动、PFM 电压闭环与轻载 Burst 切换 |
| `APP_LLC_FB` | `power/dcdc/dpc_llc_fb_f32.h` | 全桥 LLC 谐振变换器：高频移相软启、PFM+PSM 混合调制、可选全半桥切模、Burst 与副边 SR 门控 |
| `APP_CLLC` | `power/dcdc/dpc_cllc_f32.h` | 双向 CLLC 谐振变换器：正反向 PFM+PSM、换向死区消磁驻留与原/副边互斥 SR 门控 |

### 2.9.2 PFC 功率因数校正与双向整流（4 个，`power/pfc/`）

| Kconfig 开关 | 头文件 | 拓扑与控制特性 |
|---|---|---|
| `APP_BOOST_PFC` | `power/pfc/dpc_boost_pfc_f32.h` | 单相桥式 Boost PFC：母线电压外环 + 电网同步平均电流内环 |
| `APP_TOTEM_PFC` | `power/pfc/dpc_totem_pfc_f32.h` | 单相无桥图腾柱 PFC：过零工频桥臂换向状态机与安全互锁 |
| `APP_VIENNA_PFC` | `power/pfc/dpc_vienna_pfc_f32.h` | 三相三电平 Vienna 整流器：SRF-PLL 锁相、总母线外环、分裂母线中点平衡零序注入与 dq 解耦电流内环 |
| `APP_AFE_3PH` | `power/pfc/dpc_afe_3ph_f32.h` | 三相两电平双向 PWM 整流器 / 有源前端（AFE）：SRF-PLL、双向母线外环、dq 解耦与 SVPWM 四象限回馈 |

### 2.9.3 DC-AC 逆变与并网 / 构网 PCS（3 个，`power/dcac/`）

| Kconfig 开关 | 头文件 | 拓扑与控制特性 |
|---|---|---|
| `APP_INV_1PH` | `power/dcac/dpc_inv_1ph_f32.h` | 单相全桥逆变器：离网 PR 电压/电流双环 + 并网 SOGI-PLL 同步电流环（SPWM） |
| `APP_GRID_TIE` | `power/dcac/dpc_grid_tie_f32.h` | 三相两电平并网逆变器：SRF-PLL、dq 解耦电流环、SVPWM 与 LCL 电容电流有源阻尼 |
| `APP_VSG_PCS` | `power/dcac/dpc_vsg_pcs_f32.h` | 三相构网型逆变器 / 储能 PCS：VSG 摇摆方程、Q-V 下垂、虚拟阻抗、DSOGI-PLL 预同步与离并网切换 |

### 2.9.4 新能源与电池管理（3 个，`power/energy/`）

| Kconfig 开关 | 头文件 | 拓扑与控制特性 |
|---|---|---|
| `APP_MPPT` | `power/energy/dpc_mppt_f32.h` | 光伏 MPPT：P&O / 变步长电导增量（INC）、局部遮挡全局电压扫描与限功率回退模式 |
| `APP_CHARGER` | `power/energy/dpc_charger_f32.h` | 多段电池充电器：Trickle→CC→CV→Float→Complete 状态机、温补、热降额与 Kahan Wh/Ah 累计 |
| `APP_BIDIR_DCDC` | `power/energy/dpc_bidir_dcdc_f32.h` | 双向充放电同步 Buck/Boost DC-DC：单连续占空比过零无扰切换、恒流/高压稳压/低压恒压三模式与功率限幅 |

---

## 2.10 L3 电机控制与工业伺服（8 个应用 + 3 个基础模块，`include/L3/app/motor/`）

### 2.10.1 位置传感器与电流环内核（`motor/sensor/` · `motor/foc/`）

| Kconfig 开关 | 头文件 | 核心功能说明 |
|---|---|---|
| `MOD_ENC_INC` | `motor/sensor/dpc_enc_inc_f32.h` | 增量式编码器电角度与机械转速解算（支持计数器回绕与零位偏置） |
| `MOD_HALL` | `motor/sensor/dpc_hall_f32.h` | 三路 120° 霍尔状态转换、双向边沿测速与扇区内角度插值 |
| `MOD_FOC_CURRENT` | `motor/foc/dpc_foc_current_f32.h` | 可独立复用的 d/q 电流环内核（解耦、电压圆限幅、SVPWM、死区补偿；另有 `CLA_MOD_FOC_CURRENT`） |

### 2.10.2 PMSM FOC 完整应用（5 个，`motor/foc/`）

| Kconfig 开关 | 头文件 | 核心功能说明 |
|---|---|---|
| `APP_MC_FOC` | `motor/foc/dpc_mc_foc_f32.h` | 增量式编码器有感 PMSM FOC（慢速速度环 + 快速 d/q 电流环 + 保护） |
| `APP_MC_HALL` | `motor/foc/dpc_mc_hall_f32.h` | 三路 120° 霍尔有感 PMSM FOC（边沿测速、扇区内角度插值 + 速度/电流双环） |
| `APP_MC_SMO` | `motor/foc/dpc_mc_smo_f32.h` | 无感 PMSM FOC（预对齐 → I/f 开环加速 → SMO 反电势锁相平滑切入闭环） |
| `APP_MC_MTPA_FW` | `motor/foc/dpc_mc_mtpa_fw_f32.h` | 凸极 IPMSM 解析 MTPA 分配、电压圆闭环弱磁扩速与 Holtz 双模过调制 |
| `APP_MC_HFI` | `motor/foc/dpc_mc_hfi_f32.h` | 高频脉振方波注入（HFI）零/低速无感、磁路饱和极性辨识与中高速 SMO 平滑融合 |

### 2.10.3 工业伺服、BLDC 与参数辨识（3 个，`servo/` · `bldc/` · `ident/`）

| Kconfig 开关 | 头文件 | 核心功能说明 |
|---|---|---|
| `APP_MC_SERVO` | `motor/servo/dpc_mc_servo_f32.h` | 工业三环位置伺服：S 曲线规划、位置/速度/电流三环、速度/加速度前馈与双级机械谐振陷波 |
| `APP_MC_BLDC` | `motor/bldc/dpc_mc_bldc_f32.h` | BLDC 六步方波驱动：霍尔正反转换相与反电势过零（ZCD）30° 延时无感换相 + 速度/电流双环 |
| `APP_MOTOR_ID` | `motor/ident/dpc_motor_id_f32.h` | PMSM 参数分阶段自辨识（Rs、Ld、Lq、永磁磁链 ψf）与电流环 PI 自动整定 |
