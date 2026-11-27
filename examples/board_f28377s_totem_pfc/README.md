# TI TMS320F28377S 图腾柱无桥 PFC（220Vac → 400Vdc）准上板电源工程

面向 SiC / GaN 无桥图腾柱 PFC 的准上板实战工程，集成 SOGI-PLL 锁相、母线电压外环、平均电流内环、工频过零消隐与错极性电流故障锁存。

## 已集成模块
- `APP_TOTEM_PFC`（自动依赖 `APP_BOOST_PFC` / `MOD_SOGI_PLL` / `MOD_POWER` / `MOD_PI` / `MOD_SOFTSTART` / `MOD_FAULT`）
- `MOD_ADC_CAL` + `MOD_SEQ` + `MOD_APP_COMMON` + `MOD_RATEDIV` + `MOD_PARAM_SHADOW` + `MOD_SCOPE`

## 上板要点
- 仿真自检模式（`DPC_BOARD_USE_SIM_PLANT=1`）默认跑 2000 拍（100 ms / 5 个工频周期），可观测 `g_board_vbus` 与过零消隐标志 `g_board_blanking`。
- 切至实板（`DPC_BOARD_USE_SIM_PLANT=0`）时，工频臂驱动必须严格互锁并服从 `out.lf_positive` / `out.lf_negative` / `out.blanking`。
