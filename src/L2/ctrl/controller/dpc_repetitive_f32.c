/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_repetitive_f32.c
 *  @brief 周期误差补偿有限维存储。
 */
#include "L2/ctrl/controller/dpc_repetitive_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

dpc_status_t dpc_repetitive_init_f32(dpc_repetitive_f32_t *control,
                                     const dpc_repetitive_cfg_f32_t *cfg)
{
    if (control == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_repetitive_f32_t empty = {0};
    *control = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->learning) == 0u) ||
        (dpc_isfinite_f32(cfg->leak) == 0u) || (dpc_isfinite_f32(cfg->out_min) == 0u) ||
        (dpc_isfinite_f32(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->window < 2u) || (cfg->window > DPC_REPETITIVE_MAX_POINTS) ||
        (cfg->learning < 0.0f) || (cfg->learning > 1.0f) ||
        (cfg->leak < 0.0f) || (cfg->leak >= 1.0f) ||
        (cfg->out_min < -1000.0f) || (cfg->out_max > 1000.0f) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    control->cfg = *cfg;
    return DPC_OK;
}

dpc_f32_t dpc_repetitive_run_f32(dpc_repetitive_f32_t *control, dpc_f32_t error)
{
    const dpc_f32_t learned = control->cfg.leak * control->memory[control->index] +
                              control->cfg.learning * error;
    const dpc_f32_t limited = dpc_clamp_f32(learned, control->cfg.out_min, control->cfg.out_max);
    control->memory[control->index] = dpc_flush_tiny_f32(limited);
    ++control->index;
    if (control->index == control->cfg.window)
    {
        control->index = 0u;
    }
    return limited;
}

void dpc_repetitive_reset_f32(dpc_repetitive_f32_t *control)
{
    for (uint16_t i = 0u; i < DPC_REPETITIVE_MAX_POINTS; ++i)
    {
        control->memory[i] = 0.0f;
    }
    control->index = 0u;
}
