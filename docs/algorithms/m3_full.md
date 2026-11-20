# M3 隔离式电源、并网及电机辨识软件实现

> **范围：M3.1 + M3.2 软件模块**。本说明以 `docs/spec/DPCK_Architecture_Plan.md` 第 15 节和 `docs/spec/DPCK_Decisions.md` 的现行约定为准；`docs/algorithms/m3.md` 保留此前 M3.1 切片的独立记录。**SIL/QEMU 通过并不代表高压、并网、电机或功率板的硬件安全验收通过。** 本项目只计算控制命令，不生成可直接连接到门极驱动器的安全时序。

## M3 已提供的软件模块

| 分层 | 模块 / 接口 | 实现内容 |
|---|---|---|
| L2 | `dpc_phase_shift_f32/f64` | DAB SPS 单移相周期命令 |
| L2 | `dpc_phase_shift_eps_f32/f64` | EPS 二次桥对称内移相；四个 50% 桥臂起点 |
| L2 | `dpc_pfm_f32/f64` | 变频指令的上下界和最大变化率 |
| L2 | `dpc_burst_f32/f64` | 迟滞 Burst、最短导通/关闭拍数 |
| L2 | `dpc_interleave_f32/f64` | 2–16 相交错时序偏移 |
| L2 | `dpc_fra_f32/f64` | 单频正弦注入、同步检波、复数增益；逐频扫频由上层调度 |
| L2 | `dpc_flux_f32/f64` | PMSM 中高速 q 电压方程磁链观测及低速失效资格 |
| L3 | `dpc_dab_sps_f32` | 双向电压 PI、参考软启动、锁存保护、SPS 桥式命令 |
| L3 | `dpc_dab_eps_f32` | 复用 DAB SPS 安全状态机，增加 EPS 四桥臂时序 |
| L3 | `dpc_llc_f32` | PFM 电压闭环、最高频率软启动、Burst 与谐振电流软件保护 |
| L3 | `dpc_totem_pfc_f32` | 复用单相 Boost PFC 双环，新增带极性的慢桥臂许可、过零空白 |
| L3 | `dpc_grid_tie_f32` | 三相 SRF-PLL 锁定资格、dq 电流环、LCL 电容电流阻尼、SVPWM |
| L3 | `dpc_motor_id_f32` | PMSM Rs/Ld/Lq/ψf 分阶段最小二乘及电流 PI 带宽整定 |

L2 的 f64 由 `tools/codegen/gen_precision.py` 从手写 f32 源码生成并一致性检查；L3 仍以 f32 为主。F28377S 仅使用明确支持的 CLA1 内核，不能把 L3 整体自动移植到 CLA。

## DAB EPS 的周期相位及功率边界

`dpc_phase_shift_eps_run_f32(outer,inner,...)` 按以下约定生成逻辑桥臂上升沿；单位均为一个**开关周期的分数**，不是弧度或寄存器 tick：

```text
primary_a   = 0
primary_b   = 0.5
secondary_a = (outer + inner) modulo 1
secondary_b = (outer + 0.5 - inner) modulo 1
duty        = 0.5 on every leg
outer       ∈ [-phase_limit,phase_limit], phase_limit ≤ 0.25
inner       ∈ [0,0.2], inner+phase_limit ≤ 0.45
```

内移相为零时严格退化成 SPS；二次侧两个桥臂的相对偏移使差分桥电压出现三电平零矢量。**本实现是固定内移相的 EPS 软件切片，不具备自动 ZVS 优化、TPS、变压器磁通偏置估计、同步整流或硬件死区生成。** `dpc_dab_eps_fast_step_f32` 利用 SPS 控制器执行同拍电压/电流/联锁检查，故障时完整清零移相与 PWM 许可，并锁存直至真实停机。

SIL 用独立的每周期 128 点四桥臂方波积分计算漏感电流（移除积分的直流偏置），再积分二次侧瞬时功率；对比 SPS 公式、EPS 的降功率效果与反向传功。控制回路加入上一周期 PWM 更新延迟及外部 RC 负载/母线阶跃。此模型比理想平均 SPS 功率方程更能检查相位符号，但仍未包含开关器件损耗、寄生参数、偏磁或实际峰值保护传播延迟。

## LLC：有界调频及轻载运行

`dpc_llc_init_f32` 要求 `frequency.initial == frequency.freq_max`，`frequency.freq_min >= inductive_floor`，电压 PI 控制输出下限为零、上限不超出可用调频区间；所有采样周期必须一致。允许启动前输出已有可测预充电压，`vout < v_out_min`、输入母线越窗、谐振电流过限、非有限输入或硬件联锁缺失均锁存故障。

```text
ramped_reference ← softstart(reference)
decrease_hz      ← PI(ramped_reference - vout)
frequency_target ← freq_max - decrease_hz
frequency        ← PFM_slew_limit(frequency_target)
allow_pwm        ← Burst_hysteresis(load_norm) AND all safety conditions
```

Burst 关闭期间电压 PI 复位、下一次运行从最高频率重新起步；`duty=0.5`，实际周期同步/死区/停启、同步整流和容性工作区辨别由 BSP 与独立保护硬件完成。`inductive_floor` 只是**保守频率下限**，不能自动判定谐振腔失去感性。SIL 是独立的频率相关一阶/FHA 风格简化增益模型，验证输入、负载和输出参考阶跃以及 Burst 保护；不构成实测 LLC 谐振腔模型或整个功率段的 ZVS 合规证据。

## 图腾柱无桥 PFC 的慢桥臂状态机

`dpc_totem_pfc_f32` 复用现有 `dpc_boost_pfc_f32` 的 SOGI-PLL（仅诊断）、母线慢 PI、电流快 PI 与前馈，另对 `vac` 实际正负号判断 `lf_positive` / `lf_negative`。电压进入 `±polarity_band` 时两个慢臂及高频输出全部请求关断；每次极性变更后禁止高频 PWM 至少 `blank_samples` 拍。若远离过零时电流方向与电压极性不符且超过 `reversal_current`，立即锁存输入故障。

**软件许可不是硬件的低频桥臂极性切换顺序**：真实换向仍需要驱动欠压锁定、上下桥臂互锁、外部电网同步许可、快速比较器及采样时间对齐。测试包含每次换向的全关闭区、负半周、母线和负载阶跃，并计算简化平均模型下的 PF 与基波之外电流谐波。

## 三相并网电流控制

配置 `dpc_grid_tie_cfg_f32_t` 提供 SRF-PLL、d/q PI、网侧电感、LCL 电容电流阻尼系数、过流/过压阈值、最小脉宽、锁相误差门限与连续锁定拍数。每拍先校验采样及外部 `grid_valid` / `interlock_ok`，再计算

```text
alpha_beta(grid_v, i_grid, i_cap) ← Clarke(abc)
theta, omega                     ← SRF-PLL(normalized grid_v)
lock_count                       ← consecutive |PLL q error| < lock_tol
(vd, vq)                         ← (grid_d,grid_q)
                                   + PI(id_ref-id,iq_ref-iq)
                                   + (-omega*L*iq, +omega*L*id)
                                   - damping*(icap_d,icap_q)
duty                             ← SVPWM(limit_voltage_circle(vd,vq,Vdc))
```

未锁定时仅更新 PLL、不给 PWM 许可并复位电流 PI。相电压低于 90% 或高于 110% 额定值时施加**有界软件无功优先**、限速参考，但越出配置的网压窗就故障断开。它不是电网代码规定的 LVRT/HVRT 控制曲线，更没有认证的负序、主动防孤岛、接触器同步开合、频率/电压监管及 DC 注入检测。BSP 必须独立完成并网许可、接触器和故障关断。

SIL 用与控制器分离的三相电感模型和一拍 PWM 离散更新，检查 PLL 锁定、正反 d/q 电流指令、无功响应及电网电压阶跃。此模型可验证控制器代码，不可直接代表有 LCL 高频谐振或电网故障穿越的实际硬件。

## 电机 Rs、Ld、Lq、磁链辨识和 PI 自整定

`dpc_motor_id_f32` 自身**不发送激励**，只接受由 BSP 在安全电流/转速下产生的电压、电流与转速同步样本。依次：

- **Rs**：零速且 d 轴直流电流稳定（`|did/dt| <= min_di`）时，`Rs=Σ(id·vd)/Σ(id²)`。
- **Ld / Lq**：分开做 d/q 轴电流脉冲，在低速、足够电流变化率下，由 `v-Rs·i=L·di/dt` 最小二乘求电感。
- **ψf**：转速绝对值达到最低可观测值之后，依据 `vq-Rs iq-Lq·diq/dt=ωe(Ld id+ψf)` 回归磁链。
- **PI 整定**：`ωc=2π·bandwidth_hz`，`Kp_d=Ld·ωc`、`Kp_q=Lq·ωc`、`Ki=Rs·ωc`，并限制目标带宽低于采样频率的 1/10。

每阶段需要至少 `min_samples` 个有效样本，成功后才设置有效位掩码；重测会撤销相应阶段及依赖参数有效位。输入非有限、越过物理限值、激励不足及结果不合理均不会开放该参数。独立 PMSM d/q 微分方程驱动已经整定的共享 FOC 电流环，验证包括目标正负翻转。必须由外部保证机械系统允许旋转/堵转、逆变器压降已补偿、d/q 轴与电角度正确对齐、转子在适当阶段保持静止和实际电流/温度限制；软件数学回归不能取代这些约束。

`dpc_flux_run_f32/f64` 是独立的中高速磁链观测器，使用同一 q 电压方程及一阶低通。当 `|omega| < omega_min`、首样本或非法输入时撤销 `valid`，不把零速不可观测值用于闭环。

## 配置和接口边界

完整累计软件回归：`configs/host_m3_defconfig`、`configs/zynq7000_cpu0_m3_defconfig`、`configs/zynq7000_cpu1_m3_defconfig`、`configs/f2837xs_m3_defconfig`。单独启用应用时选 `APP_DAB_EPS`、`APP_LLC`、`APP_TOTEM_PFC`、`APP_GRID_TIE` 或 `APP_MOTOR_ID`，不必选择 `M3` 阶段兼容预设。Kconfig 各项按 L2 观测/PWM 和 L3 电源/并网/电机类别呈现，没有新增顶层快速构建菜单或数字序号。

```sh
cmake -S . -B build/m3 -DDPC_DEFCONFIG=host_m3_defconfig -DCMAKE_BUILD_TYPE=Release
cmake --build build/m3 --config Release
ctest --test-dir build/m3 -C Release --output-on-failure --no-tests=error
python tools/codegen/gen_precision.py --check
```

**安全验收尚未完成**：高压实物、LLC 真正的开关谐振模型/容性区、EPS 磁通偏置/ZVS、并网防孤岛与电网标准、M3 板上最坏中断和 CLA 周期、HIL、继电器/接触器失效树及硬件独立快断都需要独立进行。SIL、CI 构建和 QEMU 都不能替代这些测试。测试记录见 [M3 完整软件验证报告](../verification/m3_full.md)。
