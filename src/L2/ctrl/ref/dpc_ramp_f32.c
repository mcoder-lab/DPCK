/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_ramp_f32.c
 *  @brief 分开设置上升和下降速率的斜坡。
 */
#include "L2/ctrl/ref/dpc_ramp_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

dpc_status_t dpc_ramp_init_f32(dpc_ramp_f32_t *ramp, dpc_f32_t rise, dpc_f32_t fall, dpc_f32_t ts)
{
    if (ramp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_ramp_f32_t empty = {0};
    *ramp                      = empty;
    if (!dpc_isfinite_f32(rise) || !dpc_isfinite_f32(fall) || !dpc_isfinite_f32(ts))
    {
        return DPC_ERR_PARAM;
    }
    if ((rise < 0.0f) || (fall < 0.0f) || (ts <= 0.0f) || (rise > 1.0e6f) || (fall > 1.0e6f) || (ts > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    ramp->rise = rise * ts;
    ramp->fall = fall * ts;
    return DPC_OK;
}

dpc_f32_t dpc_ramp_run_f32(dpc_ramp_f32_t *ramp, dpc_f32_t goal)
{
    const dpc_f32_t delta = goal - ramp->value;
    if ((delta > ramp->rise) || (delta < -ramp->fall))
    {
        ramp->value += dpc_clamp_f32(delta, -ramp->fall, ramp->rise);
    }
    else
    {
        ramp->value = goal;
    }
    return ramp->value;
}
void dpc_ramp_reset_f32(dpc_ramp_f32_t *ramp, dpc_f32_t preset)
{
    ramp->value = preset;
}

dpc_status_t dpc_ramp_set_rate_f32(dpc_ramp_f32_t *ramp, dpc_f32_t rise,
                                    dpc_f32_t fall, dpc_f32_t ts)
{
    if (ramp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f32(rise) == 0u) || (dpc_isfinite_f32(fall) == 0u) ||
        (dpc_isfinite_f32(ts) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((rise < 0.0f) || (fall < 0.0f) || (ts <= 0.0f) ||
        (rise > 1.0e6f) || (fall > 1.0e6f) || (ts > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    ramp->rise = rise * ts;
    ramp->fall = fall * ts;
    return DPC_OK;
}
