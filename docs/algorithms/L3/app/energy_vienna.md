# L3 新能源、电池管理与三相 Vienna 三电平整流（v1.3.0）

本文档说明 DPCK `v1.3.0` 新增的 4 个 L3 工业级应用模块的物理控制结构、Kconfig 依赖关系与软件仿真边界。全部模块均零动态分配、支持独立按需裁剪，并在参数非法、采样失效、互锁断开或越限时立即封波/清零并锁存故障，仅在外部明确观察到停机（`enable == 0`）后才允许 `*_clear_f32` 恢复。

## 1. 模块清单与 Kconfig 依赖

| 模块开关 | 头文件（`include/L3/app/power/`） | 自动引入的 L1/L2 依赖 | 适用场景 |
|---|---|---|---|
| `APP_MPPT` | `energy/dpc_mppt_f32.h` | `MOD_LPF1`, `MOD_RAMP`, `MOD_FAULT` | 光伏逆变器/光储一体机前端 PV 阵列最大功率追踪与限功率调度 |
| `APP_CHARGER` | `energy/dpc_charger_f32.h` | `MOD_DERATE`, `MOD_ENERGY`, `MOD_FAULT` | 车载充电机（OBC）、储能 PCS 电池管理、工业多段电池充电器 |
| `APP_BIDIR_DCDC` | `energy/dpc_bidir_dcdc_f32.h` | `MOD_PI`, `MOD_RAMP`, `MOD_FAULT` | 光储直流耦合、48V/400V 双向电池充放电与直流微网稳压 |
| `APP_VIENNA_PFC` | `pfc/dpc_vienna_pfc_f32.h` | `MOD_SRF_PLL`, `MOD_PI`, `MOD_TRANSFORM`, `MOD_FAULT` | 大功率直流充电桩、通信/服务器电源三相三电平高效率单向整流 |

---

## 2. 核心控制与物理架构

### 2.1 光伏 MPPT（`APP_MPPT`）

- **P&O 与变步长 INC**：支持固定步长扰动观察（`DPC_MPPT_ALGO_PO`，带功率死区防稳态抖动）与变步长电导增量（`DPC_MPPT_ALGO_INC`，步长随 `|dI/dV + I/V|` 按 `inc_gain` 自适应缩放并限幅在 `[step_min, step_max]`）。
- **局部遮挡全局扫描**：支持外部按需触发（`trigger_scan = 1`）或周期自动扫描（`scan_period_steps > 0`），按 `scan_step_v` 扫描 `[v_min, v_max]` 全电压区间记录全局最大功率点 `(best_scan_v, best_scan_p)`，扫描完成后直接锁定全局峰恢复局部精追。
- **限功率回退（Curtailment）**：当调度输入 `p_limit > 0` 且光伏滤波功率超过限幅死区时，向开路电压方向（`v_max`）平滑右移减小电流，在死区内保持稳态并输出 `DPC_MPPT_STATE_CURTAIL`。
- **内部信号链**：内置 PV 电压/电流一阶低通（`MOD_LPF1`）、决策分频（`update_div`）及电压参考输出斜坡（`MOD_RAMP`），可直接与下游同步 Buck / Boost / FSBB 电压环串联。

### 2.2 多段电池充电器（`APP_CHARGER`）

- **完整充电状态机**：`IDLE` → `TRICKLE`（低电压涓流预充）→ `CC`（恒流快充）→ `CV`（恒压吸收，连续 `term_confirm` 拍 `i_bat ≤ i_term` 判定截止）→ `FLOAT`（若 `v_float > 0`）或 `COMPLETE`（停机，跌破 `v_recharge` 自动复充）。
- **温度补偿与热降额**：按 `v_comp = clamp(v_nom + temp_comp_v_c * (temp_c - temp_ref_c), v_precharge, 0.98 * v_trip)` 修正 CV/Float 目标电压；通过 `MOD_DERATE` 在 `[derate_start_c, derate_end_c]` 线性削减输出电流上限，超出 `[temp_min_c, temp_max_c]` 立即故障锁存并置位诊断告警。
- **高精度能量/电量计量**：通过 `MOD_ENERGY` 与 Kahan 补偿安时积分器输出 `energy_wh [Wh]` 与 `charge_ah [Ah]`，并支持涓流超时（`max_trickle_s`）与总充电超时（`max_charge_s`）保护。

### 2.3 双向充放电同步 Buck/Boost DC-DC（`APP_BIDIR_DCDC`）

- **单一连续占空比过零无扰**：以同步半桥上管（Buck 管）占空比 `d_high = clamp((v_lv + PI_i(i_cmd - i_l)) / v_hv, duty_min, duty_max)` 统一调制，`d_low = 1 - d_high`。电流正值（HV→LV 充电）与负值（LV→HV 放电）在过零点完全连续，消除传统 Buck/Boost 模式切换毛刺。
- **三模式无扰切换与实时功率限幅**：
  - `DPC_BIDIR_MODE_CURRENT`：直接带符号电流指令（经 `MOD_RAMP` 斜坡限速）；
  - `DPC_BIDIR_MODE_HV_REG`：高压母线外环稳压（`i_cmd = -PI_hv(v_hv_ref - v_hv)`），支持负载取电放电与制动/发电回馈充电自动无扰穿越零点；
  - `DPC_BIDIR_MODE_LV_REG`：低压端口外环稳压（`i_cmd = +PI_lv(v_lv_ref - v_lv)`）。
  - 所有模式均结合瞬时 `v_lv` 按 `p_charge_max / v_lv` 与 `-p_discharge_max / v_lv` 动态收紧充放电电流界限，并在模式切换时预置新外环 PI 积分与斜坡状态实现无扰切换。

### 2.4 三相三电平 Vienna 整流器（`APP_VIENNA_PFC`）

- **SRF-PLL 锁相与总母线外环**：对三相电网相电压做等幅 Clarke + 归一化 `MOD_SRF_PLL` 锁相，连续 `lock_samples` 拍满足 `|q_error| < lock_tol` 且 `d_axis > 0.4` 后允许发波；总直流母线外环 PI 输出单向有功电流参考 `id_ref ∈ [0, current_limit]`。
- **dq 解耦电流内环**：按整流器正方向（流入整流器为正）执行前馈与交叉解耦：
  - `v_rd = v_gd + ωL·i_q - PI_d(id_ref - i_d)`
  - `v_rq = v_gq - ωL·i_d - PI_q(iq_ref - i_q)`
  - 输出电压矢量施加圆限幅 `|v_r| ≤ 0.56 · v_dc` 并带抗饱和积分冻结。
- **分裂母线中点电位平衡（零序注入）**：在 min-max 空间矢量零序 `m_sv` 基础上叠加中点平衡 PI 零序注入 `m_np = PI_np(v_dc_neg - v_dc_pos)`（限幅 `±np_inject_limit`），直接调节 `i_P - i_M` 使分裂电容压差 `v_dc_pos - v_dc_neg → 0` 而不扰动三相线电压与网侧正弦电流。
- **Vienna 开关占空比输出**：每相双向开关导通占空比 `duty_sw = clamp(1 - |mod_abc|, guard, 1 - guard)`，同时输出带零序调制波 `mod_abc` 与电流极性掩码 `i_polarity_mask`。

---

## 3. 软件 SIL 验证与工程安全边界

- 回归套件：`test/unit/L3/app/power/test_dpc_energy_vienna.c`（CTest `l3_energy_vienna`），覆盖单二极管/局部遮挡 PV 曲线、完整电池充放电周期、双向半桥过零与高压母线回馈稳压、三相 380 Vrms / 800 V 分裂母线 60 V 失衡自平衡及全量故障注入/恢复。
- **安全声明**：软件平均模型 SIL 与四平台交叉回归不替代真实功率级硬件安全设计。光伏直流防反灌/隔离、锂电硬件 BMS 单体监控与继电器切断、同步半桥硬件死区与 Trip Zone、Vienna 预充限流电阻/相序保护/并网谐波合规认证均须由外部硬件与系统级逻辑独立保证。
