/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fault.c
 *  @brief 单写者的锁存故障字。
 */
#include "L2/pe/protect/dpc_fault.h"

void dpc_fault_set(dpc_fault_t *fault, uint32_t mask)
{
    fault->active |= mask;
}

void dpc_fault_clear(dpc_fault_t *fault, uint32_t mask)
{
    fault->active &= ~mask;
}
