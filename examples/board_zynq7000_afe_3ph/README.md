# Xilinx Zynq-7000 三相两电平双向 PWM 整流器 / AFE（380Vac ↔ 700Vdc）准上板工程

面向四象限能量回馈变频器前端、双向充电与储能变流器的两电平双向 AFE 准上板参考工程。

## 已集成模块
- `APP_AFE_3PH`（SRF-PLL 锁相 + 双向母线外环 + dq 解耦内环 + L2 SVPWM 四象限调制）
- `MOD_ADC_CAL` + `MOD_SEQ` + `MOD_APP_COMMON` + `MOD_RATEDIV` + `MOD_PARAM_SHADOW` + `MOD_SCOPE`
