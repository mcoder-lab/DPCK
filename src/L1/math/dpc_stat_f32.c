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

static dpc_status_t dpc_stat_accept_f32(dpc_stat_f32_t *stat, dpc_f32_t sample)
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
    ++stat->count;
    return DPC_OK;
}

dpc_status_t dpc_stat_update_f32(dpc_stat_f32_t *stat, dpc_f32_t sample)
{
    const dpc_status_t status = dpc_stat_accept_f32(stat, sample);
    if (status != DPC_OK)
    {
        return status;
    }
    const dpc_f32_t delta = sample - stat->mean;
    stat->mean += delta / (dpc_f32_t)stat->count;
    stat->m2 += delta * (sample - stat->mean);
    return DPC_OK;
}

dpc_status_t dpc_stat_compensated_init_f32(dpc_stat_compensated_f32_t *stat)
{
    if (stat == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_stat_compensated_f32_t empty = {0};
    *stat = empty;
    return DPC_OK;
}

/* TwoSum 记录低位，增量大于已有累计值时仍可用。 */
static void dpc_stat_add_f32(dpc_f32_t *value, dpc_f32_t *tail, dpc_f32_t increment)
{
    const dpc_f32_t adjusted = increment + *tail;
    const dpc_f32_t sum = *value + adjusted;
    const dpc_f32_t part = sum - *value;
    *tail = (*value - (sum - part)) + (adjusted - part);
    *value = sum;
}

dpc_status_t dpc_stat_compensated_update_f32(dpc_stat_compensated_f32_t *stat, dpc_f32_t sample)
{
    if (stat == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_stat_f32_t *s = &stat->stats;
    const dpc_status_t status = dpc_stat_accept_f32(s, sample);
    if (status != DPC_OK)
    {
        return status;
    }
    /* 先消去直流量再减低位。用理论均值增量，避免再次减去舍入后的大均值。 */
    const dpc_f32_t delta = (sample - s->mean) - stat->mean_tail;
    const dpc_f32_t step = delta / (dpc_f32_t)s->count;
    dpc_stat_add_f32(&s->mean, &stat->mean_tail, step);
    dpc_stat_add_f32(&s->m2, &stat->m2_tail, delta * (delta - step));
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
