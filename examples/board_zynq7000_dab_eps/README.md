# Xilinx Zynq-7000 隔离双向双有源桥 DAB EPS（48V ↔ 44V）准上板工程

面向固态变压器与隔离双向直流母线的 DAB 扩展移相（EPS）准上板参考工程，将原边内移相与桥间外移相直接映射至 Zynq PL 高精度移相 PWM 核。

## 已集成模块
- `APP_DAB_EPS`（自动依赖 `APP_DAB_SPS` / `MOD_PHASE_SHIFT_EPS` / `MOD_PHASE_SHIFT` / `MOD_PI` / `MOD_SOFTSTART` / `MOD_FAULT`）
- `MOD_ADC_CAL` + `MOD_SEQ` + `MOD_APP_COMMON` + `MOD_RATEDIV` + `MOD_PARAM_SHADOW` + `MOD_SCOPE`
