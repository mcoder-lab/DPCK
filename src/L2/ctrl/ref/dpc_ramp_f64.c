/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ramp_f32.c。 */
/** @file dpc_ramp_f64.c
 *  @brief 分开设置上升和下降速率的斜坡。
 */
#include "L2/ctrl/ref/dpc_ramp_f64.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

dpc_status_t dpc_ramp_init_f64(dpc_ramp_f64_t *ramp, dpc_f64_t rise, dpc_f64_t fall, dpc_f64_t ts)
{
    if (ramp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_ramp_f64_t empty = {0};
    *ramp                      = empty;
    if (!dpc_isfinite_f64(rise) || !dpc_isfinite_f64(fall) || !dpc_isfinite_f64(ts))
    {
        return DPC_ERR_PARAM;
    }
    if ((rise < 0.0) || (fall < 0.0) || (ts <= 0.0) || (rise > 1.0e6) || (fall > 1.0e6) || (ts > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    ramp->rise = rise * ts;
    ramp->fall = fall * ts;
    return DPC_OK;
}

dpc_f64_t dpc_ramp_run_f64(dpc_ramp_f64_t *ramp, dpc_f64_t goal)
{
    const dpc_f64_t delta = goal - ramp->value;
    if ((delta > ramp->rise) || (delta < -ramp->fall))
    {
        ramp->value += dpc_clamp_f64(delta, -ramp->fall, ramp->rise);
    }
    else
    {
        ramp->value = goal;
    }
    return ramp->value;
}
void dpc_ramp_reset_f64(dpc_ramp_f64_t *ramp, dpc_f64_t preset)
{
    ramp->value = preset;
}

dpc_status_t dpc_ramp_set_rate_f64(dpc_ramp_f64_t *ramp, dpc_f64_t rise,
                                    dpc_f64_t fall, dpc_f64_t ts)
{
    if (ramp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f64(rise) == 0u) || (dpc_isfinite_f64(fall) == 0u) ||
        (dpc_isfinite_f64(ts) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((rise < 0.0) || (fall < 0.0) || (ts <= 0.0) ||
        (rise > 1.0e6) || (fall > 1.0e6) || (ts > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    ramp->rise = rise * ts;
    ramp->fall = fall * ts;
    return DPC_OK;
}
