/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_pfm_f32.c。 */
/** @file dpc_pfm_f64.c
 *  @brief PFM 限速、复位、NaN 防护与开关周期换算。
 */
#include "L2/pe/modulation/dpc_pfm_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_pfm_init_f64(dpc_pfm_f64_t *pfm, const dpc_pfm_cfg_f64_t *cfg)
{
    if (pfm == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_pfm_f64_t empty = {0};
    *pfm                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->ts) || !dpc_isfinite_f64(cfg->initial) ||
        !dpc_isfinite_f64(cfg->freq_min) || !dpc_isfinite_f64(cfg->freq_max) || !dpc_isfinite_f64(cfg->slew))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 0.01) || (cfg->freq_min < 100.0) || (cfg->freq_max > 500000.0) ||
        (cfg->freq_max <= cfg->freq_min) || (cfg->initial < cfg->freq_min) || (cfg->initial > cfg->freq_max) ||
        (cfg->slew <= 0.0) || (cfg->slew > 1.0e8))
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

dpc_f64_t dpc_pfm_run_f64(dpc_pfm_f64_t *pfm, dpc_f64_t requested)
{
    if ((pfm == NULL) || (pfm->ready == 0u))
    {
        return 0.0;
    }
    if (!dpc_isfinite_f64(requested))
    {
        return pfm->frequency;
    }
    const dpc_f64_t goal =
        (requested < pfm->freq_min) ? pfm->freq_min : ((requested > pfm->freq_max) ? pfm->freq_max : requested);
    const dpc_f64_t diff = goal - pfm->frequency;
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

dpc_status_t dpc_pfm_reset_f64(dpc_pfm_f64_t *pfm, dpc_f64_t frequency)
{
    if (pfm == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (pfm->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f64(frequency))
    {
        return DPC_ERR_PARAM;
    }
    if ((frequency < pfm->freq_min) || (frequency > pfm->freq_max))
    {
        return DPC_ERR_RANGE;
    }
    pfm->frequency = frequency;
    return DPC_OK;
}

dpc_status_t dpc_pfm_step_f64(dpc_pfm_f64_t *pfm, dpc_f64_t requested, dpc_f64_t *freq_out, dpc_f64_t *period_out)
{
    if ((freq_out == NULL) || (period_out == NULL))
    {
        return DPC_ERR_PARAM;
    }
    *freq_out   = 0.0;
    *period_out = 0.0;
    if (pfm == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (pfm->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f64(requested))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f64_t freq = dpc_pfm_run_f64(pfm, requested);
    *freq_out            = freq;
    *period_out          = 1.0 / freq;
    return DPC_OK;
}
