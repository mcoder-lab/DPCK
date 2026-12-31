/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_sys.h
 * @brief   TI TMS320F2837xS 200 MHz 时钟、Flash 等待、eCAP/Timer 时基、看门狗与 ERTM 实时调试参考驱动。
 */
#ifndef DPC_F2837XS_SYS_H
#define DPC_F2837XS_SYS_H

#include "L0/core/dpc_types.h"
#include "dpc_f2837xs_regs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 默认 200 MHz 系统主频与 100 MHz ePWM 时钟频率。 */
#define DPC_F2837XS_SYSCLK_HZ  UINT32_C(200000000)
#define DPC_F2837XS_EPWMCLK_HZ UINT32_C(100000000)

/** @brief 停看门狗、清零 CLA MsgRAM、搬运 .TI.ramfunc、配置 200MHz Flash/PLL 与外设时钟（保持 TBCLKSYNC=0）。 */
void dpc_f2837xs_sys_init_200mhz(uint32_t xtal_hz);

/** @brief 启动 1 kHz (1.000 ms) CPU Timer0 非抢占慢速管理节拍。 */
void dpc_f2837xs_sys_start_1ms_tick(void);

/** @brief 轮询并自动清除 1 ms 管理节拍标志（到期返回 1，否则返回 0）。 */
uint16_t dpc_f2837xs_sys_poll_1ms_tick(void);

/** @brief 读取 200 MHz CPU Timer2 32 位递增时钟周期计数。 */
uint32_t dpc_f2837xs_sys_get_cpu_cycles(void);

/** @brief 基于 200 MHz 硬件周期计数器的精确微秒级忙等待延时。 */
void dpc_f2837xs_sys_delay_us(uint32_t us);

/** @brief 使能硬件看门狗复位（约 52 ms 超时窗口）。 */
void dpc_f2837xs_watchdog_enable(void);

/** @brief 喂狗序列写入（0x55 -> 0xAA）。 */
void dpc_f2837xs_watchdog_feed(void);

/** @brief 开启 C28x ERTM 实时调试模式，允许 XDS 仿真器无停机后台读写诊断内存邮箱。 */
void dpc_f2837xs_enable_realtime_debug(void);

#ifdef __cplusplus
}
#endif

#endif /* DPC_F2837XS_SYS_H */
