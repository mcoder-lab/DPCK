/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_barrier.h
 *  @brief CPU/BSP 发布与获取协议使用的内存排序接口。
 */
#ifndef DPC_BARRIER_H
#define DPC_BARRIER_H

#include "L0/core/dpc_config.h"

#ifdef __cplusplus
extern "C" {
#endif

#if !DPC_TARGET_CLA
/**
 * @brief 约束屏障两侧的内存访问顺序。
 * @note 任意 CPU 上下文，可重入、执行时间有界。调用方另行保证共享数据所有权与原子性。
 *       此函数只提供顺序屏障，不提供锁、Cache 一致性、IPC、总线完成确认或 DMA 同步。
 */
void dpc_mem_barrier(void);

/**
 * @brief 阻止编译器把外部可见的内存访问移过屏障。
 * @note 任意上下文，可重入，执行时间有界。
 */
void dpc_compiler_barrier(void);

#define DPC_MEM_BARRIER() (dpc_mem_barrier())
#define DPC_COMPILER_BARRIER() (dpc_compiler_barrier())
#endif

#ifdef __cplusplus
}
#endif
#endif
