# L3 数字电源拓扑扩展（FSBB / 交错 Buck / PSFB / 单相逆变 / 三相构网 VSG-PCS）

> 版本 `v1.2.0` 新增 5 个独立可裁剪的 L3 数字电源应用模块，挂接在 `L3 控制应用 → 数字电源与新能源`（`DC-DC 变换器` 与 `DC-AC 逆变与并网 / 构网 PCS` 子菜单）下，不污染既有 `M1/M2/M3` 兼容预设。  
> **安全边界**：本组模块输出软件级占空比、相位与 `pwm_enable` 许可请求，**不替代硬件死区、过流/过压比较器（Trip Zone）、变压器防磁偏、隔离与并网继电器保护**。

---

## 1. 四开关升降压变换器（`APP_FSBB` · `dpc_fsbb_f32`）

- **控制架构**：外环电压 PI（带 `dpc_softstart_f32` 软启动）输出电感电流参考，内环电流 PI 输出统一无量纲控制量 `u ∈ [0, 1 + duty_boost_max]`。
- **三工作区平滑重叠切换**（半宽 `band ∈ [0.02, 0.25]`）：
  - **Buck 区**（`u ≤ 1 - band`）：`duty_buck = clamp(u, duty_min, 1 - band)`，`duty_boost = 0`；
  - **Buck-Boost 过渡区**（`1 - band < u < 1 + band`）：令 `t = (u - (1 - band)) / (2 * band)`，线性混合 `duty_buck = (1 - band) + t * (duty_buck_max - (1 - band))`、`duty_boost = t * band`，在两端严格 C⁰ 连续且单调，避免 `Vin ≈ Vout` 附近模式抖动；
  - **Boost 区**（`u ≥ 1 + band`）：`duty_buck = duty_buck_max`，`duty_boost = min(u - 1, duty_boost_max)`。
- **保护与恢复**：输入欠/过压、输出过压、电感过流、非有限值/采样无效锁存，停机后调用 `dpc_fsbb_clear_f32()` 复位。

## 2. 多相交错并联 Buck（`APP_BUCK_IL` · `dpc_buck_il_f32`）

- **控制架构**：支持 2–4 相交错；公共电压外环 PI 输出总电流参考 `i_total_ref`，均分至当前 `active_phases` 活动相，每相运行独立电流 PI 以克服各相电感 DCR / MOSFET 导通电阻不对称实现精确均流；调用 `dpc_interleave_f32` 动态维护 `0, 1/N, 2/N, ...` 均匀相位偏移。
- **非对称动态切相/加相**：
  - **重载快加相**：每相参考电流超过 `shed_up_per_phase` 时立即加相，并以第 0 相当前占空比预置新相积分器，抑制切入冲击；
  - **轻载防抖减相**：软启动完成后且每相参考电流低于 `shed_down_per_phase` 持续 `shed_dwell_ticks` 拍时逐相减至 `min_phases`，自动重算剩余活动相的均匀交错相位。

## 3. 移相全桥隔离 DC-DC（`APP_PSFB` · `dpc_psfb_f32`）

- **控制架构**：电压外环 PI + 输出电感电流内环 PI 输出有效占空比 `effective_duty ∈ [0, duty_eff_max]`（上限 ≤ 0.90），输出超前桥臂相位 `0`、滞后桥臂移相 `0.5 * effective_duty`（0°–162°），两桥臂均为 50% 方波。
- **轻载 Burst 门控**：可选启用 `dpc_burst_f32`，根据归一化电流参考在极轻载时进入迟滞休眠（撤回 `pwm_enable` 并清内环积分），重载恢复时立即退出。
- **双侧保护**：一次侧与二次侧独立过流门限、一次侧母线欠/过压、二次侧过压与隔离硬件互锁 `interlock_ok`。

## 4. 单相全桥逆变器（`APP_INV_1PH` · `dpc_inv_1ph_f32`）

- **离网模式（`DPC_INV_1PH_OFFGRID`）**：`dpc_sinegen_f32` 生成 50/60 Hz 单位正弦并乘以 `dpc_softstart_f32` 幅值软启动，经电压外环准 PR（`dpc_pr_f32`）→ 电感电流内环准 PR + 电容电压前馈 → 归一化调制比输出双极性/单极性 SPWM（`dpc_spwm_1ph_run_f32`）。
- **并网模式（`DPC_INV_1PH_GRID_TIE`）**：`dpc_sogi_pll_f32` 跟踪单相电网相位，连续 `lock_samples` 拍满足 `d_axis > 0.3` 且 `|q_error| < lock_tol` 后方允许并网使能；按 `i_ref = ip_ref * cos(θ) + iq_ref * sin(θ)` 合成与电网同相/正交的电流参考，经电流 PR + 电网电压前馈输出 SPWM。

## 5. 三相构网型逆变器 / 储能 PCS（`APP_VSG_PCS` · `dpc_vsg_pcs_f32`）

- **功率与虚拟同步机（VSG）**：在 αβ 坐标系计算三相瞬时有功/无功功率并经 `dpc_lpf1_f32` 低通滤波；按摇摆方程 `J·ω_nom·(dω/dt) = (P_ref - P_meas) - D_p·(ω - ω_nom)` 积分得到内部电角度 `θ`，按 Q-V 下垂 `E = V_nom + k_q·(Q_ref - Q_meas)` 生成内部电动势幅值。
- **虚拟阻抗与双环 SVPWM**：在 dq 坐标系引入虚拟阻抗（`v_d* = E - R_v·i_d + X_v·i_q`，`v_q* = -R_v·i_q - X_v·i_d`），经 dq 电压外环 PI + 限幅 dq 电流内环 PI + `ωL` 解耦输出三相 SVPWM。
- **DSOGI-PLL 预同步（`DPC_VSG_MODE_PRESYNC`）**：利用 `dpc_dsogi_pll_f32` 提取 PCC 电网正序相角与幅值，注入有界角频/幅值纠偏量；当 `|Δθ| < sync_angle_tol` 且 `|ΔV| < sync_volt_tol` 连续保持 `sync_confirm` 拍后置位 `sync_ready = 1`，通知外部同期装置允许合闸切入 `DPC_VSG_MODE_GRID_TIED`。
