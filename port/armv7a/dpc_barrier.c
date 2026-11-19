/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_barrier.c
 *  @brief Cortex-A9 CPU 排序屏障。
 */
#include "L0/core/dpc_barrier.h"

void dpc_mem_barrier(void)
{
    /* MISRA 偏离 DEV-04：外层共享域的设备交互由 BSP 另外处理。 */
    __asm__ __volatile__("dmb ish" ::: "memory");
}

void dpc_compiler_barrier(void)
{
    /* MISRA 偏离 DEV-04：只约束编译器排序，无机器指令。 */
    __asm__ __volatile__("" ::: "memory");
}
