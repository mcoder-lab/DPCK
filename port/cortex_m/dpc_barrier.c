/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_barrier.c
 *  @brief ARM Cortex-M (ARMv7-M / ARMv7E-M / ARMv8-M) CPU 排序屏障。
 */
#include "L0/core/dpc_barrier.h"

void dpc_mem_barrier(void)
{
    /* MISRA 偏离 DEV-04：Cortex-M 全系统数据内存屏障，外设/DMA 一致性由 BSP 另外处理。 */
#if defined(__ICCARM__)
    __asm volatile("dmb sy" ::: "memory");
#else
    __asm__ __volatile__("dmb sy" ::: "memory");
#endif
}

void dpc_compiler_barrier(void)
{
    /* MISRA 偏离 DEV-04：只约束编译器排序，无机器指令。 */
#if defined(__ICCARM__)
    __asm volatile("" ::: "memory");
#else
    __asm__ __volatile__("" ::: "memory");
#endif
}
