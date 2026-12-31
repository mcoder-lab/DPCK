/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_glitch_mavg_f32.c
 * @brief   单精度三点中值抗毛刺与定长无漂移均值复合滤波器初始化、复位与校验执行实现。
 */
#include "L1/dsp/dpc_glitch_mavg_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_glitch_mavg_init_f32(dpc_glitch_mavg_f32_t *filter, uint32_t length)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_glitch_mavg_f32_t empty = {0};
    *filter                                  = empty;
    if ((length < 1u) || (length > DPC_GLITCH_MAVG_MAX_LEN))
    {
        return DPC_ERR_RANGE;
    }
    filter->length     = length;
    filter->inv_length = 1.0f / (dpc_f32_t)length;
    filter->ready      = 1u;
    return DPC_OK;
}

dpc_status_t dpc_glitch_mavg_reset_f32(dpc_glitch_mavg_f32_t *filter, dpc_f32_t initial, uint32_t seed_now)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((filter->ready == 0u) || (filter->length < 1u) || (filter->length > DPC_GLITCH_MAVG_MAX_LEN))
    {
        return DPC_ERR_STATE;
    }
    if ((seed_now != 0u) && !dpc_isfinite_f32(initial))
    {
        return DPC_ERR_PARAM;
    }
    filter->next = 0u;
    if (seed_now != 0u)
    {
        filter->prev  = initial;
        filter->older = initial;
        for (uint32_t i = 0u; i < filter->length; ++i)
        {
            filter->window[i] = initial;
        }
        filter->primed = 1u;
    }
    else
    {
        filter->prev   = 0.0f;
        filter->older  = 0.0f;
        filter->primed = 0u;
    }
    return DPC_OK;
}

dpc_status_t dpc_glitch_mavg_run_f32(dpc_glitch_mavg_f32_t *filter, dpc_f32_t sample, dpc_f32_t *out)
{
    if ((filter == NULL) || (out == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if ((filter->ready == 0u) || (filter->length < 1u) || (filter->length > DPC_GLITCH_MAVG_MAX_LEN))
    {
        *out = 0.0f;
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f32(sample))
    {
        *out = 0.0f;
        return DPC_ERR_PARAM;
    }
    *out = dpc_glitch_mavg_step_inline_f32(filter, sample);
    return DPC_OK;
}
