# Xilinx Zynq-7000 三相三电平 Vienna 整流器（380Vac → 720Vdc）准上板电源工程

面向大功率充电桩与工业电源的三相三电平 Vienna PFC 准上板工程，采用 Zynq PS（ARM Cortex-A9 裸机控制）+ PL（AXI-PWM 与高速同步采样）分工架构。

## 已集成模块
- `APP_VIENNA_PFC`（SRF-PLL 锁相 + 720V 总母线外环 + 分裂母线中点电位平衡零序注入 + dq 解耦内环）
- `MOD_ADC_CAL` + `MOD_SEQ` + `MOD_APP_COMMON` + `MOD_RATEDIV` + `MOD_PARAM_SHADOW` + `MOD_SCOPE`
