/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_smc_f32.c
 *  @brief 有边界层与限幅反馈的离散滑模面。
 */
#include "L2/ctrl/controller/dpc_smc_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

dpc_status_t dpc_smc_init_f32(dpc_smc_f32_t *smc, const dpc_smc_cfg_f32_t *cfg)
{
    if (smc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_smc_f32_t empty = {0};
    *smc = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->ts) == 0u) ||
        (dpc_isfinite_f32(cfg->lambda) == 0u) ||
        (dpc_isfinite_f32(cfg->k_linear) == 0u) ||
        (dpc_isfinite_f32(cfg->k_switch) == 0u) ||
        (dpc_isfinite_f32(cfg->phi) == 0u) ||
        (dpc_isfinite_f32(cfg->out_min) == 0u) ||
        (dpc_isfinite_f32(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 0.1f) ||
        (cfg->lambda < 0.0f) || (cfg->lambda > 100.0f) ||
        (cfg->k_linear < 0.0f) || (cfg->k_linear > 1000.0f) ||
        (cfg->k_switch < 0.0f) || (cfg->k_switch > 1000.0f) ||
        (cfg->phi < 0.001f) || (cfg->phi > 1000.0f) ||
        (cfg->out_min < -1.0e6f) || (cfg->out_max > 1.0e6f) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    smc->ts = cfg->ts;
    smc->lambda = cfg->lambda;
    smc->k_linear = cfg->k_linear;
    smc->k_switch = cfg->k_switch;
    smc->inv_phi = 1.0f / cfg->phi;
    smc->out_min = cfg->out_min;
    smc->out_max = cfg->out_max;
    smc->output = dpc_clamp_f32(0.0f, cfg->out_min, cfg->out_max);
    return DPC_OK;
}

dpc_f32_t dpc_smc_run_f32(dpc_smc_f32_t *smc, dpc_f32_t error)
{
    const dpc_f32_t next = dpc_clamp_f32(smc->integ + smc->ts * error, -1000.0f, 1000.0f);
    const dpc_f32_t surface = error + smc->lambda * next;
    const dpc_f32_t sat = dpc_clamp_f32(surface * smc->inv_phi, -1.0f, 1.0f);
    const dpc_f32_t raw = smc->k_linear * surface + smc->k_switch * sat;
    const dpc_f32_t limited = dpc_clamp_f32(raw, smc->out_min, smc->out_max);
    if ((smc->frozen == 0u) && (((raw >= smc->out_min) && (raw <= smc->out_max)) ||
        ((raw > smc->out_max) && (error < 0.0f)) ||
        ((raw < smc->out_min) && (error > 0.0f))))
    {
        smc->integ = dpc_flush_tiny_f32(next);
    }
    smc->output = limited;
    return limited;
}

void dpc_smc_reset_f32(dpc_smc_f32_t *smc, uint16_t frozen)
{
    smc->integ = 0.0f;
    smc->output = dpc_clamp_f32(0.0f, smc->out_min, smc->out_max);
    smc->frozen = (frozen != 0u) ? 1u : 0u;
}
