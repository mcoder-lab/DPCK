/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_stat_f32.c
 *  @brief Welford 更新与总体方差。
 */
#include "L1/math/dpc_stat_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_stat_init_f32(dpc_stat_f32_t *stat)
{
    if (stat == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_stat_f32_t empty = {0};
    *stat = empty;
    return DPC_OK;
}

dpc_status_t dpc_stat_update_f32(dpc_stat_f32_t *stat, dpc_f32_t sample)
{
    if ((stat == NULL) || (dpc_isfinite_f32(sample) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((stat->count >= DPC_STAT_MAX_COUNT_F32) ||
        (sample < -DPC_STAT_MAX_SAMPLE_F32) || (sample > DPC_STAT_MAX_SAMPLE_F32))
    {
        return DPC_ERR_RANGE;
    }
    const uint32_t next = stat->count + 1u;
    if (stat->count == 0u)
    {
        stat->min = sample;
        stat->max = sample;
    }
    else
    {
        stat->min = (sample < stat->min) ? sample : stat->min;
        stat->max = (sample > stat->max) ? sample : stat->max;
    }
    const dpc_f32_t delta = sample - stat->mean;
    stat->mean += delta / (dpc_f32_t)next;
    stat->m2 += delta * (sample - stat->mean);
    stat->count = next;
    return DPC_OK;
}

dpc_status_t dpc_stat_variance_f32(const dpc_stat_f32_t *stat, dpc_f32_t *variance)
{
    if (variance == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *variance = 0.0f;
    if ((stat == NULL) || (stat->count == 0u))
    {
        return DPC_ERR_PARAM;
    }
    *variance = stat->m2 / (dpc_f32_t)stat->count;
    return DPC_OK;
}
