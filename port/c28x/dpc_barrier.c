/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_barrier.c
 *  @brief C28x CPU 同核上下文的编译器边界。
 */
#include "L0/core/dpc_barrier.h"

void dpc_mem_barrier(void)
{
    /* MISRA 偏离 DEV-04：此独立翻译单元不使用程序级优化。
     * 跨 C28x/CLA 的访问需遵循 BSP 的消息 RAM 与任务完成握手。
     */
    __asm(" NOP");
}

void dpc_compiler_barrier(void)
{
    __asm(" NOP");
}
