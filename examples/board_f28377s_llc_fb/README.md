# TI TMS320F28377S 全桥 LLC（400V → 48V）准上板电源工程

面向 1~6 kW 隔离全桥 LLC 谐振变换器的准上板工程骨架，开箱支持内置物理模型闭环自检，切换宏即可直接对接 F28377S ePWM/ADC/CMPSS 上板调试。

## 1. 工程架构与已集成 DPCK 模块

| 层级 | 模块 | 工程职责 |
|---|---|---|
| L3 拓扑 | `APP_LLC_FB` | 高频移相软启动 + PFM/PSM 混合调制 + 全/半桥切模 + 副边 SR 门控 + 感性区下限锁存 |
| L3 框架 | `MOD_SEQ` + `MOD_APP_COMMON` | 预充 → 待机 → 软启 → 运行 → 故障联锁状态机 |
| L3 框架 | `MOD_RATEDIV` + `MOD_PARAM_SHADOW` + `MOD_SCOPE` | 20kHz 快环 / 1kHz 慢环分频、无锁热改电压给定、4 通道触发录波 |
| L2 测量 | `MOD_ADC_CAL` | 12-bit ADC 原始码至物理量（Vin/Vout/Ires）实时标定与限幅 |

## 2. 上板移植步骤（仿真模式 → 实板模式）

1. 默认 `DPC_BOARD_USE_SIM_PLANT=1`，导入 CCS 12.x 即可直接编译并在仿真器/Expressions 窗口观测 `g_board_vout` 收敛至 `48.0 V`、`g_board_sr_enable == 1`。
2. 接入真实功率板前，在工程预定义宏中添加 `DPC_BOARD_USE_SIM_PLANT=0`。
3. 按 `bsp_board.c` 中的 `[BSP HOOK]` 填入 F28377S 的 ePWM1/2（原边全桥移相变频）、ePWM3/4（副边 SR）、ADCA/B 采样及 CMPSS TripZone 硬件过流快断寄存器。
