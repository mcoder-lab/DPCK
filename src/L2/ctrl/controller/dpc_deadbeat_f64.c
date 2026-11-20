/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_deadbeat_f32.c。 */
/** @file dpc_deadbeat_f64.c
 *  @brief 预计算一阶对象输入倒数。
 */
#include "L2/ctrl/controller/dpc_deadbeat_f64.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

dpc_status_t dpc_deadbeat_init_f64(dpc_deadbeat_f64_t *ctrl,
                                   const dpc_deadbeat_cfg_f64_t *cfg)
{
    if (ctrl == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_deadbeat_f64_t empty = {0};
    *ctrl = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->a) == 0u) ||
        (dpc_isfinite_f64(cfg->b) == 0u) ||
        (dpc_isfinite_f64(cfg->out_min) == 0u) || (dpc_isfinite_f64(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f64_t abs_b = (cfg->b >= 0.0) ? cfg->b : -cfg->b;
    if ((cfg->a < -1.0) || (cfg->a > 1.0) ||
        (abs_b < 0.001) || (abs_b > 1000.0) ||
        (cfg->out_min < -1.0e6) || (cfg->out_max > 1.0e6) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    ctrl->a = cfg->a;
    ctrl->inv_b = 1.0 / cfg->b;
    ctrl->out_min = cfg->out_min;
    ctrl->out_max = cfg->out_max;
    ctrl->last = dpc_clamp_f64(0.0, cfg->out_min, cfg->out_max);
    return DPC_OK;
}

dpc_f64_t dpc_deadbeat_run_f64(dpc_deadbeat_f64_t *ctrl, dpc_f64_t goal,
                               dpc_f64_t measurement)
{
    ctrl->last = dpc_clamp_f64((goal - ctrl->a * measurement) * ctrl->inv_b,
                                ctrl->out_min, ctrl->out_max);
    return ctrl->last;
}
