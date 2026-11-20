/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_ff_f32.c
 *  @brief 线性前馈核。
 */
#include "L2/ctrl/controller/dpc_ff_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

dpc_status_t dpc_ff_init_f32(dpc_ff_f32_t *ff, const dpc_ff_cfg_f32_t *cfg)
{
    if (ff == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_ff_f32_t empty = {0};
    *ff = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->gain_ref) == 0u) ||
        (dpc_isfinite_f32(cfg->gain_vel) == 0u) ||
        (dpc_isfinite_f32(cfg->gain_acc) == 0u) ||
        (dpc_isfinite_f32(cfg->bias) == 0u) ||
        (dpc_isfinite_f32(cfg->out_min) == 0u) ||
        (dpc_isfinite_f32(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->gain_ref < 0.0f) || (cfg->gain_ref > 1000.0f) ||
        (cfg->gain_vel < -1000.0f) || (cfg->gain_vel > 1000.0f) ||
        (cfg->gain_acc < -1000.0f) || (cfg->gain_acc > 1000.0f) ||
        (cfg->bias < -1.0e6f) || (cfg->bias > 1.0e6f) ||
        (cfg->out_min < -1.0e6f) || (cfg->out_max > 1.0e6f) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    ff->cfg = *cfg;
    return DPC_OK;
}

dpc_f32_t dpc_ff_run_f32(const dpc_ff_f32_t *ff, dpc_f32_t reference,
                         dpc_f32_t velocity, dpc_f32_t acceleration)
{
    const dpc_f32_t raw = ff->cfg.gain_ref * reference +
                          ff->cfg.gain_vel * velocity +
                          ff->cfg.gain_acc * acceleration + ff->cfg.bias;
    return dpc_clamp_f32(raw, ff->cfg.out_min, ff->cfg.out_max);
}
