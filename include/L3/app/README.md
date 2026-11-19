# L3 应用公共接口

M1 提供增量编码器 PMSM FOC（`motor/foc/dpc_mc_foc_f32.h`）和同步 Buck 电压／平均电流模式（`power/dcdc/dpc_buck_f32.h`）。工程侧 BSP 使用每拍物理量快照和归一化 PWM 命令进行集成。测试固件位于 `test/pil/`，行为和调度约定见 `docs/algorithms/m1.md`。
