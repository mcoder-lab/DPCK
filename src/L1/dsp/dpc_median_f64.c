/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_median_f32.c。 */
/** @file dpc_median_f64.c
 *  @brief 固定宽度中值排序和异常输入拒绝。
 */
#include "L1/dsp/dpc_median_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_median_init_f64(dpc_median_f64_t *filter, uint16_t window)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_median_f64_t empty = {0};
    *filter = empty;
    if ((window != 3u) && (window != 5u))
    {
        return DPC_ERR_RANGE;
    }
    filter->window = window;
    return DPC_OK;
}

dpc_status_t dpc_median_run_f64(dpc_median_f64_t *filter, dpc_f64_t input, dpc_f64_t *median)
{
    if (median == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *median = 0.0;
    if ((filter == NULL) || ((filter->window != 3u) && (filter->window != 5u)) ||
        (dpc_isfinite_f64(input) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    filter->history[filter->next] = input;
    filter->next = (uint16_t)((filter->next + 1u) % filter->window);
    if (filter->filled < filter->window)
    {
        ++filter->filled;
    }
    dpc_f64_t sorted[5] = {0};
    for (uint16_t i = 0u; i < filter->filled; ++i)
    {
        const dpc_f64_t value = filter->history[i];
        uint16_t j = i;
        while ((j > 0u) && (sorted[j - 1u] > value))
        {
            sorted[j] = sorted[j - 1u];
            --j;
        }
        sorted[j] = value;
    }
    *median = sorted[(filter->filled - 1u) / 2u];
    return DPC_OK;
}
