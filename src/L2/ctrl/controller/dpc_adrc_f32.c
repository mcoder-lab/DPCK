/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_adrc_f32.c
 *  @brief 线性一阶 LESO：z1' = z2+b0*u+2w(y-z1)，z2'=w²(y-z1)。
 */
#include "L2/ctrl/controller/dpc_adrc_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

dpc_status_t dpc_adrc_init_f32(dpc_adrc_f32_t *adrc, const dpc_adrc_cfg_f32_t *cfg)
{
    if (adrc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_adrc_f32_t empty = {0};
    *adrc = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->ts) == 0u) ||
        (dpc_isfinite_f32(cfg->b0) == 0u) || (dpc_isfinite_f32(cfg->omega) == 0u) ||
        (dpc_isfinite_f32(cfg->kp) == 0u) ||
        (dpc_isfinite_f32(cfg->out_min) == 0u) || (dpc_isfinite_f32(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 0.1f) ||
        (cfg->b0 < 0.001f) || (cfg->b0 > 1000.0f) ||
        (cfg->omega < 0.01f) || (cfg->omega > 1000.0f) ||
        (cfg->kp < 0.0f) || (cfg->kp > 1000.0f) ||
        (cfg->omega * cfg->ts > 0.2f) || (cfg->kp * cfg->ts > 0.5f) ||
        (cfg->out_min < -1.0e6f) || (cfg->out_max > 1.0e6f) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    adrc->ts = cfg->ts;
    adrc->b0 = cfg->b0;
    adrc->inv_b0 = 1.0f / cfg->b0;
    adrc->beta1 = 2.0f * cfg->omega;
    adrc->beta2 = cfg->omega * cfg->omega;
    adrc->kp = cfg->kp;
    adrc->out_min = cfg->out_min;
    adrc->out_max = cfg->out_max;
    adrc->output = dpc_clamp_f32(0.0f, cfg->out_min, cfg->out_max);
    return DPC_OK;
}

void dpc_adrc_reset_f32(dpc_adrc_f32_t *adrc, dpc_f32_t measurement, dpc_f32_t applied)
{
    adrc->z1 = measurement;
    adrc->z2 = 0.0f;
    adrc->applied = dpc_clamp_f32(applied, adrc->out_min, adrc->out_max);
    adrc->output = adrc->applied;
}

dpc_f32_t dpc_adrc_run_f32(dpc_adrc_f32_t *adrc, dpc_f32_t reference,
                           dpc_f32_t measurement)
{
    const dpc_f32_t residual = measurement - adrc->z1;
    adrc->z1 = dpc_flush_tiny_f32(adrc->z1 + adrc->ts *
                                  (adrc->z2 + adrc->b0 * adrc->applied + adrc->beta1 * residual));
    adrc->z2 = dpc_flush_tiny_f32(adrc->z2 + adrc->ts * adrc->beta2 * residual);
    const dpc_f32_t unconstrained = (adrc->kp * (reference - adrc->z1) - adrc->z2) * adrc->inv_b0;
    adrc->output = dpc_clamp_f32(unconstrained, adrc->out_min, adrc->out_max);
    return adrc->output;
}

void dpc_adrc_track_f32(dpc_adrc_f32_t *adrc, dpc_f32_t applied)
{
    adrc->applied = dpc_clamp_f32(applied, adrc->out_min, adrc->out_max);
}
