# 7. L3 公共框架与电源/新能源/电机应用控制详解

本章面向工程应用开发者，按 Kconfig 菜单结构逐一详述 L3 层全部 **6 个公共运行框架 + 20 个电源/新能源应用 + 8 个电机/伺服应用 + 3 个电机传感/公共内核** 的**拓扑结构、控制闭环原理、关键配置与整定要点、典型调用时序及安全边界**。全部 37 个 L3 模块均在 `examples/` 下配有可直接编译运行的统一 C99 示例工程与 8 套准上板电源工程（见第 5 章）。

> **通用运行契约（所有 L3 应用统一遵守，v2.0.0 全线对齐）**：
> 1. 初始化 `*_init_f32(&inst, &cfg)` 完整校验有限性与范围，失败自动清零实例，保证不会带着半初始化状态运行；
> 2. 快环 `*_fast_step_f32(&inst, &in, &out)` 每次调用均完全覆写 `*out`，任何采样失效、互锁断开、输入空指针/非法使能（保持 `armed = 1`）、过压/欠压/过流/过速或非有限数值均立即置 `pwm_enable = 0`、输出清零并锁存统一故障位（`DPC_FAULT_*` 与 `DPC_APP_FAULT_*` 全位对齐）；
> 3. 故障恢复必须先在快环输入 `enable = 0` 确认停机，再由外部安全逻辑核查硬件状态后显式调用 `*_clear_f32(&inst)` 才能解锁；全线 `*_clear_f32(NULL)` 统一返回 `DPC_ERR_PARAM`。

---

## 7.1 L3 公共运行框架（6 个模块，`include/L3/app/common/`，完整串联见 `examples/host_common_framework/`）

| 模块 | 设计目的与核心机制 | 典型用法 |
|---|---|---|
| **`MOD_APP_COMMON`** (`dpc_app_common.h`) | 统一生命周期状态机（`IDLE → INIT → SOFTSTART → RUN → STOPPING → FAULT`）与全位对齐 L2 `DPC_FAULT_*` 的故障掩码；`dpc_app_pwm_permitted()` 采用白名单，仅允许 `SOFTSTART / RUN / STOPPING` 发波，严禁 `INIT` 预充期发 PWM | 作为所有电源/电机顶层应用的安全外骨骼，与 `dpc_seq` 联锁把关硬件发波总开关 |
| **`MOD_FSM`** (`dpc_fsm.h`) | 表驱动有限状态机（最多 64 状态 / 128 转移规则），无函数指针，兼容 MISRA 与 CLA | 用静态常量转移表管理整机运行模式（待机/正常/高功率/故障），避免深层 `if-else` 逻辑错乱 |
| **`MOD_RATEDIV`** (`dpc_ratediv.h`) | 多速率分频调度器，支持为每个慢速任务配置错峰初始相位 `phase` | 在 20–100 kHz 快环 ISR 中分频调度慢环、序控与监控任务，削平中断峰值负载 |
| **`MOD_PARAM_SHADOW`** (`dpc_param_shadow.h`) | 双缓冲无锁影子参数表（单写者后台 + 单读者快环，依托 L0 内存屏障） | 上位机/后台任务在线修改 PI 增益或目标值时，无需关中断即可在快环边界原子切换生效，绝无撕裂 |
| **`MOD_SEQ`** (`dpc_seq.h`) | 标准电源生命周期时序器：`INIT → SELF_TEST → PRECHARGE → SOFTSTART → RUN → STOP → FAULT → RECOVERY`；支持稳态运行后自动清零重试计数与 `STOP → INIT` 显式撤除使能联锁 | 统一管控自检、预充超时、软启就绪、受限故障自动恢复与永久锁死 |
| **`MOD_SCOPE`** (`dpc_scope_f32.h`) | 4 通道 × 256 点静态环形触发示波器，支持预触发、抽取分频、上升/下降沿触发、手动强制触发（`dpc_scope_force_trigger_f32`）、中止（`dpc_scope_abort_f32`）及弱序架构内存屏障 | 在快环中录制瞬态波形（如电压阶跃、过流跳闸前波形），配合 `dpck_tools.debug scope` 生成交互式 HTML 曲线 |

---

## 7.2 L3 DC-DC 变换器（10 个应用，`include/L3/app/power/dcdc/`）

### 1. 同步降压变换器 — `APP_BUCK`（`dpc_buck_f32.h`）
- **控制结构**：支持双模式——① 电压模式（`MOD_2P2Z` 直接输出占空比）；② 平均电流模式（外环电压 PI 输出电感电流参考，内环电流 PI 叠加输入前馈 `v_out / v_in` 输出占空比）。内置 `MOD_SOFTSTART` 软启动与过压/欠压/过流锁存。
- **整定要点**：电流环带宽取开关频率 `fs/10 ~ fs/8`，电压外环带宽取电流环的 `1/5 ~ 1/10`。

### 2. 同步升压变换器 — `APP_BOOST`（`dpc_boost_f32.h`）
- **控制结构**：外环电压 PI + 平均电感电流内环 PI + 可选稳态解析占空比前馈 `d_ff = 1 - Vin / max(Vout, Vin)`。首拍以 `max(vout, vin)` 预偏置软启动防止升压拓扑倒灌，强制约束 `duty_max <= 0.92` 以规避右半平面零点（RHPZ）失稳，饱和时按误差方向冻结内环积分。

### 3. 四开关升降压 — `APP_FSBB`（`dpc_fsbb_f32.h`）
- **控制结构**：针对输入电压跨越输出电压的宽范围场景（如 24–60 V 电池稳压至 48 V），以统一连续控制量 `u` 在 **Buck 区**（Boost 上管常通）、**Buck-Boost 过渡重叠区**（两桥臂协同调制，避免切区跳变）与 **Boost 区**（Buck 上管常通）之间实现 `C⁰` 无扰平滑切换。
- **整定要点**：合理设置过渡区重叠宽度 `overlap`（典型 `0.06–0.12`），兼顾切区纹波与导通损耗；硬件需保证两桥臂自举电容在常通状态下的充电机制。

### 4. 多相交错并联 Buck — `APP_BUCK_IL`（`dpc_buck_il_f32.h`）
- **控制结构**：支持 2–4 相交错运行。公共电压外环输出总电流参考并按当前激活相数 `N_act` 均分给各相独立电流 PI（自然消除各相电感 DCR 差异导致的不均流），通过 `MOD_INTERLEAVE` 输出均匀相移 `360° / N_act`。
- **动态切相/加相**：轻载时按防抖计数减相提升轻载效率；重载瞬态（单相电流越过 `shed_up`）**零延迟立即加相**，防止负载突增引发单相过流。

### 5. 移相全桥隔离 DC-DC — `APP_PSFB`（`dpc_psfb_f32.h`）
- **控制结构**：原边四管恒频 50% 占空比，通过调节超前/滞后桥臂移相角 `phase ∈ [0, 0.5]` 控制副边输出电压。内含电压/电流双环、软启动、轻载 `MOD_BURST` 迟滞休眠门控，以及原边与副边双侧过流保护。
- **硬件边界**：变压器防磁偏隔直电容/峰值电流限制、ZVS 自适应死区及副边同步整流驱动时序由外部硬件保证。

### 6. 双有源桥隔离变换器 — `APP_DAB_SPS` / `APP_DAB_EPS`（`dpc_dab_sps_f32.h` / `dpc_dab_eps_f32.h`）
- **控制结构**：`APP_DAB_SPS` 采用单移相（SPS）双向电压闭环，移相角符号自然决定能量正向/反向流动；`APP_DAB_EPS` 在安全 SPS 外移相环基础上引入副边桥臂内移相自由度（`MOD_PHASE_SHIFT_EPS`），用于拓宽宽电压比下的软开关区间并降低回流功率。

### 7. 半桥 LLC 谐振变换器 — `APP_LLC`（`dpc_llc_f32.h`）
- **控制结构**：启动时强制从最高安全开关频率 `f_max` 受控软启下降（保证工作在感性区避免容性直通），电压 PI 经 `MOD_PFM` 调节开关频率，严格钳位于 `[f_min_safe, f_max]` 之间，并在超轻载自动切入 `MOD_BURST` 间歇模式抑制空载过压。

### 8. 全桥 LLC 谐振变换器 — `APP_LLC_FB`（`dpc_llc_fb_f32.h`）
- **控制结构**：面向 1–10 kW 大功率隔离电源。高频移相软启动（锁定 `f_max` 将移相度由 `psm_min` 线性展开至 `1.0`，全程封锁 SR）；稳态由归一化电压 PI 输出 `u ∈ [0, 1]` 连续平滑映射至 **PSM 定频移相降压区**（`u < psm_split`）与 **PFM 变频区**（`u >= psm_split`）；支持宽降压工况**全桥↔半桥滞回切模**、轻载 `MOD_BURST` 与副边同步整流 `sr_enable` 滞回门控。

### 9. 双向 CLLC 谐振变换器 — `APP_CLLC`（`dpc_cllc_f32.h`）
- **控制结构**：面向车载 OBC 与高压光储双向隔离母线。正向（`FORWARD`）原边主动发波+副边 SR 稳 `v_sec`，反向（`REVERSE`）副边主动发波+原边 SR 稳 `v_pri`；运行中方向翻转时强制插入 `reversal_dwell_ticks` 拍全封波 **消磁驻留死区（`DEAD_DWELL`）**，复位 PI 与频率至 `f_max` 后预偏置无冲击重启新方向。

---

## 7.3 L3 PFC 功率因数校正与双向整流（4 个应用，`include/L3/app/power/pfc/`）

### 1. 单相桥式 Boost PFC — `APP_BOOST_PFC`（`dpc_boost_pfc_f32.h`）
- **控制结构**：低带宽母线电压外环（典型 `10–15 Hz`，抑制 100 Hz 二倍频纹波进入电流指令导致输入电流畸变）乘以 `MOD_SOGI_PLL` 锁相后的归一化正弦模板生成电流参考；高速平均电流内环叠加占空比前馈 `1 - |v_ac| / v_bus` 实现高功率因数（PF > 0.99）。

### 2. 单相无桥图腾柱 PFC — `APP_TOTEM_PFC`（`dpc_totem_pfc_f32.h`）
- **控制结构**：复用 Boost PFC 双环，在交流电压过零点引入工频慢臂（LF）安全换向状态机：设置过零禁区（deadband）、高频管封波空白时间（blanking）与电流极性一致性校验，防止过零换向尖峰炸管。

### 3. 三相三电平 Vienna 整流器 — `APP_VIENNA_PFC`（`dpc_vienna_pfc_f32.h`）
- **控制结构**：面向大功率充电桩与通信电源。`MOD_SRF_PLL` 锁相确认后，总直流母线外环输出单向有功电流参考 `id_ref ≥ 0`，dq 内环完成 `ωL` 交叉解耦与电网前馈；调制阶段在 min-max 零序注入基础上叠加 **分裂母线中点电位平衡 PI 零序注入** `m_np = PI_np(v_dc_neg - v_dc_pos)`，直接驱动 `|v_dc_pos - v_dc_neg| → 0`，输出三相双向开关导通占空比 `duty_sw = 1 - |m_abc|` 与电流极性掩码。

### 4. 三相两电平双向 PWM 整流器 / 有源前端 — `APP_AFE_3PH`（`dpc_afe_3ph_f32.h`）
- **控制结构**：面向四象限再生回馈变频前端与储能变流器。`MOD_SRF_PLL` 滞回锁定后，双向直流母线电压外环输出四象限有功电流指令 `id_ref ∈ [-current_limit_regen, +current_limit_rect]`，直流侧再生制动抬高母线时自动将能量无缝回馈电网并置位 `regen_active = 1`；dq 解耦内环结合内切圆限幅与方向抗饱和，经 `MOD_SVPWM` 输出三相六管互补占空比。

---

## 7.4 L3 DC-AC 逆变与并网 / 构网 PCS（3 个应用，`include/L3/app/power/dcac/`）

### 1. 单相全桥逆变器 — `APP_INV_1PH`（`dpc_inv_1ph_f32.h`）
- **离网模式**：`MOD_SINEGEN` 生成额定频率正弦电压参考，准谐振 `MOD_PR` 电压外环 + 电流内环输出双极性或单极性 `MOD_SPWM`，实现低 THD 稳压输出。
- **并网模式**：`MOD_SOGI_PLL` 连续锁定确认后，按有功/无功功率指令合成同步电流参考，由 `MOD_PR` 电流环跟踪网侧电流。

### 2. 三相两电平并网逆变器 — `APP_GRID_TIE`（`dpc_grid_tie_f32.h`）
- **控制结构**：`MOD_SRF_PLL` 锁定后执行 dq 解耦电流环与电网电压前馈，集成 **LCL 滤波电容电流有源阻尼**（`-k_damp · i_cap_dq` 抑制 LCL 谐振峰）与 LVRT/HVRT 电压跌落/骤升无功电流优先响应，输出三相 `MOD_SVPWM`。

### 3. 三相构网型逆变器 / 储能 PCS — `APP_VSG_PCS`（`dpc_vsg_pcs_f32.h`）
- **控制结构**：模拟同步发电机转子摇摆方程 `J·ω0·dω/dt = P_ref - P_meas - Dp·(ω - ω0)` 与 `Q-V` 无功下垂，提供惯量与一次调频支撑；内含 dq 虚拟阻抗、双环电压/电流 SVPWM 以及基于 `MOD_DSOGI_PLL` 的 PCC 预同步控制（持续监测相角差与幅值差，满足并网合闸条件时输出 `sync_ready = 1`）。

---

## 7.5 L3 新能源与电池管理（3 个应用，`include/L3/app/power/energy/`）

### 1. 光伏 MPPT — `APP_MPPT`（`dpc_mppt_f32.h`）
- **控制结构**：输出经 `MOD_RAMP` 限速的 PV 端口电压参考 `v_ref`（直接送给下游 Boost/FSBB 电压环）。支持 P&O 扰动观察、变步长电导增量 INC、局部遮挡周期/触发全局电压扫描（自动跳出局部极值锁定全局峰），以及电网限电时的平滑限功率回退（向开路电压侧减载）。

### 2. 多段电池充电器 — `APP_CHARGER`（`dpc_charger_f32.h`）
- **控制结构**：顶层充电管理状态机，输出温度补偿后的电压目标 `v_ref` 与高温降额后的电流上限 `i_ref`。完整支持 `TRICKLE → CC → CV → FLOAT / COMPLETE` 及跌破复充门限自动重充；内置 `MOD_DERATE` 高温线性降额、`MOD_ENERGY` 瓦时（Wh）积分与 Kahan 安时（Ah）累计、高/低温保护与阶段超时保护。

### 3. 双向充放电同步 Buck/Boost DC-DC — `APP_BIDIR_DCDC`（`dpc_bidir_dcdc_f32.h`）
- **控制结构**：以单一连续同步半桥上管占空比 `d_high = (v_lv + PI_i(i_cmd - i_l)) / v_hv` 统一实现正电流（HV→LV Buck 充电）与负电流（LV→HV Boost 放电），过零无切模毛刺；支持恒流 / 高压母线稳压 / 低压稳压三模式无扰切换与瞬时功率限幅。

---

## 7.6 L3 电机控制与工业伺服（8 个应用 + 3 个基础模块，`include/L3/app/motor/`）

### 基础内核与位置传感器（`MOD_FOC_CURRENT` / `MOD_ENC_INC` / `MOD_HALL`）
- **`MOD_FOC_CURRENT`**（及 `CLA_MOD_FOC_CURRENT`）：可独立复用的 FOC d/q 电流环内核（Clarke/Park、双 PI、反电势与交叉解耦、电压圆限幅防饱和、SVPWM 与死区补偿），可直接部署在 TI F28377S CLA1 协处理器。
- **`MOD_ENC_INC` / `MOD_HALL`**：分别解算增量编码器（处理计数器回绕与零位偏置）和 120° 三路霍尔（含扇区内速度积分角度插值与非法状态检测）的电角度与机械转速。

### PMSM FOC 完整应用（5 个，`include/L3/app/motor/foc/`）
- **`APP_MC_FOC`（编码器有感）**与 **`APP_MC_HALL`（霍尔有感）**：慢速速度 PI + 快速 `MOD_FOC_CURRENT` 双环，适合通用伺服、风机、泵类与电动车辆基础驱动。
- **`APP_MC_SMO`（中高速无感）**：预对齐 → I/f 开环加速 → `MOD_SMO` 反电势锁相接管闭环，适合轻载启动的风机/水泵/压缩机。
- **`APP_MC_MTPA_FW`（凸极 IPMSM MTPA + 弱磁 + 过调制）**：解析分配最大转矩电流比（充分利用磁阻转矩），高速区由电压圆闭环弱磁自动注入去磁 `id < 0` 并平滑衔接 `MOD_OVERMOD` 过调制，支持 1.5–3× 基速扩速。
- **`APP_MC_HFI`（高频注入零/低速无感 + SMO 融合）**：估计 d 轴脉振方波高频注入 + 二阶差分解调提取零速转子位置，结合磁路饱和正/负脉冲完成 N/S 极性辨识，实现零速重载无感启动，并在 `[omega_blend_lo, omega_blend_hi]` 内平滑加权切换至 `MOD_SMO` 同时撤出高频注入消除噪声。

### 工业伺服、BLDC 与参数辨识（3 个，`servo/` · `bldc/` · `ident/`）
- **`APP_MC_SERVO`（工业三环位置伺服）**：`MOD_SCURVE` 规划 + 位置/速度/电流三环 + 速度/加速度前馈 + 双级 `MOD_NOTCH` 机械谐振陷波，支持位置/速度/转矩三模式无扰切换与跟随误差超限保护。
- **`APP_MC_BLDC`（BLDC 六步方波驱动）**：支持三路霍尔正反转六步换相与无感反电势过零（ZCD）30° 延时换相（内置 `ALIGN → RAMP → CLOSED`、消磁屏蔽与堵转超时），配合速度/母线电流双环调速。
- **`APP_MOTOR_ID`（PMSM 参数自辨识）**：分阶段自动辨识定子电阻 `Rs`、交直轴电感 `Ld/Lq` 与永磁磁链 `ψf`，并按目标电流环带宽自动给出电流环 PI 参数 `Kp = L·ωc, Ki = Rs·ωc`。
