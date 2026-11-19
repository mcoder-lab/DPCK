/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fault.h
 *  @brief 单写者的锁存故障字。
 */
#ifndef DPC_FAULT_H
#define DPC_FAULT_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_FAULT_INPUT UINT32_C(0x01)
#define DPC_FAULT_BUS UINT32_C(0x02)
#define DPC_FAULT_OVERCURRENT UINT32_C(0x04)
#define DPC_FAULT_OVERVOLTAGE UINT32_C(0x08)
#define DPC_FAULT_ENCODER UINT32_C(0x10)
#define DPC_FAULT_NUMERIC UINT32_C(0x20)
#define DPC_FAULT_ESTIMATOR UINT32_C(0x40)

/** 锁存故障。调用方负责串行化访问。 */
typedef struct
{
    uint32_t active; /**< 已锁存的位掩码。 */
} dpc_fault_t;

/** @brief 锁存指定位。
 *  @param[in,out] fault 有效故障实例。
 *  @param[in] mask 待设置位，允许为零。
 *  @note 任意上下文，常数时间。实例只允许一个写者。
 */
void dpc_fault_set(dpc_fault_t *fault, uint32_t mask);

/** @brief 清除指定位。
 *  @param[in,out] fault 有效故障实例。
 *  @param[in] mask 待清除位，允许为零。
 *  @note 应用确认停机和恢复条件后调用。
 */
void dpc_fault_clear(dpc_fault_t *fault, uint32_t mask);

#ifdef __cplusplus
}
#endif
#endif
