/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_thresh_f32.c。 */
/** @file dpc_thresh_f64.c
 *  @brief 高阈值滞回与连续采样资格判定。
 */
#include "L2/pe/protect/dpc_thresh_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_thresh_init_f64(dpc_thresh_f64_t *thresh, dpc_f64_t trip, dpc_f64_t release, uint32_t samples)
{
    if (thresh == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_thresh_f64_t empty = {0};
    *thresh                      = empty;
    if (!dpc_isfinite_f64(trip) || !dpc_isfinite_f64(release))
    {
        return DPC_ERR_PARAM;
    }
    if ((release > trip) || (samples == 0u))
    {
        return DPC_ERR_RANGE;
    }
    thresh->trip    = trip;
    thresh->release = release;
    thresh->samples = samples;
    return DPC_OK;
}

uint32_t dpc_thresh_run_f64(dpc_thresh_f64_t *thresh, dpc_f64_t sample)
{
    if (!dpc_isfinite_f64(sample))
    {
        thresh->active = 1u;
        thresh->count  = thresh->samples;
    }
    else if (thresh->active != 0u)
    {
        if (sample <= thresh->release)
        {
            thresh->active = 0u;
            thresh->count  = 0u;
        }
    }
    else if (sample >= thresh->trip)
    {
        thresh->count++;
        if (thresh->count >= thresh->samples)
        {
            thresh->active = 1u;
        }
    }
    else
    {
        thresh->count = 0u;
    }
    return thresh->active;
}
