/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mavg_f32.c
 *  @brief 滑动总和补偿与慢速显式重基准。
 */
#include "L1/dsp/dpc_mavg_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

dpc_status_t dpc_mavg_init_f32(dpc_mavg_f32_t *filter, uint16_t window)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_mavg_f32_t empty = {0};
    *filter = empty;
    if ((window == 0u) || (window > DPC_MAVG_MAX_TAPS))
    {
        return DPC_ERR_RANGE;
    }
    filter->window = window;
    return DPC_OK;
}

static void dpc_mavg_add_f32(dpc_mavg_f32_t *filter, dpc_f32_t delta)
{
    const dpc_f32_t corrected = delta - filter->compensation;
    const dpc_f32_t updated = filter->sum + corrected;
    filter->compensation = (updated - filter->sum) - corrected;
    filter->sum = dpc_flush_tiny_f32(updated);
}

dpc_status_t dpc_mavg_run_f32(dpc_mavg_f32_t *filter, dpc_f32_t input, dpc_f32_t *value)
{
    if (value == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *value = 0.0f;
    if ((filter == NULL) || (filter->window == 0u) || (filter->window > DPC_MAVG_MAX_TAPS))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f32(input) == 0u) || (input < -1.0e6f) || (input > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t old = filter->ring[filter->index];
    filter->ring[filter->index] = input;
    dpc_mavg_add_f32(filter, input - old);
    ++filter->index;
    if (filter->index >= filter->window)
    {
        filter->index = 0u;
    }
    if (filter->filled < filter->window)
    {
        ++filter->filled;
    }
    *value = filter->sum / (dpc_f32_t)filter->filled;
    return DPC_OK;
}

dpc_status_t dpc_mavg_rebase_f32(dpc_mavg_f32_t *filter)
{
    if ((filter == NULL) || (filter->window == 0u) || (filter->window > DPC_MAVG_MAX_TAPS))
    {
        return DPC_ERR_PARAM;
    }
    filter->sum = 0.0f;
    filter->compensation = 0.0f;
    for (uint16_t i = 0u; i < filter->window; ++i)
    {
        dpc_mavg_add_f32(filter, filter->ring[i]);
    }
    return DPC_OK;
}
