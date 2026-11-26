/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_smo_f32.c
 *  @brief PMSM 滑模反电势观测器（SMO）无感 FOC 启动状态机与闭环控制实现。
 *  @details
 *    四阶段无感起动状态机：
 *      1. STOP  ：停机复位全部 PI、SMO 与虚拟角；
 *      2. ALIGN ：施加 d 轴预对齐电流 align_current 持续 align_ticks 拍，锁定转子零位；
 *      3. IF    ：开环恒流强拖（iq=if_current，角速度以 if_accel 爬坡至 if_omega_max），
 *                 并行运行 SMO 观测反电势；当角度/速度误差连续满足 transfer_ticks 拍后无扰切闭环；
 *      4. CLOSED：由 SMO 观测角与速度闭环运行，含 1.5x 超速保护与观测器失锁保护。
 */
#include "L3/app/motor/foc/dpc_mc_smo_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

/* ============================================================================
 * 1. 配置参数范围校验、初始化与安全复位
 * ============================================================================ */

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
                      (cfg->if_omega_max > 0.0f) && (cfg->if_omega_max <= 10000.0f) && (cfg->speed_limit > 0.0f) &&
                      (cfg->speed_limit <= 10000.0f) && (cfg->transfer_angle > 0.0f) && (cfg->transfer_angle <= 1.0f) &&
                      (cfg->transfer_speed > 0.0f) && (cfg->transfer_speed <= 10000.0f) && (cfg->pole_pairs >= 1u) &&
                      (cfg->pole_pairs <= 128u) && (cfg->align_ticks >= 100u) && (cfg->align_ticks <= 20000u) &&
                      (cfg->transfer_ticks >= 10u) && (cfg->transfer_ticks <= 10000u) &&
                      (cfg->if_timeout > cfg->transfer_ticks) && (cfg->if_timeout <= 1000000u));
}

/**
 * @brief 初始化 SMO 无感 FOC 控制器。
 * @details 校验限值、对齐/I-f/切换参数及采样周期一致性，初始化 SMO 观测器、
 *          速度环 PI 与 dq 电流内环后置 ready = 1。
 * @param[out] motor SMO 无感 FOC 实例指针。
 * @param[in]  cfg   配置结构体指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 参数为空；DPC_ERR_RANGE 参数或子模块越界。
 */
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
        (cfg->current.q.ts > cfg->observer.pll.ts) || (cfg->speed.kp > 1.0e6f) || (cfg->speed.ki > 1.0e6f) ||
        (cfg->speed.out_min >= 0.0f) || (cfg->speed.out_max <= 0.0f) ||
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
    motor->counter          = 0u;
    motor->transfer         = 0u;
    motor->state            = DPC_MC_SMO_STOP;
    motor->bumpless_pending = 0u;
}

/**
 * @brief SMO 无感 FOC 慢环速度步进。
 * @details 仅在 CLOSED 状态生效；首次接管时执行无扰切闭环（bumpless），
 *          以 I/f 强拖电流扣除比例项预置速度 PI 积分器，输出 iq_ref。
 * @param[in,out] motor       SMO 无感 FOC 实例指针。
 * @param[in]     omega_m_ref 目标机械角速度（rad/s，非负）。
 */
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
    const dpc_f32_t err        = ref - omega_mech;
    if (motor->bumpless_pending != 0u)
    {
        /* 无扰切闭环：以 I/f 电流扣除当前比例项初始化速度环积分器，避免接管瞬间产生转矩阶跃。 */
        const dpc_f32_t seed = dpc_clamp_f32(motor->if_current - motor->speed.kp * err, motor->speed.out_min,
                                             motor->speed.out_max);
        dpc_pi_reset_f32(&motor->speed, seed);
        motor->bumpless_pending = 0u;
    }
    motor->iq_ref = dpc_pi_run_f32(&motor->speed, err);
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
        /* 先判定观测器接管条件，再判定 I/f 超时，避免最后一拍刚好满足接管仍被误报超时。 */
        if (motor->observer.valid != 0u)
        {
            const dpc_f32_t phase = dpc_angle_diff_f32(motor->observer.theta, motor->theta_if);
            const dpc_f32_t speed = motor->observer.pll.omega - motor->omega_if;
            if ((phase < motor->transfer_angle && phase > -motor->transfer_angle) &&
                (speed < motor->transfer_speed && speed > -motor->transfer_speed))
            {
                if (++motor->transfer >= motor->transfer_ticks)
                {
                    motor->state            = DPC_MC_SMO_CLOSED;
                    motor->iq_ref           = motor->if_current;
                    motor->bumpless_pending = 1u;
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
        if ((motor->state == DPC_MC_SMO_IF) && (++motor->counter >= motor->if_timeout))
        {
            dpc_fault_set(&motor->fault, DPC_FAULT_ESTIMATOR);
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
        else
        {
            /* 闭环超速保护（1.5x speed_limit），防止轻载飞车或观测器失控时持续发波。 */
            const dpc_f32_t omega_mech = motor->observer.pll.omega / (dpc_f32_t)motor->pole_pairs;
            if ((omega_mech > 1.5f * motor->speed_limit) || (omega_mech < -1.5f * motor->speed_limit))
            {
                dpc_fault_set(&motor->fault, DPC_FAULT_OVERSPEED);
            }
        }
    }
}

/**
 * @brief SMO 无感 FOC 高频控制步进（PWM ISR 主入口）。
 * @details 完成母线/三相过流检测，推进 SMO 观测器与四态起动状态机
 *          （STOP -> ALIGN -> IF -> CLOSED），并调用 dq 电流内环输出三相占空比。
 * @param[in,out] motor SMO 无感 FOC 实例指针。
 * @param[in]     in    当拍采样与实际施加电压输入指针。
 * @param[out]    out   当拍占空比、状态、观测角与故障字输出指针。
 */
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
        /* 输入缺失或使能非法时保持 armed=1，要求显式观测到 enable==0 后才允许清故障。 */
        motor->armed = 1u;
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
        dpc_priv_mc_smo_reset(motor);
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

/**
 * @brief 清除 SMO 无感 FOC 故障锁存并复位起动状态机与观测器。
 * @details 安全联锁：要求快环已观测到 enable == 0（armed == 0）后方可清故障。
 * @param[in,out] motor SMO 无感 FOC 实例指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 指针为空；DPC_ERR_STATE 未就绪或仍在使能态。
 */
dpc_status_t dpc_mc_smo_clear_f32(dpc_mc_smo_f32_t *motor)
{
    if (motor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((motor->ready == 0u) || (motor->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_mc_smo_reset(motor);
    dpc_fault_clear(&motor->fault, UINT32_MAX);
    return DPC_OK;
}
