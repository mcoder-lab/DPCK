/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_diff_f32.c。 */
/** @file dpc_diff_f64.c
 *  @brief 平滑微分系数与数值状态。
 */
#include "L1/dsp/dpc_diff_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_diff_init_f64(dpc_diff_f64_t *diff, dpc_f64_t ts, dpc_f64_t tau)
{
    if (diff == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_diff_f64_t empty = {0};
    *diff = empty;
    if ((dpc_isfinite_f64(ts) == 0u) || (dpc_isfinite_f64(tau) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < 1.0e-6) || (ts > 1.0e3) || (tau < DBL_MIN))
    {
        return DPC_ERR_RANGE;
    }
    if (ts >= tau)
    {
        diff->alpha = 1.0 / (1.0 + tau / ts);
    }
    else
    {
        const dpc_f64_t ratio = ts / tau;
        diff->alpha = ratio / (1.0 + ratio);
    }
    diff->inv_ts = 1.0 / ts;
    return (diff->alpha > 0.0) ? DPC_OK : DPC_ERR_RANGE;
}

dpc_f64_t dpc_diff_run_f64(dpc_diff_f64_t *diff, dpc_f64_t input)
{
    const dpc_f64_t derivative = (input - diff->previous) * diff->inv_ts;
    diff->out = dpc_flush_tiny_f64(diff->out + diff->alpha * (derivative - diff->out));
    diff->previous = input;
    return diff->out;
}

void dpc_diff_reset_f64(dpc_diff_f64_t *diff, dpc_f64_t input)
{
    diff->previous = input;
    diff->out = 0.0;
}
