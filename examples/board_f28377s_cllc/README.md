# TI TMS320F28377S 双向 CLLC 谐振变换器（400V ↔ 48V）准上板电源工程

面向车载 OBC 与光储高压直流母线的双向隔离 CLLC 准上板参考工程，内置正向充电、12 拍全封波换向消磁死区与反向放电闭环自检流程。

## 已集成模块
- `APP_CLLC`（正反向 PFM+PSM + 换向死区消磁 + 原/副边互斥 SR 门控）
- `MOD_ADC_CAL` + `MOD_SEQ` + `MOD_APP_COMMON` + `MOD_RATEDIV` + `MOD_PARAM_SHADOW` + `MOD_SCOPE`

## 上板要点
- 仿真模式下自动演示正向 `400V→48V` 稳压后，通过 `dpc_param_shadow` 无锁切换至反向 `48V→400V`，全程零故障。
- 实板接入时需保证 `pri_pwm_en` 与 `sec_pwm_en` 严格硬件互锁，并在 `DEAD_DWELL` 期间双侧全桥关断。
