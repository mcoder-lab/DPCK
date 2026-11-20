/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_smo_f32.c。 */
/** @file dpc_smo_f64.c
 *  @brief 滑模观测器系数与数值稳定性界限。
 */
#include "L2/ctrl/observer/dpc_smo_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_smo_init_f64(dpc_smo_f64_t *smo, const dpc_smo_cfg_f64_t *cfg)
{
    if (smo == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_smo_f64_t empty = {0};
    *smo                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->rs) || !dpc_isfinite_f64(cfg->ls) ||
        !dpc_isfinite_f64(cfg->slide_gain) || !dpc_isfinite_f64(cfg->boundary) || !dpc_isfinite_f64(cfg->emf_tau) ||
        !dpc_isfinite_f64(cfg->emf_scale) || !dpc_isfinite_f64(cfg->emf_min) || !dpc_isfinite_f64(cfg->q_tolerance))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->rs <= 0.0) || (cfg->rs > 100.0) || (cfg->ls < 1.0e-5) || (cfg->ls > 0.1) ||
        (cfg->slide_gain <= 0.0) || (cfg->slide_gain > 100.0) || (cfg->boundary < 1.0e-3) ||
        (cfg->boundary > 100.0) || (cfg->emf_tau < 1.0e-5) || (cfg->emf_tau > 0.1) || (cfg->emf_scale <= 0.0) ||
        (cfg->emf_scale > 100.0) || (cfg->emf_min <= 0.0) || (cfg->emf_min > 100.0) || (cfg->q_tolerance <= 0.0) ||
        (cfg->q_tolerance >= 1.0) || (cfg->confirm_ticks < 10u) || (cfg->confirm_ticks > 10000u))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t ts        = cfg->pll.ts;
    const dpc_f64_t stiffness = cfg->rs + cfg->slide_gain / cfg->boundary;
    if ((ts / cfg->ls * stiffness >= 1.0) || (cfg->pll.omega_max * cfg->emf_tau > 3.0) ||
        (dpc_srf_pll_init_f64(&smo->pll, &cfg->pll) != DPC_OK))
    {
        return DPC_ERR_RANGE;
    }
    smo->ts_over_l     = ts / cfg->ls;
    smo->rs            = cfg->rs;
    smo->slide_gain    = cfg->slide_gain;
    smo->inv_boundary  = 1.0 / cfg->boundary;
    smo->emf_alpha     = ts / (ts + cfg->emf_tau);
    smo->emf_scale     = cfg->emf_scale;
    smo->emf_min2      = cfg->emf_min * cfg->emf_min;
    smo->emf_tau       = cfg->emf_tau;
    smo->q_tolerance   = cfg->q_tolerance;
    smo->confirm_ticks = cfg->confirm_ticks;
    return DPC_OK;
}

void dpc_smo_reset_f64(dpc_smo_f64_t *smo)
{
    smo->i_model.alpha = 0.0;
    smo->i_model.beta = 0.0;
    smo->emf.alpha = 0.0;
    smo->emf.beta = 0.0;
    dpc_pi_reset_f64(&smo->pll.loop, 0.0);
    smo->pll.theta = 0.0;
    smo->pll.omega = smo->pll.omega_nom;
    smo->pll.q_error = 0.0;
    smo->pll.d_axis = 0.0;
    smo->theta = 0.0;
    smo->stable = 0u;
    smo->unlock = 0u;
    smo->valid = 0u;
}
dpc_status_t dpc_smo_run_checked_f64(dpc_smo_f64_t *smo,
                                      const dpc_ab_f64_t *v, const dpc_ab_f64_t *i)
{
    if ((smo == NULL) || (smo->ts_over_l <= 0.0))
    {
        return DPC_ERR_STATE;
    }
    if ((v == NULL) || (i == NULL) ||
        (dpc_isfinite_f64(v->alpha) == 0u) || (dpc_isfinite_f64(v->beta) == 0u) ||
        (dpc_isfinite_f64(i->alpha) == 0u) || (dpc_isfinite_f64(i->beta) == 0u) ||
        (v->alpha < -1000.0) || (v->alpha > 1000.0) ||
        (v->beta < -1000.0) || (v->beta > 1000.0) ||
        (i->alpha < -100.0) || (i->alpha > 100.0) ||
        (i->beta < -100.0) || (i->beta > 100.0))
    {
        dpc_smo_reset_f64(smo);
        return DPC_ERR_RANGE;
    }
    dpc_smo_run_f64(smo, v, i);
    return DPC_OK;
}
