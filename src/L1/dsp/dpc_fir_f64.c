/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_fir_f32.c。 */
/** @file dpc_fir_f64.c
 *  @brief 行为有界的固定窗口 FIR。
 */
#include "L1/dsp/dpc_fir_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

dpc_status_t dpc_fir_init_f64(dpc_fir_f64_t *filter, const dpc_f64_t *taps, uint16_t count)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_fir_f64_t empty = {0};
    *filter = empty;
    if (taps == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((count == 0u) || (count > DPC_FIR_MAX_TAPS))
    {
        return DPC_ERR_RANGE;
    }
    for (uint16_t i = 0u; i < count; ++i)
    {
        if ((dpc_isfinite_f64(taps[i]) == 0u) || (taps[i] > 1000.0) ||
            (taps[i] < -1000.0))
        {
            return DPC_ERR_RANGE;
        }
    }
    for (uint16_t i = 0u; i < count; ++i)
    {
        filter->taps[i] = taps[i];
    }
    filter->count = count;
    return DPC_OK;
}

dpc_status_t dpc_fir_run_f64(dpc_fir_f64_t *filter, dpc_f64_t input, dpc_f64_t *output)
{
    if (output == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *output = 0.0;
    if ((filter == NULL) || (filter->count == 0u) || (filter->count > DPC_FIR_MAX_TAPS))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f64(input) == 0u) || (input > 1.0e6) || (input < -1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    filter->history[filter->next] = input;
    uint16_t index = filter->next;
    dpc_f64_t sum = 0.0;
    for (uint16_t i = 0u; i < filter->count; ++i)
    {
        sum += filter->taps[i] * filter->history[index];
        index = (index == 0u) ? (uint16_t)(filter->count - 1u) : (uint16_t)(index - 1u);
    }
    ++filter->next;
    if (filter->next >= filter->count)
    {
        filter->next = 0u;
    }
    *output = dpc_flush_tiny_f64(sum);
    return DPC_OK;
}

void dpc_fir_reset_f64(dpc_fir_f64_t *filter)
{
    for (uint16_t i = 0u; i < DPC_FIR_MAX_TAPS; ++i)
    {
        filter->history[i] = 0.0;
    }
    filter->next = 0u;
}
