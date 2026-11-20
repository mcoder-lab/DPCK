/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_diff_f32.c
 *  @brief 平滑微分系数与数值状态。
 */
#include "L1/dsp/dpc_diff_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_diff_init_f32(dpc_diff_f32_t *diff, dpc_f32_t ts, dpc_f32_t tau)
{
    if (diff == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_diff_f32_t empty = {0};
    *diff = empty;
    if ((dpc_isfinite_f32(ts) == 0u) || (dpc_isfinite_f32(tau) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < 1.0e-6f) || (ts > 1.0e3f) || (tau < FLT_MIN))
    {
        return DPC_ERR_RANGE;
    }
    if (ts >= tau)
    {
        diff->alpha = 1.0f / (1.0f + tau / ts);
    }
    else
    {
        const dpc_f32_t ratio = ts / tau;
        diff->alpha = ratio / (1.0f + ratio);
    }
    diff->inv_ts = 1.0f / ts;
    return (diff->alpha > 0.0f) ? DPC_OK : DPC_ERR_RANGE;
}

dpc_f32_t dpc_diff_run_f32(dpc_diff_f32_t *diff, dpc_f32_t input)
{
    const dpc_f32_t derivative = (input - diff->previous) * diff->inv_ts;
    diff->out = dpc_flush_tiny_f32(diff->out + diff->alpha * (derivative - diff->out));
    diff->previous = input;
    return diff->out;
}

void dpc_diff_reset_f32(dpc_diff_f32_t *diff, dpc_f32_t input)
{
    diff->previous = input;
    diff->out = 0.0f;
}
