/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_barrier.c
 *  @brief 主机排序屏障。算法对象的同步协议由调用方负责。
 */
#include "L0/core/dpc_barrier.h"

#if defined(_MSC_VER)
#include <intrin.h>
#endif

void dpc_mem_barrier(void)
{
#if defined(_MSC_VER) && (defined(_M_ARM64) || defined(_M_ARM64EC))
    /* DMB ISH 对主机的内部共享域完成完整排序。 */
    __dmb(0xBu);
#elif defined(_MSC_VER)
    _mm_mfence();
#else
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
}

void dpc_compiler_barrier(void)
{
#if defined(_MSC_VER)
    _ReadWriteBarrier();
#else
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
#endif
}
