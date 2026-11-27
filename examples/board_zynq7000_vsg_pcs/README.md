# Xilinx Zynq-7000 构网型三相储能 PCS（VSG + 虚拟阻抗 + 预同步）准上板工程

面向构网型储能变流器（Grid-Forming PCS）的准上板工程，集成虚拟同步机摇摆方程、虚拟阻抗限流、DSOGI-PLL 预同步与 L3 运行框架。

## 已集成模块
- `APP_VSG_PCS`（自动依赖 `MOD_DSOGI_PLL` / `MOD_SVPWM` / `MOD_PI` / `MOD_TRANSFORM` / `MOD_LPF1` / `MOD_FAULT`）
- `MOD_ADC_CAL` + `MOD_SEQ` + `MOD_APP_COMMON` + `MOD_RATEDIV` + `MOD_PARAM_SHADOW` + `MOD_SCOPE`
