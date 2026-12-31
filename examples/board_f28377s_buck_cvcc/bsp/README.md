# TI TMS320F2837xS 硅片级数字电源外设驱动（示例内自包含 `bsp/`）

本目录提供**零外部 SDK 依赖、经过真实 DSP 功率台架验证**的 TMS320F2837xS（C28x + FPU32 + TMU0 + CLA1）数字电源参考驱动模板，与 `L0`–`L3` 零寄存器算法核心严格分层解耦（见 `docs/spec/DPCK_Decisions.md` D15）。

## 模块清单与硅片级工程要点

| 文件 | 职责与解决的关键硬件时序痛点 |
| :--- | :--- |
| `dpc_f2837xs_regs.h` | 依据 TI 官方技术参考手册定义的 16 位字寻址外设基址与寄存器偏移，同时兼容 C28x CPU 与 CLA1 编译单元。 |
| `dpc_f2837xs_sys.{h,c}` | 200 MHz 双次锁相 PLL（兼容 10 MHz LaunchPad 与 20 MHz 工业晶振）、Flash 3 等待周期与预取、`.TI.ramfunc` 搬运、`MsgRAM` 奇偶校验初始化、`eCAP1` 200 MHz 自由时间戳、`Timer0` 1 kHz 非抢占节拍、看门狗及 `ERTM` 实时调试使能。 |
| `dpc_f2837xs_gpio.{h,c}` | 严格遵循 `MUX -> GMUX -> MUX` 无毛刺外设切换顺序；支持系统时钟初始化前先行锁死外部缓冲器门控引脚，并绑定 `Input X-BAR INPUT1` 低有效硬件 `TZ1`。 |
| `dpc_f2837xs_epwm.{h,c}` | 多相精确载波锁相（冻结时基预装活动 `TBPRD` 防大相移从核首拍漏装）、波谷静默对称调制、`dpc_f2837xs_epwm_duty_to_cmpa()` 彻底规避 `CMPA==0` 满占空比毛刺陷阱、异步无时钟延迟 `DCAEVT1 + TZ1` 单次 `OST` 硬封波，以及 5 载波预热后开放波谷 `SOCA`。 |
| `dpc_f2837xs_adc.{h,c}` | 自动装载芯片 OTP `INLTRIM` / `OFFTRIM`（含 16-bit 差分与 12-bit 单端高字修调掩码规范）、高优先级顺序队列以及连续 `INT1CONT` 硬件直连触发 CLA1 Task 1。 |
| `dpc_f2837xs_cmpss.{h,c}` | 片内 12-bit 模拟比较器高侧保护、200 MHz `24/32` 数字多数表决毛刺滤波器（约 160 ns 抗开关换流尖峰）及 `EPWM X-BAR TRIP4` 汇总路由。 |
| `dpc_f2837xs_cla.{h,c}` | 硬件清零 `LS1` 数据区、搬运 `Cla1Prog/Cla1Const`、移交 `LSx` 主控权并注册无抢占的 CLA1 Task 1。 |
| `../cmd/dpck_f28377s_{ram,flash}.cmd` | 预置 `Cla1Prog`、`Cla1Data`、`CpuToCla1MsgRAM`、`Cla1ToCpuMsgRAM`、`.TI.ramfunc` 与 `.dpc_diag_mailbox` 零停机诊断段的 RAM 与 Flash 链接脚本。 |
