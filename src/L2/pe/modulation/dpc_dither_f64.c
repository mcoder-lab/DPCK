/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_dither_f32.c。 */
/** @file dpc_dither_f64.c
 *  @brief 确定性三角波与有界 xorshift32 开关频率展频抖动实现。
 */
#include "L2/pe/modulation/dpc_dither_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_dither_init_f64(dpc_dither_f64_t *dither, const dpc_dither_cfg_f64_t *cfg)
{
    if (dither == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_dither_f64_t empty = {0};
    *dither                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->f_nom) || !dpc_isfinite_f64(cfg->depth) ||
        !dpc_isfinite_f64(cfg->f_min) || !dpc_isfinite_f64(cfg->f_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->f_nom < 100.0) || (cfg->f_nom > 500000.0) || (cfg->depth <= 0.0) || (cfg->depth > 0.1) ||
        (cfg->f_min < 100.0) || (cfg->f_max > 500000.0) || (cfg->f_max <= cfg->f_min) ||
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
    dither->inv_half_period = 1.0 / (dpc_f64_t)dither->half_period;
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

dpc_status_t dpc_dither_reset_f64(dpc_dither_f64_t *dither)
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

dpc_status_t dpc_dither_run_f64(dpc_dither_f64_t *dither, uint32_t enable, dpc_f64_t *freq_out)
{
    if (freq_out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *freq_out = 0.0;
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

    dpc_f64_t norm = 0.0;
    if (dither->mode == DPC_DITHER_TRIANGLE)
    {
        if (dither->step < dither->half_period)
        {
            norm = -1.0 + 2.0 * (dpc_f64_t)dither->step * dither->inv_half_period;
        }
        else
        {
            norm = 1.0 - 2.0 * (dpc_f64_t)(dither->step - dither->half_period) * dither->inv_half_period;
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
        norm                = (dpc_f64_t)u16 * (2.0 / 65535.0) - 1.0;
    }

    dither->frequency = dpc_clamp_f64(dither->f_nom + dither->span * norm, dither->f_min, dither->f_max);
    *freq_out         = dither->frequency;
    return DPC_OK;
}
