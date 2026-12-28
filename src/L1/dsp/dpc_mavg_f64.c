/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_mavg_f32.c。 */
/** @file dpc_mavg_f64.c
 *  @brief 滑动总和补偿与慢速显式重基准。
 */
#include "L1/dsp/dpc_mavg_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <math.h>
#include <stddef.h>

dpc_status_t dpc_mavg_init_f64(dpc_mavg_f64_t *filter, uint16_t window)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_mavg_f64_t empty = {0};
    *filter = empty;
    if ((window == 0u) || (window > DPC_MAVG_MAX_TAPS))
    {
        return DPC_ERR_RANGE;
    }
    filter->window = window;
    return DPC_OK;
}

/* TwoSum 分离加法舍入残差，不要求两项按绝对值排序。 */
static dpc_f64_t dpc_mavg_delta_error_f64(dpc_f64_t a, dpc_f64_t b, dpc_f64_t sum)
{
    const dpc_f64_t part = sum - a;
    return (a - (sum - part)) + (b - part);
}

/* FastTwoSum 用于累加与归一化。抵消后补偿量可能更大，必须按幅值选择顺序。 */
static dpc_f64_t dpc_mavg_error_f64(dpc_f64_t a, dpc_f64_t b, dpc_f64_t sum)
{
    return (fabs(a) >= fabs(b)) ? ((a - sum) + b) : ((b - sum) + a);
}

static void dpc_mavg_add_f64(dpc_mavg_f64_t *filter, dpc_f64_t delta)
{
    const dpc_f64_t updated = filter->sum + delta;
    filter->compensation -= dpc_mavg_error_f64(filter->sum, delta, updated);
    filter->sum = updated;
}

static void dpc_mavg_normalize_f64(dpc_mavg_f64_t *filter)
{
    const dpc_f64_t corrected = filter->sum - filter->compensation;
    const dpc_f64_t error = dpc_mavg_error_f64(filter->sum, -filter->compensation, corrected);
    filter->sum = dpc_flush_tiny_f64(corrected);
    filter->compensation = dpc_flush_tiny_f64(-error);
}

dpc_status_t dpc_mavg_run_f64(dpc_mavg_f64_t *filter, dpc_f64_t input, dpc_f64_t *value)
{
    if (value == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *value = 0.0;
    if ((filter == NULL) || (filter->window == 0u) || (filter->window > DPC_MAVG_MAX_TAPS))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f64(input) == 0u) || (input < -1.0e6) || (input > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t old = filter->ring[filter->index];
    filter->ring[filter->index] = input;
    /* 分别保留样本差和滑动求和的舍入残差，避免大信号移出时丢失小信号。 */
    const dpc_f64_t delta = input - old;
    const dpc_f64_t error = dpc_mavg_delta_error_f64(input, -old, delta);
    dpc_mavg_add_f64(filter, delta);
    filter->compensation -= error;
    dpc_mavg_normalize_f64(filter);
    ++filter->index;
    if (filter->index >= filter->window)
    {
        filter->index = 0u;
    }
    if (filter->filled < filter->window)
    {
        ++filter->filled;
    }
    *value = filter->sum / (dpc_f64_t)filter->filled;
    return DPC_OK;
}

dpc_status_t dpc_mavg_rebase_f64(dpc_mavg_f64_t *filter)
{
    if ((filter == NULL) || (filter->window == 0u) || (filter->window > DPC_MAVG_MAX_TAPS))
    {
        return DPC_ERR_PARAM;
    }
    filter->sum = 0.0;
    filter->compensation = 0.0;
    for (uint16_t i = 0u; i < filter->window; ++i)
    {
        dpc_mavg_add_f64(filter, filter->ring[i]);
    }
    dpc_mavg_normalize_f64(filter);
    return DPC_OK;
}
