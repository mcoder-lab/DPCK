/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_smc_f32.c。 */
/** @file dpc_smc_f64.c
 *  @brief 有边界层与限幅反馈的离散滑模面。
 */
#include "L2/ctrl/controller/dpc_smc_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

dpc_status_t dpc_smc_init_f64(dpc_smc_f64_t *smc, const dpc_smc_cfg_f64_t *cfg)
{
    if (smc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_smc_f64_t empty = {0};
    *smc = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->lambda) == 0u) ||
        (dpc_isfinite_f64(cfg->k_linear) == 0u) ||
        (dpc_isfinite_f64(cfg->k_switch) == 0u) ||
        (dpc_isfinite_f64(cfg->phi) == 0u) ||
        (dpc_isfinite_f64(cfg->out_min) == 0u) ||
        (dpc_isfinite_f64(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 0.1) ||
        (cfg->lambda < 0.0) || (cfg->lambda > 100.0) ||
        (cfg->k_linear < 0.0) || (cfg->k_linear > 1000.0) ||
        (cfg->k_switch < 0.0) || (cfg->k_switch > 1000.0) ||
        (cfg->phi < 0.001) || (cfg->phi > 1000.0) ||
        (cfg->out_min < -1.0e6) || (cfg->out_max > 1.0e6) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    smc->ts = cfg->ts;
    smc->lambda = cfg->lambda;
    smc->k_linear = cfg->k_linear;
    smc->k_switch = cfg->k_switch;
    smc->inv_phi = 1.0 / cfg->phi;
    smc->out_min = cfg->out_min;
    smc->out_max = cfg->out_max;
    smc->output = dpc_clamp_f64(0.0, cfg->out_min, cfg->out_max);
    return DPC_OK;
}

dpc_f64_t dpc_smc_run_f64(dpc_smc_f64_t *smc, dpc_f64_t error)
{
    const dpc_f64_t next = dpc_clamp_f64(smc->integ + smc->ts * error, -1000.0, 1000.0);
    const dpc_f64_t surface = error + smc->lambda * next;
    const dpc_f64_t sat = dpc_clamp_f64(surface * smc->inv_phi, -1.0, 1.0);
    const dpc_f64_t raw = smc->k_linear * surface + smc->k_switch * sat;
    const dpc_f64_t limited = dpc_clamp_f64(raw, smc->out_min, smc->out_max);
    if ((smc->frozen == 0u) && (((raw >= smc->out_min) && (raw <= smc->out_max)) ||
        ((raw > smc->out_max) && (error < 0.0)) ||
        ((raw < smc->out_min) && (error > 0.0))))
    {
        smc->integ = dpc_flush_tiny_f64(next);
    }
    smc->output = limited;
    return limited;
}

void dpc_smc_reset_f64(dpc_smc_f64_t *smc, uint16_t frozen)
{
    smc->integ = 0.0;
    smc->output = dpc_clamp_f64(0.0, smc->out_min, smc->out_max);
    smc->frozen = (frozen != 0u) ? 1u : 0u;
}
