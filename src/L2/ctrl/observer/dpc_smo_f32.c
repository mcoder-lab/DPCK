/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_smo_f32.c
 *  @brief 滑模观测器系数与数值稳定性界限。
 */
#include "L2/ctrl/observer/dpc_smo_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_smo_init_f32(dpc_smo_f32_t *smo, const dpc_smo_cfg_f32_t *cfg)
{
    if (smo == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_smo_f32_t empty = {0};
    *smo                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->rs) || !dpc_isfinite_f32(cfg->ls) ||
        !dpc_isfinite_f32(cfg->slide_gain) || !dpc_isfinite_f32(cfg->boundary) || !dpc_isfinite_f32(cfg->emf_tau) ||
        !dpc_isfinite_f32(cfg->emf_scale) || !dpc_isfinite_f32(cfg->emf_min) || !dpc_isfinite_f32(cfg->q_tolerance))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->rs <= 0.0f) || (cfg->rs > 100.0f) || (cfg->ls < 1.0e-5f) || (cfg->ls > 0.1f) ||
        (cfg->slide_gain <= 0.0f) || (cfg->slide_gain > 100.0f) || (cfg->boundary < 1.0e-3f) ||
        (cfg->boundary > 100.0f) || (cfg->emf_tau < 1.0e-5f) || (cfg->emf_tau > 0.1f) || (cfg->emf_scale <= 0.0f) ||
        (cfg->emf_scale > 100.0f) || (cfg->emf_min <= 0.0f) || (cfg->emf_min > 100.0f) || (cfg->q_tolerance <= 0.0f) ||
        (cfg->q_tolerance >= 1.0f) || (cfg->confirm_ticks < 10u) || (cfg->confirm_ticks > 10000u))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t ts        = cfg->pll.ts;
    const dpc_f32_t stiffness = cfg->rs + cfg->slide_gain / cfg->boundary;
    if ((ts / cfg->ls * stiffness >= 1.0f) || (cfg->pll.omega_max * cfg->emf_tau > 3.0f) ||
        (dpc_srf_pll_init_f32(&smo->pll, &cfg->pll) != DPC_OK))
    {
        return DPC_ERR_RANGE;
    }
    smo->ts_over_l     = ts / cfg->ls;
    smo->rs            = cfg->rs;
    smo->slide_gain    = cfg->slide_gain;
    smo->inv_boundary  = 1.0f / cfg->boundary;
    smo->emf_alpha     = ts / (ts + cfg->emf_tau);
    smo->emf_scale     = cfg->emf_scale;
    smo->emf_min2      = cfg->emf_min * cfg->emf_min;
    smo->emf_tau       = cfg->emf_tau;
    smo->q_tolerance   = cfg->q_tolerance;
    smo->confirm_ticks = cfg->confirm_ticks;
    return DPC_OK;
}
