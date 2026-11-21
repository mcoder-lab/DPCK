# 性能基准与 CPU 周期预算（Benchmarks）

本章节由 `benchmark/bench_all_modules.c` 与 `tools/bench/run_benchmarks.py` 实测生成，覆盖 L1/L2/L3 与 Q15/Q31 定点核心热路径。

- **实测主机环境**：`Windows AMD64`（`-O2` Release 编译，`rdtsc` + `clock()` 百万次迭代均值）
- **嵌入式目标参考换算说明**：主机 x86_64 周期数反映算法计算密度与相对开销比例；在 **TMS320F28377S（200 MHz，TMU0 内联）** 与 **Zynq-7020 Cortex-A9（667 MHz，VFPv3）** 上建议结合实板 `CPUTimer0` / `PMCCNTR` 验证最坏执行时间（WCET）。

## 核心热路径实测耗时与周期表

| 层级 | 模块 | 热路径入口 | libm 耗时 (ns) | 内联 POLY 耗时 (ns) | 内联 POLY 周期 (cyc) | 加速比 |
| :--- | :--- | :--- | ---: | ---: | ---: | ---: |
| L1 | Trig f32 | `dpc_trig_sincos_f32` | 90.20 | 2.60 | 10.6 | 34.7x |
| L1 | Trig Q15 | `dpc_trig_sincos_q15` | 3.80 | 3.20 | 11.2 | 1.2x |
| L1 | Clarke+Park f32 | `dpc_clarke+park_f32` | 0.20 | 0.20 | 0.9 | 1.0x |
| L1 | Clarke+Park Q15 | `dpc_clarke+park_q15` | 0.40 | 0.40 | 0.9 | 1.0x |
| L1 | LPF1 f32 | `dpc_lpf1_run_f32` | 4.40 | 3.60 | 13.5 | 1.2x |
| L1 | Biquad f32 | `dpc_biquad_run_f32` | 4.80 | 4.20 | 15.5 | 1.1x |
| L2 | PI f32 | `dpc_pi_run_f32` | 0.60 | 0.40 | 2.2 | 1.5x |
| L2 | PI Q31 | `dpc_pi_run_q31` | 2.40 | 2.20 | 7.9 | 1.1x |
| L2 | 2DOF PID f32 | `dpc_pid_run_f32` | 5.50 | 4.50 | 17.2 | 1.2x |
| L2 | 2P2Z f32 | `dpc_2p2z_run_f32` | 3.80 | 3.60 | 12.5 | 1.1x |
| L2 | 3P3Z f32 | `dpc_3p3z_run_f32` | 4.00 | 3.40 | 12.6 | 1.2x |
| L2 | PR f32 | `dpc_pr_run_f32` | 3.60 | 3.40 | 12.6 | 1.1x |
| L2 | Notch f32 | `dpc_notch_run_f32` | 4.60 | 4.00 | 15.1 | 1.1x |
| L2 | SVPWM f32 | `dpc_svpwm_run_f32` | 0.40 | 0.40 | 0.8 | 1.0x |
| L2 | SVPWM Q15 | `dpc_svpwm_step_q15` | 3.60 | 3.20 | 11.9 | 1.1x |
| L2 | SRF-PLL f32 | `dpc_srf_pll_run_f32` | 98.50 | 8.50 | 32.1 | 11.6x |
| L2 | SOGI-PLL f32 | `dpc_sogi_pll_run_f32` | 94.00 | 5.00 | 17.6 | 18.8x |
| L2 | SMO f32 | `dpc_smo_run_f32` | 97.50 | 13.50 | 50.2 | 7.2x |
| L3 | Buck f32 | `dpc_buck_fast_step_f32` | 1.00 | 1.00 | 5.1 | 1.0x |
| L3 | PMSM FOC f32 | `dpc_mc_foc_fast_step_f32` | 79.00 | 24.00 | 88.6 | 3.3x |
| L3 | Grid-Tie 3Ph | `dpc_grid_tie_fast_step_f32` | 11.00 | 10.00 | 34.6 | 1.1x |
| L3 | Vienna PFC 3L | `dpc_vienna_pfc_fast_step_f32` | 102.00 | 20.00 | 76.5 | 5.1x |
| L3 | BLDC 6-Step | `dpc_mc_bldc_fast_step_f32` | 9.00 | 8.00 | 28.0 | 1.1x |

## 优化对比要点（v1.4.x）

1. **内联数学后端与原生 `sincos`（#2）**：`dpc_trig_sincos_f32` 在 TMU0 与多项式/CLA 模式下改为头文件内联单次折叠分发，C28x 直接展开 `__sinpuf32` + `__cospuf32`，消除跨编译单元函数调用与额外 `+π/2` 折叠。
2. **Q15/Q31 定点核心核（#6）**：`dpc_trig_sincos_q15`、`dpc_clarke_q15`/`dpc_park_q15`、`dpc_pi_run_q31`、`dpc_svpwm_step_q15` 全程零浮点运算、零除法，适用于无硬件 FPU 的低成本 MCU。
3. **无扰在线改参（#3）**：`dpc_*_update_cfg_*` 在后台或慢环更新离散系数，快环执行路径零额外分支开销。
