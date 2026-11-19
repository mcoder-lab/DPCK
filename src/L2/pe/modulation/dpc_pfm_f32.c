/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pfm_f32.c
 *  @brief PFM 限速与频率指令。
 */
#include "L2/pe/modulation/dpc_pfm_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_pfm_init_f32(dpc_pfm_f32_t *pfm, const dpc_pfm_cfg_f32_t *cfg)
{
    if (pfm == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_pfm_f32_t empty = {0};
    *pfm                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->initial) ||
        !dpc_isfinite_f32(cfg->freq_min) || !dpc_isfinite_f32(cfg->freq_max) || !dpc_isfinite_f32(cfg->slew))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 0.01f) || (cfg->freq_min < 100.0f) || (cfg->freq_max > 500000.0f) ||
        (cfg->freq_max <= cfg->freq_min) || (cfg->initial < cfg->freq_min) || (cfg->initial > cfg->freq_max) ||
        (cfg->slew <= 0.0f) || (cfg->slew > 1.0e8f))
    {
        return DPC_ERR_RANGE;
    }
    pfm->frequency = cfg->initial;
    pfm->freq_min  = cfg->freq_min;
    pfm->freq_max  = cfg->freq_max;
    pfm->max_step  = cfg->slew * cfg->ts;
    pfm->ready     = 1u;
    return DPC_OK;
}

dpc_f32_t dpc_pfm_run_f32(dpc_pfm_f32_t *pfm, dpc_f32_t requested)
{
    const dpc_f32_t goal =
        (requested < pfm->freq_min) ? pfm->freq_min : ((requested > pfm->freq_max) ? pfm->freq_max : requested);
    const dpc_f32_t diff = goal - pfm->frequency;
    if (diff > pfm->max_step)
    {
        pfm->frequency += pfm->max_step;
    }
    else if (diff < -pfm->max_step)
    {
        pfm->frequency -= pfm->max_step;
    }
    else
    {
        pfm->frequency = goal;
    }
    return pfm->frequency;
}
