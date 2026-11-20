/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_energy_f32.c
 *  @brief 有限区间电能积分及舍入补偿。
 */
#include "L2/pe/measure/dpc_energy_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_energy_init_f32(dpc_energy_f32_t *energy, dpc_f32_t ts)
{
    if (energy == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_energy_f32_t empty = {0};
    *energy = empty;
    if (dpc_isfinite_f32(ts) == 0u)
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < 1.0e-6f) || (ts > 0.1f))
    {
        return DPC_ERR_RANGE;
    }
    energy->ts = ts;
    return DPC_OK;
}

dpc_status_t dpc_energy_run_f32(dpc_energy_f32_t *energy, dpc_f32_t power)
{
    if ((energy == NULL) || (energy->ts <= 0.0f))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f32(power) == 0u) || (power < -1.0e6f) || (power > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t corrected = power * energy->ts - energy->compensation;
    const dpc_f32_t sum = energy->joule + corrected;
    if ((sum > 1.0e9f) || (sum < -1.0e9f))
    {
        energy->joule = (sum > 0.0f) ? 1.0e9f : -1.0e9f;
        energy->compensation = 0.0f;
        energy->saturated = 1u;
        return DPC_ERR_RANGE;
    }
    energy->compensation = (sum - energy->joule) - corrected;
    energy->joule = sum;
    return DPC_OK;
}

dpc_f32_t dpc_energy_wh_f32(const dpc_energy_f32_t *energy)
{
    return energy->joule / 3600.0f;
}

void dpc_energy_reset_f32(dpc_energy_f32_t *energy)
{
    energy->joule = 0.0f;
    energy->compensation = 0.0f;
    energy->saturated = 0u;
}
