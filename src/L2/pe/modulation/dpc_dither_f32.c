/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_dither_f32.c
 *  @brief 确定性三角波与有界 xorshift32 开关频率展频抖动实现。
 */
#include "L2/pe/modulation/dpc_dither_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_dither_init_f32(dpc_dither_f32_t *dither, const dpc_dither_cfg_f32_t *cfg)
{
    if (dither == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_dither_f32_t empty = {0};
    *dither                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->f_nom) || !dpc_isfinite_f32(cfg->depth) ||
        !dpc_isfinite_f32(cfg->f_min) || !dpc_isfinite_f32(cfg->f_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->f_nom < 100.0f) || (cfg->f_nom > 500000.0f) || (cfg->depth <= 0.0f) || (cfg->depth > 0.1f) ||
        (cfg->f_min < 100.0f) || (cfg->f_max > 500000.0f) || (cfg->f_max <= cfg->f_min) ||
        (cfg->f_nom < cfg->f_min) || (cfg->f_nom > cfg->f_max) || (cfg->mode > DPC_DITHER_PRBS))
    {
        return DPC_ERR_RANGE;
    }
    if ((cfg->mode == DPC_DITHER_TRIANGLE) && ((cfg->half_period == 0u) || (cfg->half_period > 10000u)))
    {
        return DPC_ERR_RANGE;
    }
    if ((cfg->mode == DPC_DITHER_PRBS) && (cfg->seed == 0u))
    {
        return DPC_ERR_RANGE;
    }

    dither->f_nom           = cfg->f_nom;
    dither->span            = cfg->f_nom * cfg->depth;
    dither->half_period     = (cfg->mode == DPC_DITHER_TRIANGLE) ? cfg->half_period : 1u;
    dither->inv_half_period = 1.0f / (dpc_f32_t)dither->half_period;
    dither->f_min           = cfg->f_min;
    dither->f_max           = cfg->f_max;
    dither->frequency       = cfg->f_nom;
    dither->step            = 0u;
    dither->seed            = (cfg->seed != 0u) ? cfg->seed : 1u;
    dither->prng            = dither->seed;
    dither->mode            = cfg->mode;
    dither->ready           = 1u;
    return DPC_OK;
}

dpc_status_t dpc_dither_reset_f32(dpc_dither_f32_t *dither)
{
    if (dither == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (dither->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    dither->step      = 0u;
    dither->prng      = dither->seed;
    dither->frequency = dither->f_nom;
    return DPC_OK;
}

dpc_status_t dpc_dither_run_f32(dpc_dither_f32_t *dither, uint32_t enable, dpc_f32_t *freq_out)
{
    if (freq_out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *freq_out = 0.0f;
    if (dither == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (dither->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (enable > 1u)
    {
        return DPC_ERR_RANGE;
    }
    if (enable == 0u)
    {
        dither->frequency = dither->f_nom;
        *freq_out         = dither->f_nom;
        return DPC_OK;
    }

    dpc_f32_t norm = 0.0f;
    if (dither->mode == DPC_DITHER_TRIANGLE)
    {
        if (dither->step < dither->half_period)
        {
            norm = -1.0f + 2.0f * (dpc_f32_t)dither->step * dither->inv_half_period;
        }
        else
        {
            norm = 1.0f - 2.0f * (dpc_f32_t)(dither->step - dither->half_period) * dither->inv_half_period;
        }
        ++dither->step;
        if (dither->step >= (2u * dither->half_period))
        {
            dither->step = 0u;
        }
    }
    else
    {
        uint32_t state = dither->prng;
        state ^= state << 13u;
        state ^= state >> 17u;
        state ^= state << 5u;
        dither->prng        = state;
        const uint32_t u16  = (state >> 16u) & 65535u;
        norm                = (dpc_f32_t)u16 * (2.0f / 65535.0f) - 1.0f;
    }

    dither->frequency = dpc_clamp_f32(dither->f_nom + dither->span * norm, dither->f_min, dither->f_max);
    *freq_out         = dither->frequency;
    return DPC_OK;
}
