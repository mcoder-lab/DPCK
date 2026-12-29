/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_servo_f32.c
 *  @brief 工业三环位置伺服实现：S 曲线规划、三环串级、前馈、双机械谐振陷波与无扰模式切换。
 *  @details
 *    控制框图（位置 -> 速度 -> 转矩/电流三环）：
 *      1. 位置模式：S 曲线轨迹规划输出 (pos_ref, vel_ff, acc_ff)，位置环比例+速度前馈
 *         输出速度参考 vel_ref，同步监测位置跟随误差（|pos_ref - pos_fb| >= follow_trip）；
 *      2. 速度模式：速度 PI 叠加加速度前馈 J*acc_ff -> 串联双机械谐振陷波器（抑制柔性轴振）
 *         -> iq_ref；
 *      3. 转矩模式：直通斜坡限幅后的 iq_cmd，支持运行期三模式无扰切换。
 */
#include "L3/app/motor/servo/dpc_mc_servo_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* ============================================================================
 * 1. 辅助函数、参数校验、复位与初始化
 * ============================================================================ */

static dpc_f32_t dpc_priv_sv_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
{
    if (val < lo)
    {
        return lo;
    }
    if (val > hi)
    {
        return hi;
    }
    return val;
}

static dpc_f32_t dpc_priv_sv_abs(dpc_f32_t x)
{
    return (x < 0.0f) ? -x : x;
}

static uint32_t dpc_priv_sv_cfg_finite(const dpc_mc_servo_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->kp_pos) && dpc_isfinite_f32(cfg->kff_vel) &&
                      dpc_isfinite_f32(cfg->kff_acc) && dpc_isfinite_f32(cfg->vel_limit) &&
                      dpc_isfinite_f32(cfg->vel_trip) && dpc_isfinite_f32(cfg->pos_err_trip) &&
                      dpc_isfinite_f32(cfg->i_limit) && dpc_isfinite_f32(cfg->i_trip) &&
                      dpc_isfinite_f32(cfg->bus_min) && dpc_isfinite_f32(cfg->bus_max));
}

static void dpc_priv_sv_reset(dpc_mc_servo_f32_t *servo, dpc_f32_t pos_preset)
{
    dpc_pi_reset_f32(&servo->current.d, 0.0f);
    dpc_pi_reset_f32(&servo->current.q, 0.0f);
    dpc_pi_reset_f32(&servo->vel_pi, 0.0f);
    dpc_scurve_reset_f32(&servo->traj, pos_preset);
    if (servo->notch1_en != 0u)
    {
        dpc_notch_reset_f32(&servo->notch1);
    }
    if (servo->notch2_en != 0u)
    {
        dpc_notch_reset_f32(&servo->notch2);
    }
    servo->last_iq_ref = 0.0f;
}

/**
 * @brief 初始化工业三环位置伺服控制器。
 * @details 校验位置/速度/电流三环、S 曲线轨迹规划器及可选双机械谐振陷波器配置，
 *          校验通过后复位内部状态并置 ready = 1。
 * @param[out] servo 位置伺服运行实例指针。
 * @param[in]  cfg   配置结构体指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 参数为空或含非有限数；DPC_ERR_RANGE 参数越界。
 */
dpc_status_t dpc_mc_servo_init_f32(dpc_mc_servo_f32_t *servo, const dpc_mc_servo_cfg_f32_t *cfg)
{
    static const dpc_mc_servo_f32_t empty = {0};
    if (servo == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *servo = empty;
    if ((cfg == NULL) || !dpc_priv_sv_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->notch1_enable > 1u) || (cfg->notch2_enable > 1u) ||
        (cfg->pole_pairs < 1u) || (cfg->pole_pairs > 128u) || (cfg->kp_pos <= 0.0f) || (cfg->kp_pos > 1.0e4f) ||
        (cfg->kff_vel < 0.0f) || (cfg->kff_vel > 1.5f) || (cfg->kff_acc < 0.0f) || (cfg->kff_acc > 100.0f) ||
        (cfg->vel_limit <= 0.0f) || (cfg->vel_trip <= cfg->vel_limit) || (cfg->vel_trip > 1.0e5f) ||
        (cfg->pos_err_trip <= 0.0f) || (cfg->pos_err_trip > 1.0e6f) || (cfg->i_limit <= 0.0f) ||
        (cfg->i_trip <= cfg->i_limit) || (cfg->i_trip > 1.0e4f) || (cfg->bus_min <= 0.0f) ||
        (cfg->bus_max <= cfg->bus_min) || (cfg->bus_max > 3000.0f) || (cfg->traj.ts < cfg->ts) ||
        (cfg->traj.ts > cfg->ts) || (cfg->vel_pi.ts < cfg->ts) || (cfg->vel_pi.ts > cfg->ts) ||
        (cfg->vel_pi.kp > 1.0e6f) || (cfg->vel_pi.ki > 1.0e6f) || (cfg->current.d.kp > 1.0e6f) ||
        (cfg->current.d.ki > 1.0e6f) || (cfg->current.q.kp > 1.0e6f) || (cfg->current.q.ki > 1.0e6f) ||
        (cfg->current.d.ts < cfg->ts) || (cfg->current.d.ts > cfg->ts) || (cfg->current.q.ts < cfg->ts) ||
        (cfg->current.q.ts > cfg->ts) || (dpc_foc_current_init_f32(&servo->current, &cfg->current) != DPC_OK) ||
        (dpc_scurve_init_f32(&servo->traj, &cfg->traj) != DPC_OK) ||
        (dpc_pi_init_f32(&servo->vel_pi, &cfg->vel_pi) != DPC_OK))
    {
        *servo = empty;
        return DPC_ERR_RANGE;
    }
    if ((cfg->notch1_enable != 0u) && (dpc_notch_init_f32(&servo->notch1, &cfg->notch1) != DPC_OK))
    {
        *servo = empty;
        return DPC_ERR_RANGE;
    }
    if ((cfg->notch2_enable != 0u) && (dpc_notch_init_f32(&servo->notch2, &cfg->notch2) != DPC_OK))
    {
        *servo = empty;
        return DPC_ERR_RANGE;
    }

    servo->kp_pos       = cfg->kp_pos;
    servo->kff_vel      = cfg->kff_vel;
    servo->kff_acc      = cfg->kff_acc;
    servo->vel_limit    = cfg->vel_limit;
    servo->vel_trip     = cfg->vel_trip;
    servo->pos_err_trip = cfg->pos_err_trip;
    servo->i_limit      = cfg->i_limit;
    servo->i_trip       = cfg->i_trip;
    servo->bus_min      = cfg->bus_min;
    servo->bus_max      = cfg->bus_max;
    servo->notch1_en    = cfg->notch1_enable;
    servo->notch2_en    = cfg->notch2_enable;
    servo->pole_pairs   = cfg->pole_pairs;
    servo->last_mode    = DPC_SERVO_MODE_POSITION;
    dpc_priv_sv_reset(servo, 0.0f);
    servo->ready = 1u;
    return DPC_OK;
}

/* ============================================================================
 * 2. 保护检测、三环串级伺服（S 曲线/前馈/双陷波/无扰切态）与故障清除
 * ============================================================================ */

static uint32_t dpc_priv_sv_check(const dpc_mc_servo_f32_t *servo, const dpc_mc_servo_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->mode > DPC_SERVO_MODE_TORQUE) ||
        !dpc_isfinite_f32(in->currents.a) || !dpc_isfinite_f32(in->currents.b) || !dpc_isfinite_f32(in->currents.c) ||
        !dpc_isfinite_f32(in->pos_fb) || !dpc_isfinite_f32(in->vel_fb) || !dpc_isfinite_f32(in->theta_e) ||
        !dpc_isfinite_f32(in->vdc) || !dpc_isfinite_f32(in->pos_cmd) || !dpc_isfinite_f32(in->vel_cmd) ||
        !dpc_isfinite_f32(in->iq_cmd))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vdc < servo->bus_min) || (in->vdc >= servo->bus_max))
    {
        return (in->vdc >= servo->bus_max) ? DPC_FAULT_OVERVOLTAGE : DPC_FAULT_BUS;
    }
    if ((in->currents.a >= servo->i_trip) || (in->currents.a <= -servo->i_trip) ||
        (in->currents.b >= servo->i_trip) || (in->currents.b <= -servo->i_trip) ||
        (in->currents.c >= servo->i_trip) || (in->currents.c <= -servo->i_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if (dpc_priv_sv_abs(in->vel_fb) >= servo->vel_trip)
    {
        return DPC_FAULT_OVERSPEED;
    }
    return 0u;
}

/**
 * @brief 工业三环位置伺服高频控制步进（PWM ISR 主入口）。
 * @details 支持位置/速度/转矩运行期无扰切模，位置模式下串联 S 曲线规划、
 *          跟随误差监测、速度/加速度前馈与双机械谐振陷波器，驱动 dq 电流内环发波。
 * @param[in,out] servo 位置伺服运行实例指针。
 * @param[in]     in    当拍位置/速度/电流采样与三模指令输入指针。
 * @param[out]    out   当拍占空比、参考轨迹、到位标志与故障字输出指针。
 */
void dpc_mc_servo_fast_step_f32(dpc_mc_servo_f32_t *servo, const dpc_mc_servo_in_f32_t *in, dpc_mc_servo_out_f32_t *out)
{
    static const dpc_mc_servo_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((servo == NULL) || (servo->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        servo->armed = 1u;
        dpc_fault_set(&servo->fault, DPC_FAULT_INPUT);
        out->faults = servo->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        const dpc_f32_t pos_init = dpc_isfinite_f32(in->pos_fb) ? dpc_priv_sv_clamp(in->pos_fb, -1.0e6f, 1.0e6f) : 0.0f;
        dpc_priv_sv_reset(servo, pos_init);
        servo->armed = 0u;
        out->faults  = servo->fault.active;
        return;
    }

    const uint32_t was_armed = servo->armed;
    servo->armed             = 1u;
    dpc_fault_set(&servo->fault, dpc_priv_sv_check(servo, in));
    if (servo->fault.active != 0u)
    {
        out->faults = servo->fault.active;
        return;
    }

    if (was_armed == 0u)
    {
        dpc_priv_sv_reset(servo, dpc_priv_sv_clamp(in->pos_fb, -1.0e6f, 1.0e6f));
        servo->last_mode = in->mode;
    }
    else if (in->mode != servo->last_mode)
    {
        /* 切入位置模式时继承当前实测速度而非归零，同时对速度环 PI 抵消比例项以实现无扰切模。 */
        dpc_scurve_reset_f32(&servo->traj, dpc_priv_sv_clamp(in->pos_fb, -1.0e6f, 1.0e6f));
        if (in->mode == DPC_SERVO_MODE_POSITION)
        {
            servo->traj.velocity = dpc_priv_sv_clamp(in->vel_fb, -servo->traj.v_max, servo->traj.v_max);
            const dpc_f32_t vel_est = dpc_priv_sv_clamp(servo->kff_vel * servo->traj.velocity, -servo->vel_limit,
                                                        servo->vel_limit);
            dpc_pi_reset_f32(&servo->vel_pi, servo->last_iq_ref - servo->vel_pi.kp * (vel_est - in->vel_fb));
        }
        else if (in->mode == DPC_SERVO_MODE_VELOCITY)
        {
            const dpc_f32_t vel_cmd_c = dpc_priv_sv_clamp(in->vel_cmd, -servo->vel_limit, servo->vel_limit);
            dpc_pi_reset_f32(&servo->vel_pi, servo->last_iq_ref - servo->vel_pi.kp * (vel_cmd_c - in->vel_fb));
        }
        else
        {
            dpc_pi_reset_f32(&servo->vel_pi, servo->last_iq_ref);
        }
        servo->last_mode = in->mode;
    }

    dpc_f32_t pos_ref = in->pos_fb;
    dpc_f32_t pos_err = 0.0f;
    dpc_f32_t vel_ref = in->vel_fb;
    dpc_f32_t acc_ff  = 0.0f;
    dpc_f32_t iq_raw  = 0.0f;
    uint32_t  in_pos  = 0u;

    if (in->mode == DPC_SERVO_MODE_POSITION)
    {
        pos_ref = dpc_scurve_run_f32(&servo->traj, dpc_priv_sv_clamp(in->pos_cmd, -1.0e6f, 1.0e6f));
        pos_err = pos_ref - in->pos_fb;
        if (dpc_priv_sv_abs(pos_err) >= servo->pos_err_trip)
        {
            dpc_fault_set(&servo->fault, DPC_FAULT_ENCODER);
            *out        = off;
            out->faults = servo->fault.active;
            return;
        }
        vel_ref = dpc_priv_sv_clamp(servo->kp_pos * pos_err + servo->kff_vel * servo->traj.velocity, -servo->vel_limit,
                                    servo->vel_limit);
        acc_ff  = servo->traj.accel;
        if ((dpc_priv_sv_abs(in->pos_cmd - pos_ref) < 1.0e-3f) && (dpc_priv_sv_abs(pos_err) < 0.02f) &&
            (dpc_priv_sv_abs(in->vel_fb) < 0.2f))
        {
            in_pos = 1u;
        }
    }
    else if (in->mode == DPC_SERVO_MODE_VELOCITY)
    {
        vel_ref = dpc_priv_sv_clamp(in->vel_cmd, -servo->vel_limit, servo->vel_limit);
    }

    if (in->mode == DPC_SERVO_MODE_TORQUE)
    {
        iq_raw = dpc_priv_sv_clamp(in->iq_cmd, -servo->i_limit, servo->i_limit);
    }
    else
    {
        const dpc_f32_t err_v = vel_ref - in->vel_fb;
        const dpc_f32_t old_i = servo->vel_pi.integ;
        iq_raw                = dpc_pi_run_f32(&servo->vel_pi, err_v) + servo->kff_acc * acc_ff;
        if ((iq_raw > servo->i_limit) && (err_v > 0.0f))
        {
            servo->vel_pi.integ = old_i;
            iq_raw              = servo->i_limit;
        }
        else if ((iq_raw < -servo->i_limit) && (err_v < 0.0f))
        {
            servo->vel_pi.integ = old_i;
            iq_raw              = -servo->i_limit;
        }
        else
        {
            iq_raw = dpc_priv_sv_clamp(iq_raw, -servo->i_limit, servo->i_limit);
        }
    }

    /* 串联机械谐振陷波器（抑制联轴器/负载双惯量谐振峰）。 */
    dpc_f32_t iq_filt = iq_raw;
    if (servo->notch1_en != 0u)
    {
        iq_filt = dpc_notch_run_f32(&servo->notch1, iq_filt);
    }
    if (servo->notch2_en != 0u)
    {
        iq_filt = dpc_notch_run_f32(&servo->notch2, iq_filt);
    }
    const dpc_f32_t iq_ref = dpc_priv_sv_clamp(iq_filt, -servo->i_limit, servo->i_limit);
    servo->last_iq_ref     = iq_ref;

    dpc_foc_current_in_f32_t foc_in;
    foc_in.i       = in->currents;
    foc_in.ref.d   = 0.0f;
    foc_in.ref.q   = iq_ref;
    foc_in.theta_e = dpc_angle_wrap_0_2pi_f32(in->theta_e);
    foc_in.omega_e = in->vel_fb * (dpc_f32_t)servo->pole_pairs;
    foc_in.vdc     = in->vdc;
    foc_in.inv_vdc = 1.0f / in->vdc;
    dpc_foc_current_run_f32(&servo->current, &foc_in, &out->control);

    if (!dpc_isfinite_f32(out->control.duty.a) || !dpc_isfinite_f32(out->control.duty.b) ||
        !dpc_isfinite_f32(out->control.duty.c) || !dpc_isfinite_f32(iq_ref))
    {
        dpc_fault_set(&servo->fault, DPC_FAULT_NUMERIC);
        *out        = off;
        out->faults = servo->fault.active;
        return;
    }

    out->pos_ref     = pos_ref;
    out->pos_err     = pos_err;
    out->vel_ref     = vel_ref;
    out->iq_ref      = iq_ref;
    out->in_position = in_pos;
    out->pwm_enable  = 1u;
    out->faults      = 0u;
}

/**
 * @brief 清除位置伺服故障锁存并复位三环状态与陷波器历史。
 * @details 安全联锁：要求快环已观测到 enable == 0（armed == 0）后方可清故障。
 * @param[in,out] servo 位置伺服运行实例指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 指针为空；DPC_ERR_STATE 未就绪或仍在使能态。
 */
dpc_status_t dpc_mc_servo_clear_f32(dpc_mc_servo_f32_t *servo)
{
    if (servo == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((servo->ready == 0u) || (servo->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_sv_reset(servo, 0.0f);
    dpc_fault_clear(&servo->fault, UINT32_MAX);
    return DPC_OK;
}
