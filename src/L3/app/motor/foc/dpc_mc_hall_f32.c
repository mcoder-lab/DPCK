/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_hall_f32.c
 *  @brief 三路 120° 霍尔有感 PMSM FOC 电流与速度双环实现。
 *  @details
 *    双速率架构（快慢环须串行调度，共享 hall.omega 与 iq_ref）：
 *      - 慢环（speed.ts）：读取霍尔估算电角速度换算机械角速度 -> 1.5x 超速保护 ->
 *        一阶低通平滑（抑制 60° 扇区离散测速跳变）-> 速度 PI 输出 iq_ref；
 *      - 快环（hall.ts）：霍尔扇区沿解码与扇区内角度线性外推 -> 共享 d/q 电流环与 SVPWM。
 */
#include "L3/app/motor/foc/dpc_mc_hall_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

/* ============================================================================
 * 1. 初始化、状态复位与慢环速度控制
 * ============================================================================ */

dpc_status_t dpc_mc_hall_init_f32(dpc_mc_hall_f32_t *motor, const dpc_mc_hall_cfg_f32_t *cfg)
{
    if (motor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_mc_hall_f32_t empty = {0};
    *motor                               = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_isfinite_f32(cfg->speed_limit) || !dpc_isfinite_f32(cfg->current_trip) ||
        !dpc_isfinite_f32(cfg->bus_min) || !dpc_isfinite_f32(cfg->bus_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->speed_limit <= 0.0f) || (cfg->speed_limit > 10000.0f) || (cfg->current_trip <= 0.0f) ||
        (cfg->current_trip > 1.0e6f) || (cfg->bus_min < 1.0e-3f) || (cfg->bus_max <= cfg->bus_min) ||
        (cfg->bus_max > 1.0e6f) || (cfg->speed.ts < cfg->hall.ts) || (cfg->speed.kp > 1.0e6f) ||
        (cfg->speed.ki > 1.0e6f) || (cfg->speed.out_min >= 0.0f) || (cfg->speed.out_max <= 0.0f) ||
        (cfg->speed.out_min < -cfg->current_trip) || (cfg->speed.out_max > cfg->current_trip) ||
        (dpc_pi_init_f32(&motor->speed, &cfg->speed) != DPC_OK) ||
        (dpc_hall_init_f32(&motor->hall, &cfg->hall) != DPC_OK) ||
        (dpc_foc_current_init_f32(&motor->current, &cfg->current) != DPC_OK))
    {
        *motor = empty;
        return DPC_ERR_RANGE;
    }
    motor->speed_limit  = cfg->speed_limit;
    motor->current_trip = cfg->current_trip;
    motor->bus_min      = cfg->bus_min;
    motor->bus_max      = cfg->bus_max;
    motor->ready        = 1u;
    return DPC_OK;
}

static void dpc_priv_hall_motor_reset(dpc_mc_hall_f32_t *motor)
{
    dpc_pi_reset_f32(&motor->speed, 0.0f);
    dpc_pi_reset_f32(&motor->current.d, 0.0f);
    dpc_pi_reset_f32(&motor->current.q, 0.0f);
    (void)dpc_hall_reset_f32(&motor->hall);
    motor->speed_filt = 0.0f;
    motor->iq_ref     = 0.0f;
}

void dpc_mc_hall_slow_step_f32(dpc_mc_hall_f32_t *motor, dpc_f32_t omega_m_ref)
{
    if ((motor == NULL) || (motor->ready == 0u) || (motor->armed == 0u) || (motor->fault.active != 0u))
    {
        return;
    }
    if (!dpc_isfinite_f32(omega_m_ref))
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
        return;
    }
    const dpc_f32_t mech = motor->hall.omega / (dpc_f32_t)motor->hall.cfg.pole_pairs;
    /* 机械超速保护（1.5x speed_limit）与一阶低通平滑（抑制 60° 霍尔离散测速阶跃）。 */
    if ((mech > 1.5f * motor->speed_limit) || (mech < -1.5f * motor->speed_limit))
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_OVERSPEED);
        return;
    }
    motor->speed_filt += 0.25f * (mech - motor->speed_filt);
    const dpc_f32_t reference = dpc_clamp_f32(omega_m_ref, -motor->speed_limit, motor->speed_limit);
    motor->iq_ref             = dpc_pi_run_f32(&motor->speed, reference - motor->speed_filt);
}

static uint32_t dpc_priv_hall_motor_sample(const dpc_mc_hall_f32_t *motor, const dpc_mc_hall_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || !dpc_isfinite_f32(in->bus) || !dpc_isfinite_f32(in->currents.a) ||
        !dpc_isfinite_f32(in->currents.b) || !dpc_isfinite_f32(in->currents.c))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->bus < motor->bus_min) || (in->bus > motor->bus_max))
    {
        return DPC_FAULT_BUS;
    }
    const dpc_f32_t trip = motor->current_trip;
    if ((in->currents.a >= trip) || (in->currents.a <= -trip) || (in->currents.b >= trip) ||
        (in->currents.b <= -trip) || (in->currents.c >= trip) || (in->currents.c <= -trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    return 0u;
}

void dpc_mc_hall_fast_step_f32(dpc_mc_hall_f32_t *motor, const dpc_mc_hall_in_f32_t *in, dpc_mc_hall_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_mc_hall_out_f32_t off = {0};
    *out                                   = off;
    if ((motor == NULL) || (motor->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        /* 输入缺失或使能非法时保持 armed=1，要求显式观测到 enable==0 后方可清故障。 */
        motor->armed = 1u;
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
        dpc_priv_hall_motor_reset(motor);
    }
    else if (in->enable == 0u)
    {
        dpc_priv_hall_motor_reset(motor);
        motor->armed = 0u;
    }
    else
    {
        motor->armed = 1u;
        dpc_fault_set(&motor->fault, dpc_priv_hall_motor_sample(motor, in));
        if (motor->fault.active == 0u && dpc_hall_run_f32(&motor->hall, in->hall_code) != DPC_OK)
        {
            dpc_fault_set(&motor->fault, DPC_FAULT_ENCODER);
        }
        if (motor->fault.active == 0u)
        {
            const dpc_foc_current_in_f32_t sample = {
                in->currents, {0.0f, motor->iq_ref}, dpc_hall_angle_f32(&motor->hall), motor->hall.omega,
                in->bus,      1.0f / in->bus};
            dpc_foc_current_run_f32(&motor->current, &sample, &out->control);
            if (dpc_isfinite_f32(out->control.duty.a) && dpc_isfinite_f32(out->control.duty.b) &&
                dpc_isfinite_f32(out->control.duty.c))
            {
                out->pwm_enable = 1u;
            }
            else
            {
                *out = off;
                dpc_fault_set(&motor->fault, DPC_FAULT_NUMERIC);
            }
        }
    }
    out->faults = motor->fault.active;
}

dpc_status_t dpc_mc_hall_clear_f32(dpc_mc_hall_f32_t *motor)
{
    if (motor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((motor->ready == 0u) || (motor->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_hall_motor_reset(motor);
    dpc_fault_clear(&motor->fault, UINT32_MAX);
    return DPC_OK;
}
