/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_sogi_fll_f32.c。 */
/** @file dpc_sogi_fll_f64.c
 *  @brief SOGI-FLL 连续状态一阶 Euler，正交误差梯度更新频率。
 */
#include "L2/ctrl/observer/dpc_sogi_fll_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_sogi_fll_init_f64(dpc_sogi_fll_f64_t *fll,
                                    const dpc_sogi_fll_cfg_f64_t *cfg)
{
    if (fll == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sogi_fll_f64_t empty = {0};
    *fll = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->omega_nom) == 0u) ||
        (dpc_isfinite_f64(cfg->omega_min) == 0u) ||
        (dpc_isfinite_f64(cfg->omega_max) == 0u) ||
        (dpc_isfinite_f64(cfg->k) == 0u) ||
        (dpc_isfinite_f64(cfg->gamma) == 0u) ||
        (dpc_isfinite_f64(cfg->min_signal) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 1.0e-3) ||
        (cfg->omega_min <= 0.0) || (cfg->omega_min >= cfg->omega_nom) ||
        (cfg->omega_nom >= cfg->omega_max) || (cfg->omega_max > 1000.0) ||
        (cfg->ts*cfg->omega_max > 0.1) ||
        (cfg->k <= 0.0) || (cfg->k > 3.0) ||
        (cfg->gamma <= 0.0) || (cfg->gamma > 1000.0) ||
        (cfg->min_signal <= 0.0) || (cfg->min_signal >= 1.0))
    {
        return DPC_ERR_RANGE;
    }
    fll->ts = cfg->ts;
    fll->omega = cfg->omega_nom;
    fll->omega_nom = cfg->omega_nom;
    fll->omega_min = cfg->omega_min;
    fll->omega_max = cfg->omega_max;
    fll->k = cfg->k;
    fll->gamma = cfg->gamma;
    fll->min2 = cfg->min_signal*cfg->min_signal;
    fll->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_sogi_fll_run_f64(dpc_sogi_fll_f64_t *fll, dpc_f64_t sample)
{
    if ((fll == NULL) || (fll->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(sample) == 0u) || (sample < -2.0) || (sample > 2.0))
    {
        dpc_sogi_fll_reset_f64(fll);
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t err = sample - fll->alpha;
    const dpc_f64_t xnext = fll->alpha +
                             fll->ts*fll->omega*(fll->k*err-fll->beta);
    const dpc_f64_t ynext = fll->beta + fll->ts*fll->omega*fll->alpha;
    fll->alpha = xnext;
    fll->beta = ynext;
    dpc_f64_t next = fll->omega-fll->ts*fll->gamma*err*ynext;
    if (next > fll->omega_max)
    {
        next = fll->omega_max;
    }
    else if (next < fll->omega_min)
    {
        next = fll->omega_min;
    }
    fll->omega = next;
    if ((dpc_isfinite_f64(xnext) == 0u) || (dpc_isfinite_f64(ynext) == 0u) ||
        (xnext < -4.0) || (xnext > 4.0) || (ynext < -4.0) || (ynext > 4.0))
    {
        dpc_sogi_fll_reset_f64(fll);
        return DPC_ERR_NUMERIC;
    }
    fll->valid = ((xnext*xnext+ynext*ynext) >= fll->min2) ? 1u : 0u;
    return DPC_OK;
}
void dpc_sogi_fll_reset_f64(dpc_sogi_fll_f64_t *fll)
{
    fll->alpha = 0.0;
    fll->beta = 0.0;
    fll->omega = fll->omega_nom;
    fll->valid = 0u;
}
