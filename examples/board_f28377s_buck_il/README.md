# TI TMS320F28377S 三相交错并联 Buck（48V → 12V）准上板电源工程

面向高电流大功率 DC-DC 的三相交错并联 Buck 准上板工程，集成公共电压外环、3 路独立均流内环、0°/120°/240° 交错移相与轻载自动切相/加相。

## 已集成模块
- `APP_BUCK_IL`（自动依赖 `MOD_INTERLEAVE` / `MOD_PI` / `MOD_SOFTSTART` / `MOD_FAULT`）
- `MOD_ADC_CAL` + `MOD_SEQ` + `MOD_APP_COMMON` + `MOD_RATEDIV` + `MOD_PARAM_SHADOW` + `MOD_SCOPE`
