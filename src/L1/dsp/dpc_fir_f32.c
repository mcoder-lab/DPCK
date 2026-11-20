/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fir_f32.c
 *  @brief 行为有界的固定窗口 FIR。
 */
#include "L1/dsp/dpc_fir_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

dpc_status_t dpc_fir_init_f32(dpc_fir_f32_t *filter, const dpc_f32_t *taps, uint16_t count)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_fir_f32_t empty = {0};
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
        if ((dpc_isfinite_f32(taps[i]) == 0u) || (taps[i] > 1000.0f) ||
            (taps[i] < -1000.0f))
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

dpc_status_t dpc_fir_run_f32(dpc_fir_f32_t *filter, dpc_f32_t input, dpc_f32_t *output)
{
    if (output == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *output = 0.0f;
    if ((filter == NULL) || (filter->count == 0u) || (filter->count > DPC_FIR_MAX_TAPS))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f32(input) == 0u) || (input > 1.0e6f) || (input < -1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    filter->history[filter->next] = input;
    uint16_t index = filter->next;
    dpc_f32_t sum = 0.0f;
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
    *output = dpc_flush_tiny_f32(sum);
    return DPC_OK;
}

void dpc_fir_reset_f32(dpc_fir_f32_t *filter)
{
    for (uint16_t i = 0u; i < DPC_FIR_MAX_TAPS; ++i)
    {
        filter->history[i] = 0.0f;
    }
    filter->next = 0u;
}
