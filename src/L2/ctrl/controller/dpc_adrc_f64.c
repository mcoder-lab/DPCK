/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_adrc_f32.c。 */
/** @file dpc_adrc_f64.c
 *  @brief 线性一阶 LESO：z1' = z2+b0*u+2w(y-z1)，z2'=w²(y-z1)。
 */
#include "L2/ctrl/controller/dpc_adrc_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

dpc_status_t dpc_adrc_init_f64(dpc_adrc_f64_t *adrc, const dpc_adrc_cfg_f64_t *cfg)
{
    if (adrc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_adrc_f64_t empty = {0};
    *adrc = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->b0) == 0u) || (dpc_isfinite_f64(cfg->omega) == 0u) ||
        (dpc_isfinite_f64(cfg->kp) == 0u) ||
        (dpc_isfinite_f64(cfg->out_min) == 0u) || (dpc_isfinite_f64(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 0.1) ||
        (cfg->b0 < 0.001) || (cfg->b0 > 1000.0) ||
        (cfg->omega < 0.01) || (cfg->omega > 1000.0) ||
        (cfg->kp < 0.0) || (cfg->kp > 1000.0) ||
        (cfg->omega * cfg->ts > 0.2) || (cfg->kp * cfg->ts > 0.5) ||
        (cfg->out_min < -1.0e6) || (cfg->out_max > 1.0e6) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    adrc->ts = cfg->ts;
    adrc->b0 = cfg->b0;
    adrc->inv_b0 = 1.0 / cfg->b0;
    adrc->beta1 = 2.0 * cfg->omega;
    adrc->beta2 = cfg->omega * cfg->omega;
    adrc->kp = cfg->kp;
    adrc->out_min = cfg->out_min;
    adrc->out_max = cfg->out_max;
    adrc->output = dpc_clamp_f64(0.0, cfg->out_min, cfg->out_max);
    return DPC_OK;
}

void dpc_adrc_reset_f64(dpc_adrc_f64_t *adrc, dpc_f64_t measurement, dpc_f64_t applied)
{
    adrc->z1 = measurement;
    adrc->z2 = 0.0;
    adrc->applied = dpc_clamp_f64(applied, adrc->out_min, adrc->out_max);
    adrc->output = adrc->applied;
}

dpc_f64_t dpc_adrc_run_f64(dpc_adrc_f64_t *adrc, dpc_f64_t reference,
                           dpc_f64_t measurement)
{
    const dpc_f64_t residual = measurement - adrc->z1;
    adrc->z1 = dpc_flush_tiny_f64(adrc->z1 + adrc->ts *
                                  (adrc->z2 + adrc->b0 * adrc->applied + adrc->beta1 * residual));
    adrc->z2 = dpc_flush_tiny_f64(adrc->z2 + adrc->ts * adrc->beta2 * residual);
    const dpc_f64_t unconstrained = (adrc->kp * (reference - adrc->z1) - adrc->z2) * adrc->inv_b0;
    adrc->output = dpc_clamp_f64(unconstrained, adrc->out_min, adrc->out_max);
    return adrc->output;
}

void dpc_adrc_track_f64(dpc_adrc_f64_t *adrc, dpc_f64_t applied)
{
    adrc->applied = dpc_clamp_f64(applied, adrc->out_min, adrc->out_max);
}
