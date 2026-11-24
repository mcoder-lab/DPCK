# L3 应用公共接口

`include/L3/app/` 包含 L3 公共运行框架（`common/`）、数字电源与新能源拓扑应用（`power/`）以及电机与工业伺服控制应用（`motor/`）。

工程侧 BSP 负责硬件采样与外设驱动，按每拍物理量快照调用对应应用模块的 `*_step_f32()`，并将输出的归一化占空比/移相角/频率与 `pwm_enable` 交由硬件 PWM 及独立硬件保护联锁执行。

详细算法说明与闭环架构请查阅 [docs/manual/07_l3_application_reference.md](../../docs/manual/07_l3_application_reference.md)。
