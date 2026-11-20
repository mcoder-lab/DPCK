/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_dsogi_pll_f32.c
 *  @brief 正负序选取：v+α=(α'-qβ')/2，v+β=(qα'+β')/2。
 */
#include "L2/ctrl/observer/dpc_dsogi_pll_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_dsogi_pll_init_f32(dpc_dsogi_pll_f32_t *pll,
                                     const dpc_dsogi_pll_cfg_f32_t *cfg)
{
    if (pll == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_dsogi_pll_f32_t empty = {0};
    *pll = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->k) == 0u) ||
        (dpc_isfinite_f32(cfg->min_amplitude) == 0u) ||
        (dpc_isfinite_f32(cfg->q_tolerance) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->k <= 0.0f) || (cfg->k > 3.0f) ||
        (cfg->min_amplitude <= 0.0f) || (cfg->min_amplitude >= 1.0f) ||
        (cfg->q_tolerance <= 0.0f) || (cfg->q_tolerance >= 1.0f) ||
        (cfg->confirm_ticks < 4u) || (cfg->confirm_ticks > 10000u))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_sogi_cfg_f32_t sc = {cfg->srf.ts, cfg->srf.omega_nom, cfg->k, 1.0f};
    if ((dpc_sogi_init_f32(&pll->alpha, &sc) != DPC_OK) ||
        (dpc_sogi_init_f32(&pll->beta, &sc) != DPC_OK) ||
        (dpc_srf_pll_init_f32(&pll->pll, &cfg->srf) != DPC_OK))
    {
        *pll = empty;
        return DPC_ERR_RANGE;
    }
    pll->min2 = cfg->min_amplitude*cfg->min_amplitude;
    pll->q_tolerance = cfg->q_tolerance;
    pll->confirm_ticks = cfg->confirm_ticks;
    pll->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_dsogi_pll_run_f32(dpc_dsogi_pll_f32_t *pll, const dpc_ab_f32_t *ab)
{
    if ((pll == NULL) || (pll->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((ab == NULL) || (dpc_isfinite_f32(ab->alpha) == 0u) ||
        (dpc_isfinite_f32(ab->beta) == 0u) ||
        (ab->alpha > 2.0f) || (ab->alpha < -2.0f) ||
        (ab->beta > 2.0f) || (ab->beta < -2.0f))
    {
        dpc_dsogi_pll_reset_f32(pll);
        return DPC_ERR_RANGE;
    }
    dpc_ab_f32_t qalpha;
    dpc_ab_f32_t qbeta;
    if ((dpc_sogi_run_f32(&pll->alpha, ab->alpha, &qalpha) != DPC_OK) ||
        (dpc_sogi_run_f32(&pll->beta, ab->beta, &qbeta) != DPC_OK))
    {
        dpc_dsogi_pll_reset_f32(pll);
        return DPC_ERR_STATE;
    }
    pll->positive.alpha = 0.5f*(qalpha.alpha - qbeta.beta);
    pll->positive.beta = 0.5f*(qalpha.beta + qbeta.alpha);
    pll->negative.alpha = 0.5f*(qalpha.alpha + qbeta.beta);
    pll->negative.beta = 0.5f*(qbeta.alpha - qalpha.beta);
    const dpc_f32_t magnitude2 = pll->positive.alpha*pll->positive.alpha +
                                  pll->positive.beta*pll->positive.beta;
    if (magnitude2 < pll->min2)
    {
        pll->stable = 0u;
        pll->valid = 0u;
        return DPC_OK;
    }
    (void)dpc_srf_pll_run_f32(&pll->pll, &pll->positive);
    if ((pll->pll.d_axis > 0.0f) &&
        (pll->pll.q_error < pll->q_tolerance) &&
        (pll->pll.q_error > -pll->q_tolerance))
    {
        if (pll->stable < pll->confirm_ticks)
        {
            ++pll->stable;
        }
        if (pll->stable >= pll->confirm_ticks)
        {
            pll->valid = 1u;
        }
    }
    else
    {
        pll->stable = 0u;
        pll->valid = 0u;
    }
    return DPC_OK;
}
void dpc_dsogi_pll_reset_f32(dpc_dsogi_pll_f32_t *pll)
{
    dpc_sogi_reset_f32(&pll->alpha);
    dpc_sogi_reset_f32(&pll->beta);
    dpc_pi_reset_f32(&pll->pll.loop, 0.0f);
    pll->pll.theta = 0.0f;
    pll->pll.omega = pll->pll.omega_nom;
    pll->pll.q_error = 0.0f;
    pll->pll.d_axis = 0.0f;
    pll->positive.alpha = 0.0f;
    pll->positive.beta = 0.0f;
    pll->negative.alpha = 0.0f;
    pll->negative.beta = 0.0f;
    pll->stable = 0u;
    pll->valid = 0u;
}
