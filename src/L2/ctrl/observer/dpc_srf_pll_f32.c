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
