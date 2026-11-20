/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_repetitive_f32.c。 */
/** @file dpc_repetitive_f64.c
 *  @brief 周期误差补偿有限维存储。
 */
#include "L2/ctrl/controller/dpc_repetitive_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

dpc_status_t dpc_repetitive_init_f64(dpc_repetitive_f64_t *control,
                                     const dpc_repetitive_cfg_f64_t *cfg)
{
    if (control == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_repetitive_f64_t empty = {0};
    *control = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->learning) == 0u) ||
        (dpc_isfinite_f64(cfg->leak) == 0u) || (dpc_isfinite_f64(cfg->out_min) == 0u) ||
        (dpc_isfinite_f64(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->window < 2u) || (cfg->window > DPC_REPETITIVE_MAX_POINTS) ||
        (cfg->learning < 0.0) || (cfg->learning > 1.0) ||
        (cfg->leak < 0.0) || (cfg->leak >= 1.0) ||
        (cfg->out_min < -1000.0) || (cfg->out_max > 1000.0) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    control->cfg = *cfg;
    return DPC_OK;
}

dpc_f64_t dpc_repetitive_run_f64(dpc_repetitive_f64_t *control, dpc_f64_t error)
{
    const dpc_f64_t learned = control->cfg.leak * control->memory[control->index] +
                              control->cfg.learning * error;
    const dpc_f64_t limited = dpc_clamp_f64(learned, control->cfg.out_min, control->cfg.out_max);
    control->memory[control->index] = dpc_flush_tiny_f64(limited);
    ++control->index;
    if (control->index == control->cfg.window)
    {
        control->index = 0u;
    }
    return limited;
}

void dpc_repetitive_reset_f64(dpc_repetitive_f64_t *control)
{
    for (uint16_t i = 0u; i < DPC_REPETITIVE_MAX_POINTS; ++i)
    {
        control->memory[i] = 0.0;
    }
    control->index = 0u;
}
