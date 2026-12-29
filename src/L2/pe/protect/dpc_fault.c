/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fault.c
 *  @brief 单写者的锁存故障字。
 */
#include "L2/pe/protect/dpc_fault.h"
#include <stddef.h>

void dpc_fault_set(dpc_fault_t *fault, uint32_t mask)
{
    fault->active |= mask;
}

void dpc_fault_clear(dpc_fault_t *fault, uint32_t mask)
{
    fault->active &= ~mask;
}
dpc_status_t dpc_fault_policy_init(dpc_fault_policy_t *policy,
                                    uint32_t recoverable, uint16_t retry_limit)
{
    if (policy == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_fault_policy_t empty = {0};
    *policy = empty;
    if (retry_limit > 1000u)
    {
        return DPC_ERR_RANGE;
    }
    policy->recoverable = recoverable;
    policy->retry_limit = retry_limit;
    return DPC_OK;
}

void dpc_fault_policy_set(dpc_fault_policy_t *policy, uint32_t mask)
{
    dpc_fault_set(&policy->bits, mask);
}

uint32_t dpc_fault_policy_primary(const dpc_fault_policy_t *policy)
{
    const uint32_t mask = policy->bits.active;
    if ((mask & DPC_FAULT_HW_TRIP) != 0u)
    {
        return DPC_FAULT_HW_TRIP;
    }
    if ((mask & DPC_FAULT_OVERCURRENT) != 0u)
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((mask & DPC_FAULT_OVERVOLTAGE) != 0u)
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((mask & DPC_FAULT_OVERSPEED) != 0u)
    {
        return DPC_FAULT_OVERSPEED;
    }
    if ((mask & DPC_FAULT_OVERTEMP) != 0u)
    {
        return DPC_FAULT_OVERTEMP;
    }
    if ((mask & DPC_FAULT_NUMERIC) != 0u)
    {
        return DPC_FAULT_NUMERIC;
    }
    if ((mask & DPC_FAULT_BUS) != 0u)
    {
        return DPC_FAULT_BUS;
    }
    if ((mask & DPC_FAULT_GRID_SYNC) != 0u)
    {
        return DPC_FAULT_GRID_SYNC;
    }
    if ((mask & DPC_FAULT_ENCODER) != 0u)
    {
        return DPC_FAULT_ENCODER;
    }
    if ((mask & DPC_FAULT_ESTIMATOR) != 0u)
    {
        return DPC_FAULT_ESTIMATOR;
    }
    if ((mask & DPC_FAULT_INPUT) != 0u)
    {
        return DPC_FAULT_INPUT;
    }
    return mask & (0u - mask);
}

uint16_t dpc_fault_policy_can_retry(const dpc_fault_policy_t *policy)
{
    return ((policy->bits.active != 0u) &&
            ((policy->bits.active & ~policy->recoverable) == 0u) &&
            (policy->retries < policy->retry_limit)) ? 1u : 0u;
}

dpc_status_t dpc_fault_policy_retry(dpc_fault_policy_t *policy)
{
    if (dpc_fault_policy_can_retry(policy) == 0u)
    {
        return DPC_ERR_STATE;
    }
    ++policy->retries;
    policy->bits.active = 0u;
    return DPC_OK;
}

void dpc_fault_policy_manual_reset(dpc_fault_policy_t *policy)
{
    policy->bits.active = 0u;
    policy->retries = 0u;
}
