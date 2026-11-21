/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pid_f32.c
 *  @brief 2DOF PID 的启动、微分及无扰跟踪。
 */
#include "L2/ctrl/controller/dpc_pid_f32.h"
#include "L0/core/dpc_assert.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

dpc_status_t dpc_pid_init_f32(dpc_pid_f32_t *pid, const dpc_pid_cfg_f32_t *cfg)
{
    if (pid == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_pid_f32_t empty = {0};
    *pid = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->kp) == 0u) ||
        (dpc_isfinite_f32(cfg->ki) == 0u) || (dpc_isfinite_f32(cfg->kd) == 0u) ||
        (dpc_isfinite_f32(cfg->beta) == 0u) || (dpc_isfinite_f32(cfg->ts) == 0u) ||
        (dpc_isfinite_f32(cfg->tau_d) == 0u) ||
        (dpc_isfinite_f32(cfg->out_min) == 0u) || (dpc_isfinite_f32(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->kp < 0.0f) || (cfg->kp > 1.0e6f) ||
        (cfg->ki < 0.0f) || (cfg->ki > 1.0e6f) ||
        (cfg->kd < 0.0f) || (cfg->kd > 1.0e6f) ||
        (cfg->beta < 0.0f) || (cfg->beta > 1.0f) ||
        (cfg->ts < 1.0e-6f) || (cfg->ts > 1.0f) ||
        (cfg->tau_d < 1.0e-6f) || (cfg->tau_d > 10.0f) ||
        (cfg->out_min >= cfg->out_max) ||
        (cfg->out_min < -1.0e6f) || (cfg->out_max > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t inv = 1.0f / (cfg->tau_d + cfg->ts);
    pid->kp = cfg->kp;
    pid->beta = cfg->beta;
    pid->ki_ts = cfg->ki * cfg->ts;
    pid->derivative_a = cfg->tau_d * inv;
    pid->derivative_b = cfg->kd * inv;
    pid->out_min = cfg->out_min;
    pid->out_max = cfg->out_max;
    pid->output = dpc_clamp_f32(0.0f, pid->out_min, pid->out_max);
    return DPC_OK;
}

dpc_status_t dpc_pid_update_cfg_f32(dpc_pid_f32_t *pid, const dpc_pid_cfg_f32_t *cfg)
{
    if (pid == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_pid_f32_t checked;
    const dpc_status_t status = dpc_pid_init_f32(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    pid->kp           = checked.kp;
    pid->beta         = checked.beta;
    pid->ki_ts        = checked.ki_ts;
    pid->derivative_a = checked.derivative_a;
    pid->derivative_b = checked.derivative_b;
    pid->out_min      = checked.out_min;
    pid->out_max      = checked.out_max;
    pid->integral     = dpc_clamp_f32(pid->integral, pid->out_min, pid->out_max);
    pid->output       = dpc_clamp_f32(pid->output, pid->out_min, pid->out_max);
    return DPC_OK;
}

dpc_f32_t dpc_pid_run_f32(dpc_pid_f32_t *pid, dpc_f32_t reference, dpc_f32_t measurement)
{
    DPC_ASSERT(pid != NULL);
    const dpc_f32_t err = reference - measurement;
    const dpc_f32_t p = pid->kp * (pid->beta * reference - measurement);
    const dpc_f32_t derivative = pid->derivative_a * pid->derivative -
                                 pid->derivative_b * (measurement - pid->previous);
    const dpc_f32_t delta = ((pid->frozen != 0u) || (pid->track_pending != 0u)) ?
                             0.0f : pid->ki_ts * err;
    pid->track_pending = 0u;
    const dpc_f32_t candidate = pid->integral + delta;
    const dpc_f32_t raw = p + candidate + derivative;
    const dpc_f32_t output = dpc_clamp_f32(raw, pid->out_min, pid->out_max);
    if ((pid->frozen == 0u) && (((raw >= pid->out_min) && (raw <= pid->out_max)) ||
        ((raw > pid->out_max) && (err < 0.0f)) ||
        ((raw < pid->out_min) && (err > 0.0f))))
    {
        pid->integral = dpc_flush_tiny_f32(candidate);
    }
    pid->derivative = dpc_flush_tiny_f32(derivative);
    pid->previous = measurement;
    pid->output = output;
    return output;
}

void dpc_pid_track_f32(dpc_pid_f32_t *pid, dpc_f32_t reference, dpc_f32_t measurement,
                       dpc_f32_t applied)
{
    const dpc_f32_t actual = dpc_clamp_f32(applied, pid->out_min, pid->out_max);
    const dpc_f32_t p = pid->kp * (pid->beta * reference - measurement);
    pid->integral = actual - p;
    pid->derivative = 0.0f;
    pid->previous = measurement;
    pid->output = actual;
    pid->track_pending = 1u;
}

void dpc_pid_freeze_f32(dpc_pid_f32_t *pid, uint16_t frozen)
{
    pid->frozen = (frozen != 0u) ? 1u : 0u;
}
