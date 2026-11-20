/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_sogi_pll_f32.c
 *  @brief SOGI 两状态双线性变换系数预计算。
 */
#include "L2/ctrl/observer/dpc_sogi_pll_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_sogi_pll_init_f32(dpc_sogi_pll_f32_t *sogi, const dpc_sogi_pll_cfg_f32_t *cfg)
{
    if (sogi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sogi_pll_f32_t empty = {0};
    *sogi                          = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->k) || !dpc_isfinite_f32(cfg->input_scale))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->k <= 0.0f) || (cfg->k > 3.0f) || (cfg->input_scale <= 0.0f) || (cfg->input_scale > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_status_t status = dpc_srf_pll_init_f32(&sogi->pll, &cfg->srf);
    if (status != DPC_OK)
    {
        return status;
    }
    const dpc_f32_t cycle = cfg->srf.ts * cfg->srf.omega_nom;
    if (cycle > 0.5f)
    {
        *sogi = empty;
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t q   = cycle * 0.5f;
    const dpc_f32_t g   = cfg->k * q;
    const dpc_f32_t q2  = q * q;
    const dpc_f32_t inv = 1.0f / (1.0f + g + q2);
    sogi->aa            = (1.0f - g - q2) * inv;
    sogi->ab            = -2.0f * q * inv;
    sogi->ba            = 2.0f * q * inv;
    sogi->bb            = (1.0f + g - q2) * inv;
    sogi->au            = g * inv;
    sogi->bu            = g * q * inv;
    sogi->scale         = cfg->input_scale;
    return DPC_OK;
}
void dpc_sogi_pll_reset_f32(dpc_sogi_pll_f32_t *sogi)
{
    dpc_pi_reset_f32(&sogi->pll.loop, 0.0f);
    sogi->pll.theta = 0.0f;
    sogi->pll.omega = sogi->pll.omega_nom;
    sogi->pll.q_error = 0.0f;
    sogi->pll.d_axis = 0.0f;
    sogi->previous = 0.0f;
    sogi->quadrature.alpha = 0.0f;
    sogi->quadrature.beta = 0.0f;
}
dpc_status_t dpc_sogi_pll_run_checked_f32(dpc_sogi_pll_f32_t *sogi,
                                           dpc_f32_t sample, dpc_f32_t *theta)
{
    if (theta == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *theta = 0.0f;
    if ((sogi == NULL) || (sogi->scale <= 0.0f))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f32_t value = sample*sogi->scale;
    if ((dpc_isfinite_f32(value) == 0u) || (value > 2.0f) || (value < -2.0f))
    {
        dpc_sogi_pll_reset_f32(sogi);
        return DPC_ERR_RANGE;
    }
    *theta = dpc_sogi_pll_run_f32(sogi, sample);
    return DPC_OK;
}
