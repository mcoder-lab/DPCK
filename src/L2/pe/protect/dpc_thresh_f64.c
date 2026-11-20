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
dpc_status_t dpc_thresh_window_init_f64(dpc_thresh_window_f64_t *guard,
                                         dpc_f64_t low_trip, dpc_f64_t low_release,
                                         dpc_f64_t high_release, dpc_f64_t high_trip,
                                         uint32_t trip_need, uint32_t release_need)
{
    if (guard == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_thresh_window_f64_t empty = {0};
    *guard = empty;
    if ((dpc_isfinite_f64(low_trip) == 0u) || (dpc_isfinite_f64(low_release) == 0u) ||
        (dpc_isfinite_f64(high_release) == 0u) || (dpc_isfinite_f64(high_trip) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((low_trip >= low_release) || (low_release > high_release) ||
        (high_release >= high_trip) || (trip_need == 0u) || (trip_need > 1000000u) ||
        (release_need == 0u) || (release_need > 1000000u))
    {
        return DPC_ERR_RANGE;
    }
    guard->low_trip = low_trip;
    guard->low_release = low_release;
    guard->high_release = high_release;
    guard->high_trip = high_trip;
    guard->trip_need = trip_need;
    guard->release_need = release_need;
    return DPC_OK;
}

uint16_t dpc_thresh_window_run_f64(dpc_thresh_window_f64_t *guard, dpc_f64_t sample)
{
    if (dpc_isfinite_f64(sample) == 0u)
    {
        guard->state = DPC_THRESH_NUMERIC;
        guard->count = 0u;
        return guard->state;
    }
    if (guard->state == DPC_THRESH_NUMERIC)
    {
        return guard->state;
    }
    if (guard->state == DPC_THRESH_OK)
    {
        uint16_t next = DPC_THRESH_OK;
        if (sample <= guard->low_trip)
        {
            next = DPC_THRESH_LOW;
        }
        else if (sample >= guard->high_trip)
        {
            next = DPC_THRESH_HIGH;
        }
        if (next != guard->pending)
        {
            guard->count = 0u;
            guard->pending = next;
        }
        if (next != DPC_THRESH_OK)
        {
            if (guard->count < guard->trip_need)
            {
                ++guard->count;
            }
            if (guard->count == guard->trip_need)
            {
                guard->state = next;
                guard->count = 0u;
                guard->pending = DPC_THRESH_OK;
            }
        }
    }
    else
    {
        const uint16_t released = (guard->state == DPC_THRESH_LOW) ?
                                   ((sample >= guard->low_release) ? 1u : 0u) :
                                   ((sample <= guard->high_release) ? 1u : 0u);
        if (released == 0u)
        {
            guard->count = 0u;
        }
        else
        {
            if (guard->count < guard->release_need)
            {
                ++guard->count;
            }
            if (guard->count == guard->release_need)
            {
                guard->state = DPC_THRESH_OK;
                guard->count = 0u;
            }
        }
    }
    return guard->state;
}

void dpc_thresh_window_reset_f64(dpc_thresh_window_f64_t *guard)
{
    guard->count = 0u;
    guard->state = DPC_THRESH_OK;
    guard->pending = DPC_THRESH_OK;
}
