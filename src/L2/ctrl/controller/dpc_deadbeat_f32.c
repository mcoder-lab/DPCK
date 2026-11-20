/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_deadbeat_f32.c
 *  @brief 预计算一阶对象输入倒数。
 */
#include "L2/ctrl/controller/dpc_deadbeat_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

dpc_status_t dpc_deadbeat_init_f32(dpc_deadbeat_f32_t *ctrl,
                                   const dpc_deadbeat_cfg_f32_t *cfg)
{
    if (ctrl == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_deadbeat_f32_t empty = {0};
    *ctrl = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->a) == 0u) ||
        (dpc_isfinite_f32(cfg->b) == 0u) ||
        (dpc_isfinite_f32(cfg->out_min) == 0u) || (dpc_isfinite_f32(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t abs_b = (cfg->b >= 0.0f) ? cfg->b : -cfg->b;
    if ((cfg->a < -1.0f) || (cfg->a > 1.0f) ||
        (abs_b < 0.001f) || (abs_b > 1000.0f) ||
        (cfg->out_min < -1.0e6f) || (cfg->out_max > 1.0e6f) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    ctrl->a = cfg->a;
    ctrl->inv_b = 1.0f / cfg->b;
    ctrl->out_min = cfg->out_min;
    ctrl->out_max = cfg->out_max;
    ctrl->last = dpc_clamp_f32(0.0f, cfg->out_min, cfg->out_max);
    return DPC_OK;
}

dpc_f32_t dpc_deadbeat_run_f32(dpc_deadbeat_f32_t *ctrl, dpc_f32_t goal,
                               dpc_f32_t measurement)
{
    ctrl->last = dpc_clamp_f32((goal - ctrl->a * measurement) * ctrl->inv_b,
                                ctrl->out_min, ctrl->out_max);
    return ctrl->last;
}
