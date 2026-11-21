# L3 高端电机控制与工业伺服扩展（v1.4.0）

本文档说明 DPCK `v1.4.0` 新增的 4 个高端电机与工业伺服 L3 应用模块的物理模型、核心控制方程、Kconfig 依赖与软件 SIL 验证边界。全部模块均零动态内存分配、支持独立按需裁剪，并在参数非法、采样失效、互锁断开或越限时立即封波清零并锁存故障，仅在外部明确观察到停机（`enable == 0`）后才允许 `*_clear_f32` 恢复。

## 1. 模块清单与 Kconfig 依赖

| Kconfig 开关 | 头文件（`include/L3/app/motor/`） | 自动引入的 L1/L2/L3 依赖 | 典型应用 |
|---|---|---|---|
| `APP_MC_MTPA_FW` | `foc/dpc_mc_mtpa_fw_f32.h` | `MOD_PI`, `MOD_TRANSFORM`, `MOD_ANGLE`, `MOD_FASTMATH`, `MOD_SVPWM`, `MOD_OVERMOD`, `MOD_DEADTIME_COMP`, `MOD_FAULT` | 新能源汽车主驱、变频压缩机、高速永磁电主轴 |
| `APP_MC_SERVO` | `servo/dpc_mc_servo_f32.h` | `MOD_FOC_CURRENT`, `MOD_SCURVE`, `MOD_NOTCH`, `MOD_PI`, `MOD_ANGLE`, `MOD_FAULT` | 工业位置伺服驱动器、机械臂关节、CNC 进给轴 |
| `APP_MC_HFI` | `foc/dpc_mc_hfi_f32.h` | `MOD_PI`, `MOD_TRANSFORM`, `MOD_ANGLE`, `MOD_ATO`, `MOD_SMO`, `MOD_SVPWM`, `MOD_DEADTIME_COMP`, `MOD_FAULT` | 凸极永磁电机重载零速无感启动与全速域运行 |
| `APP_MC_BLDC` | `bldc/dpc_mc_bldc_f32.h` | `MOD_PI`, `MOD_RAMP`, `MOD_TRANSFORM`, `MOD_FAULT` | 无人机电调、风机/水泵、电动工具、低成本六步驱动 |

---

## 2. 核心控制原理与数学公式

### 2.1 IPMSM MTPA + 电压圆弱磁扩速 + 过调制（`APP_MC_MTPA_FW`）

- **解析 MTPA 分配**：对于凸极永磁同步电机（`Lq > Ld`，电磁转矩 `Te = 1.5·p·[ψf·iq + (Ld - Lq)·id·iq]`），给定定子合成电流幅值 `Is = |is_req|`，令 `a = ψf / [4·(Lq - Ld)]`，解析求得最优去磁电流：
  - `id_mtpa = a - sqrt(a² + 0.5·Is²)`（恒有 `id_mtpa ≤ 0`，当 `Is → ∞` 时趋近 `-Is/√2`）
  - `iq_mtpa = sign(is_req) · sqrt(max(Is² - id_mtpa², 0))`
  - 当电机为隐极机（`Lq ≈ Ld`）时自动退化为 `id_mtpa = 0, iq_mtpa = is_req`。
- **电压极限圆闭环弱磁（Field Weakening）**：实时比较电流内环输出电压幅值 `v_mag = sqrt(vd² + vq²)` 与弱磁启控电压圆半径 `v_lim = fw_v_ratio · Vdc`；当高速反电势使 `v_mag > v_lim` 时，弱磁外环 PI 输出负向附加去磁电流 `id_fw ∈ [id_fw_min, 0]`，合成 `id_ref = clamp(id_mtpa + id_fw, id_fw_min, 0)`，并按定子电流圆 `iq_cap = sqrt(max(i_max² - id_ref², 0))` 动态限幅 `iq_ref`，确保任何转速下严格满足 `id² + iq² ≤ i_max²`。
- **Holtz 双模过调制**：归一化 αβ 电压指令经 `MOD_OVERMOD` 平滑进入过调制模式 I / 模式 II / 六步区，同时在进入过调制区时冻结向圆外积分的电流 PI 轴，进一步拓展高母线利用率与高速转矩能力。

### 2.2 工业三环位置伺服（`APP_MC_SERVO`）

- **S 曲线轨迹与前馈**：位置模式下由 `MOD_SCURVE` 生成限加加速度（Jerk）、限加速度、限速度的平滑位置参考 `pos_ref`，并直接导出速度前馈 `traj.velocity` 与加速度前馈 `traj.accel`：
  - 位置外环：`vel_ref = clamp(kp_pos·(pos_ref - pos_fb) + kff_vel·traj.velocity, ±vel_limit)`
  - 速度中环：`iq_raw = PI_vel(vel_ref - vel_fb) + kff_acc·traj.accel`
- **双级机械谐振陷波**：`iq_raw` 串联两级独立可使能的二阶 Tustin 陷波器（`MOD_NOTCH`），精准衰减联轴器、皮带或机械臂双惯量谐振峰，允许大幅提高速度环与位置环带宽而不激起机械啸叫。
- **三模式无扰切换与保护**：支持 `POSITION` / `VELOCITY` / `TORQUE` 模式在线无扰切换（自动同步 S 曲线位置与速度环积分器），内置位置跟随误差超限（`|pos_err| ≥ pos_err_trip`）、飞车超速（`|vel_fb| ≥ vel_trip`）与过流/母线保护。

### 2.3 高频脉振方波注入零/低速无感 + SMO 融合（`APP_MC_HFI`）

- **脉振方波高频注入与二阶差分解调**：每拍在估计 `d_hat` 轴交替注入 `±v_hfi` 方波电压；采用三点二阶差分 `Δi_hf[k] = 0.5·(Δi_ab[k] - Δi_ab[k-1])` 彻底消除基波电流及其斜率 `di_fund/dt` 串扰，经 Park-q 投影与上拍极性 `prev_sign` 解调得到角度误差 `err_rad ≈ 0.5·sin(2·θ_err)`，送入 `MOD_ATO` 闭环锁角；同时采用相邻两拍均值 `0.5·(i_ab[k] + i_ab[k-1])` 零相移滤除 `fs/2` 高频电流供 FOC 基波内环使用。
- **磁路饱和 N/S 极性辨识**：由于定子铁芯饱和效应，沿真实 N 极施加正向脉冲时增量电感 `Ld` 略小、响应电流峰值更大。`POLARITY` 阶段先后沿估计 `d_hat` 轴注入正/负脉冲并施以主动阻尼快速归零泄流，若负脉冲峰值超过正脉冲峰值加余量 `pol_margin`，则立即将 `ato.theta` 翻转 `+π`，彻底消除 HFI 的 180° 磁极模糊。
- **HFI ↔ SMO 全速域平滑融合**：`RUN` 阶段并行运行中高速滑模观测器 `MOD_SMO`；当 `smo.valid == 1` 且电角速度进入 `[omega_blend_lo, omega_blend_hi]` 时，融合权重 `w` 在 `[0, 1]` 内限速平滑过渡，合成角度 `θ = wrap(θ_hfi + w·diff(θ_smo, θ_hfi))`，同时将高频注入幅值按 `(1 - w)·v_hfi` 渐降至 0（消除中高速高频啸叫）；高速区保持 `ato` 跟踪 `smo.theta`，使降速切回零速时无缝衔接。

### 2.4 BLDC 六步方波驱动（`APP_MC_BLDC`）

- **霍尔有感模式**：映射标准 120° 霍尔序列（`5→1→3→2→6→4`）至六步门控掩码 `DPC_BLDC_GATE_*`，支持正反转与边沿周期测速，检测到非法霍尔码 `0` 或 `7` 立即触发 `DPC_FAULT_ENCODER` 锁存封波。
- **反电势过零（ZCD）无感模式**：完整实现 `ALIGN`（预定位）→ `RAMP`（开环加速强拖至 `omega_e_handover`）→ `CLOSED`（反电势过零闭环）三段启动。闭环阶段每次换相后先等待 `demag_blank_ticks` 续流消磁屏蔽，再按步序监测悬空相端电压相对中点 `(va+vb+vc)/3` 的上升/下降过零，触发后精确延时 **30° 电角度（`step_period / 2`）** 换相，并配备单步未过零堵转超时保护（`DPC_FAULT_ESTIMATOR`）。

---

## 3. 软件 SIL 验证与工程安全边界

- 回归套件：`test/unit/L3/app/motor/test_dpc_motor_ext.c`（CTest `l3_motor_ext`），覆盖 IPMSM 磁阻增矩与 1.7× 基速深度弱磁、三环 S 曲线位置定位与双陷波、HFI 零速锁角 + 磁路饱和极性翻转 π + 零速带载加速平滑切换至 SMO、BLDC 霍尔与 ZCD 无感三段启动及全量故障注入/恢复。
- **安全声明**：软件平均模型 SIL 与四平台交叉回归不替代真实电机台架与功率安全验证。高速弱磁区母线失控泵升的主动短路保护（ASC）、工业伺服 STO 安全转矩关断与机械硬限位、HFI 高频铜铁损温升及 BLDC 硬件死区/逐波限流均必须由外部硬件安全回路独立保障。
