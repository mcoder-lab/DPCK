/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_foc_f32.c
 *  @brief 增量编码器有感 PMSM FOC 双闭环控制与故障安全保护实现。
 *  @details
 *    双速率架构（快慢环须由上层串行调度或在同核无抢占临界区交换共享字段 iq_ref/filter.out）：
 *      - 慢环（speed.ts）：编码器 M 法测速 -> 超速检测(DPC_FAULT_OVERSPEED) -> 一阶低通 ->
 *        速度 PI 输出转矩电流指令 iq_ref；
 *      - 快环（current.d.ts）：编码器电角度 -> Clarke/Park -> d/q 解耦电流环 -> 电压圆抗饱和
 *        -> 反 Park -> SVPWM + 死区补偿。
 */
#include "L3/app/motor/foc/dpc_mc_foc_f32.h"
#include "L0/core/dpc_finite.h"

/* ============================================================================
 * 1. 配置校验、初始化与安全复位
 * ============================================================================ */

static uint16_t dpc_priv_motor_limits(const dpc_mc_foc_cfg_f32_t *cfg)
{
    return (uint16_t)(dpc_isfinite_f32(cfg->speed_limit) && (cfg->speed_limit > 0.0f) && (cfg->speed_limit <= 1.0e5f) &&
                      dpc_isfinite_f32(cfg->current_trip) && (cfg->current_trip > 0.0f) &&
                      (cfg->current_trip <= 1.0e6f) && dpc_isfinite_f32(cfg->bus_min) &&
                      dpc_isfinite_f32(cfg->bus_max) && (cfg->bus_min >= 1.0e-3f) && (cfg->bus_max > cfg->bus_min) &&
                      (cfg->bus_max <= 1.0e6f));
}

dpc_status_t dpc_mc_foc_init_f32(dpc_mc_foc_f32_t *motor, const dpc_mc_foc_cfg_f32_t *cfg)
{
    if (motor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    /* 聚合零值放只读区，避免在小栈上构造整个实例。 */
    static const dpc_mc_foc_f32_t empty = {0};
    *motor                              = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_priv_motor_limits(cfg) || (dpc_pi_init_f32(&motor->speed, &cfg->speed) != DPC_OK) ||
        (cfg->speed.out_min >= 0.0f) || (cfg->speed.out_min < -cfg->current_trip) || (cfg->speed.out_max <= 0.0f) ||
        (cfg->speed.out_max > cfg->current_trip) || (cfg->speed.kp > 1.0e6f) || (cfg->speed.ki > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    if ((dpc_enc_inc_init_f32(&motor->encoder, &cfg->encoder, cfg->speed.ts) != DPC_OK) ||
        (dpc_lpf1_init_f32(&motor->filter, cfg->speed.ts, cfg->speed_tau) != DPC_OK) || (cfg->speed_tau < 1.0e-6f) ||
        (cfg->speed_tau > 1.0f) || (dpc_foc_current_init_f32(&motor->current, &cfg->current) != DPC_OK))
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

static void dpc_priv_motor_reset(dpc_mc_foc_f32_t *motor)
{
    dpc_pi_reset_f32(&motor->current.d, 0.0f);
    dpc_pi_reset_f32(&motor->current.q, 0.0f);
    dpc_pi_reset_f32(&motor->speed, 0.0f);
    motor->encoder.valid = 0u;
    motor->filter.out    = 0.0f;
    motor->iq_ref        = 0.0f;
}

void dpc_mc_foc_slow_step_f32(dpc_mc_foc_f32_t *motor, uint32_t count, dpc_f32_t speed_ref, uint32_t enable)
{
    if ((motor == NULL) || (motor->ready == 0u) || (enable == 0u) || (motor->fault.active != 0u))
    {
        return;
    }
    if (count >= motor->encoder.cfg.counts_per_rev)
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_ENCODER);
        return;
    }
    if (!dpc_isfinite_f32(speed_ref))
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
        return;
    }

    const dpc_f32_t raw_speed = dpc_enc_inc_run_f32(&motor->encoder, count);
    if ((raw_speed > motor->speed_limit) || (raw_speed < -motor->speed_limit))
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_OVERSPEED);
        return;
    }
    const dpc_f32_t speed = dpc_lpf1_run_f32(&motor->filter, raw_speed);
    const dpc_f32_t ref   = dpc_clamp_f32(speed_ref, -motor->speed_limit, motor->speed_limit);
    motor->iq_ref         = dpc_pi_run_f32(&motor->speed, ref - speed);
}

static uint32_t dpc_priv_motor_sample(const dpc_mc_foc_f32_t *motor, const dpc_mc_foc_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || !dpc_isfinite_f32(in->bus) || !dpc_isfinite_f32(in->currents.a) ||
        !dpc_isfinite_f32(in->currents.b) || !dpc_isfinite_f32(in->currents.c))
    {
        return DPC_FAULT_INPUT;
    }
    if (in->encoder_count >= motor->encoder.cfg.counts_per_rev)
    {
        return DPC_FAULT_ENCODER;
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

void dpc_mc_foc_fast_step_f32(dpc_mc_foc_f32_t *motor, const dpc_mc_foc_in_f32_t *in, dpc_mc_foc_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_mc_foc_out_f32_t off = {0};
    *out                                  = off;
    if ((motor == NULL) || (motor->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        /* 输入缺失或使能非法时保持 armed=1，强制系统观测到显式 enable==0 停机后才允许清故障。 */
        motor->armed = 1u;
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
        dpc_priv_motor_reset(motor);
    }
    else if (in->enable == 0u)
    {
        dpc_priv_motor_reset(motor);
        motor->armed = 0u;
    }
    else
    {
        motor->armed = 1u;
        dpc_fault_set(&motor->fault, dpc_priv_motor_sample(motor, in));
        if (motor->fault.active == 0u)
        {
            const dpc_foc_current_in_f32_t current = {
                in->currents,
                {0.0f, motor->iq_ref},
                dpc_enc_inc_angle_f32(&motor->encoder, in->encoder_count),
                motor->filter.out * (dpc_f32_t)motor->encoder.cfg.pole_pairs,
                in->bus,
                1.0f / in->bus,
            };
            dpc_foc_current_run_f32(&motor->current, &current, &out->control);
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

dpc_status_t dpc_mc_foc_clear_f32(dpc_mc_foc_f32_t *motor)
{
    if (motor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((motor->ready == 0u) || (motor->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_motor_reset(motor);
    dpc_fault_clear(&motor->fault, UINT32_MAX);
    return DPC_OK;
}
