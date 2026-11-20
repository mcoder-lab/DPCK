/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ff_f32.c。 */
/** @file dpc_ff_f64.c
 *  @brief 线性前馈核。
 */
#include "L2/ctrl/controller/dpc_ff_f64.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

dpc_status_t dpc_ff_init_f64(dpc_ff_f64_t *ff, const dpc_ff_cfg_f64_t *cfg)
{
    if (ff == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_ff_f64_t empty = {0};
    *ff = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->gain_ref) == 0u) ||
        (dpc_isfinite_f64(cfg->gain_vel) == 0u) ||
        (dpc_isfinite_f64(cfg->gain_acc) == 0u) ||
        (dpc_isfinite_f64(cfg->bias) == 0u) ||
        (dpc_isfinite_f64(cfg->out_min) == 0u) ||
        (dpc_isfinite_f64(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->gain_ref < 0.0) || (cfg->gain_ref > 1000.0) ||
        (cfg->gain_vel < -1000.0) || (cfg->gain_vel > 1000.0) ||
        (cfg->gain_acc < -1000.0) || (cfg->gain_acc > 1000.0) ||
        (cfg->bias < -1.0e6) || (cfg->bias > 1.0e6) ||
        (cfg->out_min < -1.0e6) || (cfg->out_max > 1.0e6) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    ff->cfg = *cfg;
    return DPC_OK;
}

dpc_f64_t dpc_ff_run_f64(const dpc_ff_f64_t *ff, dpc_f64_t reference,
                         dpc_f64_t velocity, dpc_f64_t acceleration)
{
    const dpc_f64_t raw = ff->cfg.gain_ref * reference +
                          ff->cfg.gain_vel * velocity +
                          ff->cfg.gain_acc * acceleration + ff->cfg.bias;
    return dpc_clamp_f64(raw, ff->cfg.out_min, ff->cfg.out_max);
}
