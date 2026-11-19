/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_smo_f32.c
 *  @brief PMSM 正向滑模无感 FOC 启动和安全状态机。
 */
#include "L3/app/motor/foc/dpc_mc_smo_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

static uint16_t dpc_priv_smo_motor_limits(const dpc_mc_smo_cfg_f32_t *cfg)
{
    return (uint16_t)(dpc_isfinite_f32(cfg->current_trip) && dpc_isfinite_f32(cfg->bus_min) &&
                      dpc_isfinite_f32(cfg->bus_max) && dpc_isfinite_f32(cfg->align_current) &&
                      dpc_isfinite_f32(cfg->if_current) && dpc_isfinite_f32(cfg->if_accel) &&
                      dpc_isfinite_f32(cfg->if_omega_max) && dpc_isfinite_f32(cfg->speed_limit) &&
                      dpc_isfinite_f32(cfg->transfer_angle) && dpc_isfinite_f32(cfg->transfer_speed) &&
                      (cfg->current_trip > 0.0f) && (cfg->current_trip <= 1.0e6f) && (cfg->bus_min >= 1.0e-3f) &&
                      (cfg->bus_max > cfg->bus_min) && (cfg->bus_max <= 1.0e6f) && (cfg->align_current > 0.0f) &&
                      (cfg->align_current <= cfg->current_trip) && (cfg->if_current > 0.0f) &&
                      (cfg->if_current <= cfg->current_trip) && (cfg->if_accel > 0.0f) && (cfg->if_accel <= 10000.0f) &&
                      (cfg->if_omega_max > 0.0f) && (cfg->if_omega_max <= 1000.0f) && (cfg->speed_limit > 0.0f) &&
                      (cfg->speed_limit <= 1000.0f) && (cfg->transfer_angle > 0.0f) && (cfg->transfer_angle <= 1.0f) &&
                      (cfg->transfer_speed > 0.0f) && (cfg->transfer_speed <= 1000.0f) && (cfg->pole_pairs >= 1u) &&
                      (cfg->pole_pairs <= 128u) && (cfg->align_ticks >= 100u) && (cfg->align_ticks <= 20000u) &&
                      (cfg->transfer_ticks >= 10u) && (cfg->transfer_ticks <= 10000u) &&
                      (cfg->if_timeout > cfg->transfer_ticks) && (cfg->if_timeout <= 1000000u));
}

dpc_status_t dpc_mc_smo_init_f32(dpc_mc_smo_f32_t *motor, const dpc_mc_smo_cfg_f32_t *cfg)
{
    if (motor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_mc_smo_f32_t empty = {0};
    *motor                              = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_priv_smo_motor_limits(cfg))
    {
        return DPC_ERR_RANGE;
    }
    if ((cfg->speed.ts < cfg->observer.pll.ts) || (cfg->current.d.ts < cfg->observer.pll.ts) ||
        (cfg->current.d.ts > cfg->observer.pll.ts) || (cfg->current.q.ts < cfg->observer.pll.ts) ||
        (cfg->current.q.ts > cfg->observer.pll.ts) || (cfg->speed.out_min >= 0.0f) || (cfg->speed.out_max <= 0.0f) ||
        (cfg->speed.out_min < -cfg->current_trip) || (cfg->speed.out_max > cfg->current_trip) ||
        (dpc_smo_init_f32(&motor->observer, &cfg->observer) != DPC_OK) ||
        (dpc_pi_init_f32(&motor->speed, &cfg->speed) != DPC_OK) ||
        (dpc_foc_current_init_f32(&motor->current, &cfg->current) != DPC_OK))
    {
        *motor = empty;
        return DPC_ERR_RANGE;
    }
    motor->current_trip   = cfg->current_trip;
    motor->bus_min        = cfg->bus_min;
    motor->bus_max        = cfg->bus_max;
    motor->align_current  = cfg->align_current;
    motor->if_current     = cfg->if_current;
    motor->if_accel_step  = cfg->if_accel * cfg->observer.pll.ts;
    motor->if_omega_max   = cfg->if_omega_max;
    motor->speed_limit    = cfg->speed_limit;
    motor->transfer_angle = cfg->transfer_angle;
    motor->transfer_speed = cfg->transfer_speed;
    motor->ts             = cfg->observer.pll.ts;
    motor->pole_pairs     = cfg->pole_pairs;
    motor->align_ticks    = cfg->align_ticks;
    motor->transfer_ticks = cfg->transfer_ticks;
    motor->if_timeout     = cfg->if_timeout;
    motor->ready          = 1u;
    return DPC_OK;
}

static void dpc_priv_mc_smo_reset(dpc_mc_smo_f32_t *motor)
{
    dpc_pi_reset_f32(&motor->current.d, 0.0f);
    dpc_pi_reset_f32(&motor->current.q, 0.0f);
    dpc_pi_reset_f32(&motor->speed, 0.0f);
    dpc_pi_reset_f32(&motor->observer.pll.loop, 0.0f);
    motor->observer.i_model     = (dpc_ab_f32_t){0.0f, 0.0f};
    motor->observer.emf         = (dpc_ab_f32_t){0.0f, 0.0f};
    motor->observer.pll.theta   = 0.0f;
    motor->observer.pll.omega   = motor->observer.pll.omega_nom;
    motor->observer.pll.q_error = 0.0f;
    motor->observer.theta       = 0.0f;
    motor->observer.stable      = 0u;
    motor->observer.unlock      = 0u;
    motor->observer.valid       = 0u;
    motor->theta_if             = 0.0f;
    motor->omega_if             = 0.0f;
    motor->iq_ref               = 0.0f;
    motor->counter              = 0u;
    motor->transfer             = 0u;
    motor->state                = DPC_MC_SMO_STOP;
}

void dpc_mc_smo_slow_step_f32(dpc_mc_smo_f32_t *motor, dpc_f32_t omega_m_ref)
{
    if ((motor == NULL) || (motor->ready == 0u) || (motor->state != DPC_MC_SMO_CLOSED) || (motor->fault.active != 0u))
    {
        return;
    }
    if (!dpc_isfinite_f32(omega_m_ref) || (omega_m_ref < 0.0f))
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
        return;
    }
    const dpc_f32_t omega_mech = motor->observer.pll.omega / (dpc_f32_t)motor->pole_pairs;
    const dpc_f32_t ref        = dpc_clamp_f32(omega_m_ref, 0.0f, motor->speed_limit);
    motor->iq_ref              = dpc_pi_run_f32(&motor->speed, ref - omega_mech);
}

static uint32_t dpc_priv_mc_smo_sample(const dpc_mc_smo_f32_t *motor, const dpc_mc_smo_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || !dpc_isfinite_f32(in->bus) || !dpc_isfinite_f32(in->currents.a) ||
        !dpc_isfinite_f32(in->currents.b) || !dpc_isfinite_f32(in->currents.c) ||
        !dpc_isfinite_f32(in->applied_vab.alpha) || !dpc_isfinite_f32(in->applied_vab.beta))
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
    if ((in->applied_vab.alpha > motor->bus_max) || (in->applied_vab.alpha < -motor->bus_max) ||
        (in->applied_vab.beta > motor->bus_max) || (in->applied_vab.beta < -motor->bus_max))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

static void dpc_priv_mc_smo_angle(dpc_mc_smo_f32_t *motor, dpc_dq_f32_t *ref, dpc_f32_t *theta, dpc_f32_t *omega)
{
    if (motor->state == DPC_MC_SMO_ALIGN)
    {
        ref->d = motor->align_current;
        ref->q = 0.0f;
        *theta = 0.0f;
        *omega = 0.0f;
        if (++motor->counter >= motor->align_ticks)
        {
            motor->counter = 0u;
            motor->state   = DPC_MC_SMO_IF;
        }
    }
    else if (motor->state == DPC_MC_SMO_IF)
    {
        motor->omega_if += motor->if_accel_step;
        if (motor->omega_if > motor->if_omega_max)
        {
            motor->omega_if = motor->if_omega_max;
        }
        motor->theta_if += motor->omega_if * motor->ts;
        if (motor->theta_if >= DPC_M_TWO_PI_F32)
        {
            motor->theta_if -= DPC_M_TWO_PI_F32;
        }
        ref->d = 0.0f;
        ref->q = motor->if_current;
        *theta = motor->theta_if;
        *omega = motor->omega_if;
        if (++motor->counter >= motor->if_timeout)
        {
            dpc_fault_set(&motor->fault, DPC_FAULT_ESTIMATOR);
        }
        if (motor->observer.valid != 0u)
        {
            const dpc_f32_t phase = dpc_angle_diff_f32(motor->observer.theta, motor->theta_if);
            const dpc_f32_t speed = motor->observer.pll.omega - motor->omega_if;
            if ((phase < motor->transfer_angle && phase > -motor->transfer_angle) &&
                (speed < motor->transfer_speed && speed > -motor->transfer_speed))
            {
                if (++motor->transfer >= motor->transfer_ticks)
                {
                    motor->state  = DPC_MC_SMO_CLOSED;
                    motor->iq_ref = motor->if_current;
                    dpc_pi_reset_f32(&motor->speed, motor->if_current);
                }
            }
            else
            {
                /* 观测器已合格时逐拍收敛虚拟角，减小接管时电流冲击。 */
                motor->theta_if += 0.015f * phase;
                if (motor->theta_if >= DPC_M_TWO_PI_F32)
                {
                    motor->theta_if -= DPC_M_TWO_PI_F32;
                }
                else if (motor->theta_if < 0.0f)
                {
                    motor->theta_if += DPC_M_TWO_PI_F32;
                }
                motor->transfer = 0u;
            }
        }
        else
        {
            motor->transfer = 0u;
        }
    }
    else
    {
        ref->d = 0.0f;
        ref->q = motor->iq_ref;
        *theta = motor->observer.theta;
        *omega = motor->observer.pll.omega;
        if (motor->observer.valid == 0u)
        {
            dpc_fault_set(&motor->fault, DPC_FAULT_ESTIMATOR);
        }
    }
}

void dpc_mc_smo_fast_step_f32(dpc_mc_smo_f32_t *motor, const dpc_mc_smo_in_f32_t *in, dpc_mc_smo_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_mc_smo_out_f32_t off = {0};
    *out                                  = off;
    if ((motor == NULL) || (motor->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
    }
    else if (in->enable == 0u)
    {
        dpc_priv_mc_smo_reset(motor);
        motor->armed = 0u;
    }
    else
    {
        motor->armed = 1u;
        dpc_fault_set(&motor->fault, dpc_priv_mc_smo_sample(motor, in));
        if (motor->fault.active == 0u)
        {
            if (motor->state == DPC_MC_SMO_STOP)
            {
                motor->state = DPC_MC_SMO_ALIGN;
            }
            dpc_ab_f32_t ab;
            dpc_clarke_f32(&in->currents, &ab);
            dpc_smo_run_f32(&motor->observer, &in->applied_vab, &ab);
            dpc_dq_f32_t ref;
            dpc_f32_t    theta;
            dpc_f32_t    omega;
            dpc_priv_mc_smo_angle(motor, &ref, &theta, &omega);
            if (motor->fault.active == 0u)
            {
                const dpc_foc_current_in_f32_t current = {in->currents, ref, theta, omega, in->bus, 1.0f / in->bus};
                dpc_foc_current_run_f32(&motor->current, &current, &out->control);
                if (dpc_isfinite_f32(out->control.duty.a) && dpc_isfinite_f32(out->control.duty.b) &&
                    dpc_isfinite_f32(out->control.duty.c))
                {
                    out->pwm_enable = 1u;
                    out->state      = motor->state;
                    out->theta      = theta;
                    out->iq_ref     = ref.q;
                }
                else
                {
                    *out = off;
                    dpc_fault_set(&motor->fault, DPC_FAULT_NUMERIC);
                }
            }
        }
    }
    out->faults = motor->fault.active;
}

dpc_status_t dpc_mc_smo_clear_f32(dpc_mc_smo_f32_t *motor)
{
    if ((motor == NULL) || (motor->ready == 0u) || (motor->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_mc_smo_reset(motor);
    dpc_fault_clear(&motor->fault, UINT32_MAX);
    return DPC_OK;
}
