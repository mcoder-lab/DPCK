/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_srf_pll_f32.c
 *  @brief SRF-PLL 配置与输入契约检查。
 */
#include "L2/ctrl/observer/dpc_srf_pll_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_srf_pll_init_f32(dpc_srf_pll_f32_t *pll, const dpc_srf_pll_cfg_f32_t *cfg)
{
    if (pll == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_srf_pll_f32_t empty = {0};
    *pll                          = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->kp) || !dpc_isfinite_f32(cfg->ki) ||
        !dpc_isfinite_f32(cfg->omega_nom) || !dpc_isfinite_f32(cfg->omega_min) || !dpc_isfinite_f32(cfg->omega_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->kp < 0.0f) || (cfg->ki < 0.0f) || (cfg->kp > 1.0e5f) ||
        (cfg->ki > 1.0e6f) || (cfg->omega_min <= 0.0f) || (cfg->omega_nom <= cfg->omega_min) ||
        (cfg->omega_nom >= cfg->omega_max) || (cfg->omega_max > 1000.0f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_pi_cfg_f32_t pi_cfg = {cfg->kp, cfg->ki, cfg->ts, cfg->omega_min - cfg->omega_nom,
                                     cfg->omega_max - cfg->omega_nom};
    const dpc_status_t     status = dpc_pi_init_f32(&pll->loop, &pi_cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    pll->omega_nom = cfg->omega_nom;
    pll->omega     = cfg->omega_nom;
    pll->ts        = cfg->ts;
    return DPC_OK;
}
dpc_status_t dpc_srf_pll_guard_init_f32(dpc_srf_pll_guard_f32_t *guard,
                                         const dpc_srf_pll_cfg_f32_t *cfg,
                                         dpc_f32_t min_amplitude, dpc_f32_t q_tol,
                                         uint32_t confirm)
{
    if (guard == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_srf_pll_guard_f32_t empty = {0};
    *guard = empty;
    if ((dpc_isfinite_f32(min_amplitude) == 0u) || (dpc_isfinite_f32(q_tol) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((min_amplitude <= 0.0f) || (min_amplitude >= 1.0f) ||
        (q_tol <= 0.0f) || (q_tol >= 1.0f) || (confirm < 4u) || (confirm > 10000u))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_status_t status = dpc_srf_pll_init_f32(&guard->pll, cfg);
    if (status != DPC_OK)
    {
        *guard = empty;
        return status;
    }
    guard->min2 = min_amplitude*min_amplitude;
    guard->q_tol = q_tol;
    guard->confirm = confirm;
    return DPC_OK;
}
dpc_status_t dpc_srf_pll_guard_run_f32(dpc_srf_pll_guard_f32_t *guard,
                                        const dpc_ab_f32_t *ab)
{
    if ((guard == NULL) || (guard->confirm == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((ab == NULL) || (dpc_isfinite_f32(ab->alpha) == 0u) ||
        (dpc_isfinite_f32(ab->beta) == 0u) ||
        (ab->alpha < -2.0f) || (ab->alpha > 2.0f) ||
        (ab->beta < -2.0f) || (ab->beta > 2.0f))
    {
        dpc_srf_pll_guard_reset_f32(guard);
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t mag2 = ab->alpha*ab->alpha + ab->beta*ab->beta;
    if (mag2 < guard->min2)
    {
        guard->count = 0u;
        guard->valid = 0u;
        return DPC_OK;
    }
    (void)dpc_srf_pll_run_f32(&guard->pll, ab);
    if ((guard->pll.d_axis > 0.0f) &&
        (guard->pll.q_error < guard->q_tol) &&
        (guard->pll.q_error > -guard->q_tol))
    {
        if (guard->count < guard->confirm)
        {
            ++guard->count;
        }
        if (guard->count >= guard->confirm)
        {
            guard->valid = 1u;
        }
    }
    else
    {
        guard->count = 0u;
        guard->valid = 0u;
    }
    return DPC_OK;
}
void dpc_srf_pll_guard_reset_f32(dpc_srf_pll_guard_f32_t *guard)
{
    dpc_pi_reset_f32(&guard->pll.loop, 0.0f);
    guard->pll.theta = 0.0f;
    guard->pll.omega = guard->pll.omega_nom;
    guard->pll.q_error = 0.0f;
    guard->pll.d_axis = 0.0f;
    guard->count = 0u;
    guard->valid = 0u;
}
