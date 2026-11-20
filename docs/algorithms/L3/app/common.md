# L3 公共运行框架（`L3/app/common`）设计说明

> 对应总体架构规划第 7 节，提供硬件无关、无动态内存、无函数指针、跨 C28x/Cortex-A9/Host 的 5 个应用层公共基础设施模块。

## 模块概览

| 模块 | 头文件 | 核心用途 | 上下文与实时性 |
|---|---|---|---|
| `MOD_FSM` | `L3/app/common/dpc_fsm.h` | 无函数指针表驱动有限状态机（≤64 状态、≤128 规则） | 慢速环/后台/CLA；O(rule_count) 确定性 |
| `MOD_RATEDIV` | `L3/app/common/dpc_ratediv.h` | 带初始错峰相位的多速率任务分频器 | 快速 ISR O(1)，无除法 |
| `MOD_PARAM_SHADOW` | `L3/app/common/dpc_param_shadow.h` | 双缓冲 + `DPC_MEM_BARRIER()` 无锁跨上下文参数切换（32 位字粒度，≤64 字） | 后台单写 + 快环单读；不用于多核跨 Cache 共享 |
| `MOD_SEQ` | `L3/app/common/dpc_seq.h` | 通用电源生命周期时序（INIT→SELF_TEST→PRECHARGE→SOFTSTART→RUN→STOP→FAULT→RECOVERY） | 慢速环/后台 O(1)；任意态活动故障立即撤回使能 |
| `MOD_SCOPE` | `L3/app/common/dpc_scope_f32.h` | 静态 1..4 通道、≤256 点环形缓冲触发录波器（支持抽取、上升/下降沿/立即触发、预触发与时间序读取） | `push` 在快环 O(ch)；`read` 在后台/调试器读取 |

## 跨平台与安全约定

- `dpc_param_shadow` 使用定宽 `uint32_t` 字数组而不是 `uint8_t` 字节数组，严格兼容 TI C28x 16 位 `CHAR_BIT` 与 Cortex-A9 弱序内存模型（`dmb`）。
- `dpc_seq` 仅生成 `precharge_en` / `pwm_en` / `softstart_en` 逻辑许可，硬件继电器驱动、防直通死区与硬件快速过流 Trip Zone/Break 必须由 BSP/硬件独立实现。
- `dpc_scope` 静态分配约 4 KB RAM，无 `malloc`，适合直接放入 Zynq DDR 供 JTAG/串口导出实板波形。
