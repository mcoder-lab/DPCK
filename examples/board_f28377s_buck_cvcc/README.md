# F28377S 三相交错可编程 CV/CC 同步 Buck 真机实战工程（50 kHz CLA1 + 硅片级 BSP + 零停机诊断）

本工程基于经过 DSP 功率台架验证的 **1.8 kW（48 V / 40 A 恒功率包络）三相 120° 交错并联同步 Buck 可编程直流源**架构构建，是 DPCK 首套**直接内聚芯片真实外设寄存器驱动（本示例内 `bsp/` 子目录）与 50 kHz CLA1 零抖动闭环**的自包含真机标杆工程。

---

## 1. 核心架构与硅片级工程特性

1. **50 kHz CLA1 零抖动独立快环（`buck_cvcc_cla_task.cla`）**：
   - 由 `ADCA EOC1` 连续中断脉冲硬件直连触发 CLA1 Task 1，C28x CPU 全程无抢占中断干扰；
   - 同拍执行 6 路采样标定（`MOD_ADC_CAL`）、15 点三点中值抗开关毛刺无漂移均值滤波（`MOD_GLITCH_MAVG`）、双级软件保护（`MOD_THRESH` + 三相不均流监测）、双外环主模式优先迟滞与跟踪抗饱和 CV/CC 均流闭环（`APP_BUCK_CVCC` / `CLA_MOD_BUCK_CVCC`）；
   - 采用 **`STOPPED -> PRIMED -> RUNNING` 三态无毛刺解封状态机**更新三相 ePWM，并通过 `eCAP1` 200 MHz 自由计数器逐拍测量真实 CLA 计算周期峰值（`cla_wcet_ticks`）与触发间隔抖动。
2. **硅片级硬件防呆设计（`bsp/` 与 `cmd/`）**：
   - **规避 C2000 `CMPA == 0` 满占空比陷阱**：波谷静默对称调制配合 `dpc_f2837xs_epwm_duty_to_cmpa()`，0 占空比映射至 `TBPRD + 1`；
   - **多相精确锁相防漏装**：冻结时基预装活动 `TBPRD` 后再开启 0° / 120° / 240° 相位同步，预热 5 个载波周期后再使能波谷 `SOCA`，彻底消除上电首拍 `ADC SOCOVF` 队列溢出；
   - **混合精度 OTP 修调采样与纳秒级硬封波**：装载芯片出厂 OTP `INLTRIM / OFFTRIM`（16-bit 差分远端 `Vout / Iout` + 12-bit 单端分相电感电流 `Iph1..3` 与 `Vbus`）；`CMPSS1~3` 200 MHz `24/32` 数字多数表决滤波（约 160 ns 抗毛刺）直连 `EPWM X-BAR TRIP4` 异步无时钟延迟 `OST` 硬封波。
3. **1 kHz 安全管理循环与零停机诊断邮箱（`main.c`）**：
   - 表驱动状态机 `MOD_FSM` 管理上电 1024 点禁波电流零偏自校准（`BOOT_CAL`）、待机（`STANDBY`）、1800 W 恒功率包络闭环运行（`RUN`）、带**外接有源电池防反灌检测**的受控输出泄放（`DISCHARGE`）与锁存故障态（`FAULT`）；
   - 内置 `g_dpc_diag_mailbox`（`MOD_DIAG_MAILBOX` + `MOD_SCOPE`），支持 CCS / XDS 仿真器在 `ERTM` 实时模式下**零停机直读 8 通道遥测、CLA WCET 周期数与故障前 64 点预触发黑匣子波形**。

---

## 2. 三种运行与验证方式

### 方式 A：裸 `LAUNCHXL-F28377S` 核心板安全禁波时序自检（默认，`DPC_PSU_ENABLE_POWER_STAGE = 0`）
无需外接高压功率板！通过 `DPCK Studio` 选择 **TI F28377S (CCS)** 平台与本示例一键导出 `.projectspec`（若使用 10 MHz 晶振的 LaunchPad，将 `board_buck_cvcc_cfg.h` 中 `DPC_PSU_XTAL_HZ` 改为 `10000000`）：
- 导入 CCS 编译下载后全速运行，三相 ePWM 引脚全程处于硬件 `TZ.OST` 安全锁低态；
- 在 CCS **Expressions** 窗口添加 `g_dpc_diag_mailbox` 与 `g_dpc_psu_cla_to_cpu`，即可实时观察 `fast_seq` 以 50 kHz 递增、`cla_period_min / max` 稳定在 `4000` 周期（20.0 µs）以及真实的 `fast_wcet_cycles` 硬件周期耗时。

### 方式 B：对接三相交错同步 Buck 功率板带电闭环运行（`DPC_PSU_ENABLE_POWER_STAGE = 1`）
1. 在 `board_buck_cvcc_cfg.h` 中按实际功率板核对 GPIO 引脚、传感器分压/灵敏度增益及 `CMPSS` 模拟比较器阈值；
2. 先在 `DPC_PSU_ENABLE_POWER_STAGE = 0` 下通弱电确认 `BOOT_CAL` 零偏自检无故障通过、母线与端电压读数准确；
3. 将 `DPC_PSU_ENABLE_POWER_STAGE` 置 `1` 重新编译，接入限流直流源从低压稳步验证预偏置软启动、CV 稳压、重载自动切入 CC 限流与停机受控泄放。

### 方式 C：PC 主机端零硬件闭环仿真自检（`DPC_BOARD_USE_SIM_PLANT = 1`）
在 **PC 主机（Host CMake）** 平台导出本示例并编译运行，程序将自动在内置三相 RL+C 功率级模型上完整跑通：**35 ms 上电 1024 点零偏自校准 -> 3.0 V 预偏置电容无倒灌软启动至 24 V CV 稳压 -> 突加 1.0 Ω 重载无缝切入 15 A CC 恒流限幅 -> 停机泄放与 `MOD_DIAG_MAILBOX` 帧校验**（返回码 `0` 表示全部断言通过）。
