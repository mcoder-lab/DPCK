/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_scurve_f32.c。 */
/** @file dpc_scurve_f64.c
 *  @brief 有限幅速度、加速度、jerk 跟踪曲线。
 */
#include "L2/ctrl/ref/dpc_scurve_f64.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

dpc_status_t dpc_scurve_init_f64(dpc_scurve_f64_t *curve, const dpc_scurve_cfg_f64_t *cfg)
{
    if (curve == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_scurve_f64_t empty = {0};
    *curve = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->v_max) == 0u) ||
        (dpc_isfinite_f64(cfg->a_max) == 0u) ||
        (dpc_isfinite_f64(cfg->jerk_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 0.1) ||
        (cfg->v_max < 0.001) || (cfg->v_max > 1000.0) ||
        (cfg->a_max < 0.001) || (cfg->a_max > 1000.0) ||
        (cfg->jerk_max < 0.001) || (cfg->jerk_max > 1000.0))
    {
        return DPC_ERR_RANGE;
    }
    curve->ts = cfg->ts;
    curve->inv_ts = 1.0 / cfg->ts;
    curve->v_max = cfg->v_max;
    curve->a_max = cfg->a_max;
    curve->delta_a = cfg->jerk_max * cfg->ts;
    return DPC_OK;
}

void dpc_scurve_reset_f64(dpc_scurve_f64_t *curve, dpc_f64_t position)
{
    curve->position = position;
    curve->velocity = 0.0;
    curve->accel = 0.0;
}

dpc_f64_t dpc_scurve_run_f64(dpc_scurve_f64_t *curve, dpc_f64_t target)
{
    const dpc_f64_t error = target - curve->position;
    const dpc_f64_t wanted_velocity = dpc_clamp_f64(error * curve->inv_ts,
                                                     -curve->v_max, curve->v_max);
    const dpc_f64_t wanted_accel = dpc_clamp_f64((wanted_velocity - curve->velocity) *
                                                 curve->inv_ts, -curve->a_max, curve->a_max);
    const dpc_f64_t accel_change = dpc_clamp_f64(wanted_accel - curve->accel,
                                                 -curve->delta_a, curve->delta_a);
    curve->accel = dpc_clamp_f64(curve->accel + accel_change, -curve->a_max, curve->a_max);
    curve->velocity = dpc_clamp_f64(curve->velocity + curve->ts * curve->accel,
                                    -curve->v_max, curve->v_max);
    const dpc_f64_t next = curve->position + curve->ts * curve->velocity;
    if (((error >= 0.0) && (next >= target)) || ((error < 0.0) && (next <= target)))
    {
        curve->position = target;
        curve->velocity = 0.0;
        curve->accel = 0.0;
    }
    else
    {
        curve->position = next;
    }
    return curve->position;
}
