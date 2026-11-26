/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_mtpa_fw_f32.c
 *  @brief 凸极永磁同步电机（IPMSM）MTPA 解析分配、闭环弱磁扩速与双模过调制实现。
 *  @details
 *    控制框图：
 *      1. MTPA（最大转矩电流比）：对凸极电机（Ld < Lq）按解析公式
 *         id_mtpa = (ψf - sqrt(ψf^2 + 8*(Ld-Lq)^2*Is^2)) / (4*(Ld-Lq)) 充分挖掘磁阻转矩；
 *      2. 电压外环弱磁（FW）：当调制电压幅值逼近 V_dc/sqrt(3) 时，弱磁 PI 注入负 d 轴去磁
 *         电流 id_fw 并按电流圆 sqrt(I_max^2 - id^2) 动态压缩 iq_ref；
 *      3. 过调制：支持单/双模电压矢量幅值提升至六边形边界以扩大高速转矩包络。
 */
#include "L3/app/motor/foc/dpc_mc_mtpa_fw_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* ============================================================================
 * 1. 辅助函数、参数校验、复位与初始化
 * ============================================================================ */

static dpc_f32_t dpc_priv_mtpa_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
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

static uint32_t dpc_priv_mtpa_cfg_finite(const dpc_mc_mtpa_fw_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->ld) && dpc_isfinite_f32(cfg->lq) &&
                      dpc_isfinite_f32(cfg->flux) && dpc_isfinite_f32(cfg->i_max) && dpc_isfinite_f32(cfg->id_fw_min) &&
                      dpc_isfinite_f32(cfg->fw_v_ratio) && dpc_isfinite_f32(cfg->i_trip) &&
                      dpc_isfinite_f32(cfg->bus_min) && dpc_isfinite_f32(cfg->bus_max) &&
                      dpc_isfinite_f32(cfg->speed_limit) && dpc_isfinite_f32(cfg->duty_guard) &&
                      dpc_isfinite_f32(cfg->dead_fraction) && dpc_isfinite_f32(cfg->dead_band));
}

static void dpc_priv_mtpa_reset(dpc_mc_mtpa_fw_f32_t *motor)
{
    dpc_pi_reset_f32(&motor->id_pi, 0.0f);
    dpc_pi_reset_f32(&motor->iq_pi, 0.0f);
    dpc_pi_reset_f32(&motor->fw_pi, 0.0f);
    dpc_pi_reset_f32(&motor->speed_pi, 0.0f);
    motor->is_speed   = 0.0f;
    motor->id_fw      = 0.0f;
    motor->omega_m_fb = 0.0f;
}

/**
 * @brief 初始化 IPMSM MTPA 与弱磁扩速控制器。
 * @details 校验凸极电感（Lq >= Ld）、永磁磁链、弱磁限值与双模过调制配置，
 *          预计算解析 MTPA 系数 a = psi_f / (4 * (Lq - Ld)) 并置 ready = 1。
 * @param[out] motor MTPA/弱磁运行实例指针。
 * @param[in]  cfg   配置结构体指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 参数为空或含非有限数；DPC_ERR_RANGE 参数越界。
 */
dpc_status_t dpc_mc_mtpa_fw_init_f32(dpc_mc_mtpa_fw_f32_t *motor, const dpc_mc_mtpa_fw_cfg_f32_t *cfg)
{
    static const dpc_mc_mtpa_fw_f32_t empty = {0};
    if (motor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *motor = empty;
    if ((cfg == NULL) || !dpc_priv_mtpa_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->ld <= 0.0f) || (cfg->ld > 1.0f) ||
        (cfg->lq < cfg->ld) || (cfg->lq > 1.0f) || (cfg->flux <= 0.0f) || (cfg->flux > 5.0f) ||
        (cfg->pole_pairs < 1u) || (cfg->pole_pairs > 128u) || (cfg->i_max <= 0.0f) || (cfg->i_max > 1.0e4f) ||
        (cfg->id_fw_min > 0.0f) || (cfg->id_fw_min < -cfg->i_max) || (cfg->fw_v_ratio < 0.40f) ||
        (cfg->fw_v_ratio > 0.62f) || (cfg->i_trip <= cfg->i_max) || (cfg->i_trip > 2.0e4f) ||
        (cfg->bus_min <= 0.0f) || (cfg->bus_max <= cfg->bus_min) || (cfg->bus_max > 3000.0f) ||
        (cfg->speed_limit <= 0.0f) || (cfg->speed_limit > 1.0e5f) || (cfg->duty_guard < 0.0f) ||
        (cfg->duty_guard > 0.15f) || (cfg->dead_fraction < 0.0f) || (cfg->dead_fraction > 0.1f) ||
        (cfg->dead_band < 0.0f) || (cfg->id_pi.ts < cfg->ts) || (cfg->id_pi.ts > cfg->ts) ||
        (cfg->iq_pi.ts < cfg->ts) || (cfg->iq_pi.ts > cfg->ts) || (cfg->fw_pi.ts < cfg->ts) ||
        (cfg->fw_pi.ts > cfg->ts) || (cfg->id_pi.kp > 1.0e6f) || (cfg->id_pi.ki > 1.0e6f) ||
        (cfg->iq_pi.kp > 1.0e6f) || (cfg->iq_pi.ki > 1.0e6f) || (cfg->fw_pi.kp > 1.0e6f) ||
        (cfg->fw_pi.ki > 1.0e6f) || (cfg->speed_pi.kp > 1.0e6f) || (cfg->speed_pi.ki > 1.0e6f) ||
        (dpc_pi_init_f32(&motor->id_pi, &cfg->id_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&motor->iq_pi, &cfg->iq_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&motor->fw_pi, &cfg->fw_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&motor->speed_pi, &cfg->speed_pi) != DPC_OK) ||
        (dpc_overmod_init_f32(&motor->overmod, &cfg->overmod) != DPC_OK) ||
        (dpc_deadtime_comp_init_f32(&motor->deadtime, cfg->dead_fraction, cfg->dead_band) != DPC_OK))
    {
        *motor = empty;
        return DPC_ERR_RANGE;
    }

    motor->ld          = cfg->ld;
    motor->lq          = cfg->lq;
    motor->flux        = cfg->flux;
    motor->i_max       = cfg->i_max;
    motor->id_fw_min   = cfg->id_fw_min;
    motor->fw_v_ratio  = cfg->fw_v_ratio;
    motor->i_trip      = cfg->i_trip;
    motor->bus_min     = cfg->bus_min;
    motor->bus_max     = cfg->bus_max;
    motor->speed_limit = cfg->speed_limit;
    motor->guard       = cfg->duty_guard;
    motor->pole_pairs  = cfg->pole_pairs;
    const dpc_f32_t dl = cfg->lq - cfg->ld;
    if (dl > 1.0e-7f)
    {
        motor->salient = 1u;
        motor->mtpa_a  = cfg->flux / (4.0f * dl);
    }
    else
    {
        motor->salient = 0u;
        motor->mtpa_a  = 0.0f;
    }
    dpc_priv_mtpa_reset(motor);
    motor->ready = 1u;
    return DPC_OK;
}

/**
 * @brief MTPA/弱磁控制器慢环速度步进。
 * @details 以最新反馈机械角速度更新速度环 PI 并限幅至 [-i_max, i_max]，
 *          供快环速度模式作为总电流幅值指令 is_speed 使用。
 * @param[in,out] motor       MTPA/弱磁运行实例指针。
 * @param[in]     omega_m_ref 目标机械角速度（rad/s）。
 */
void dpc_mc_mtpa_fw_slow_step_f32(dpc_mc_mtpa_fw_f32_t *motor, dpc_f32_t omega_m_ref)
{
    if ((motor == NULL) || (motor->ready == 0u))
    {
        return;
    }
    if ((motor->armed == 0u) || (motor->fault.active != 0u))
    {
        dpc_pi_reset_f32(&motor->speed_pi, 0.0f);
        motor->is_speed = 0.0f;
        return;
    }
    if (!dpc_isfinite_f32(omega_m_ref))
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
        motor->is_speed = 0.0f;
        return;
    }
    const dpc_f32_t ref_clamped = dpc_priv_mtpa_clamp(omega_m_ref, -motor->speed_limit, motor->speed_limit);
    const dpc_f32_t err         = ref_clamped - motor->omega_m_fb;
    motor->is_speed =
        dpc_priv_mtpa_clamp(dpc_pi_run_f32(&motor->speed_pi, err), -motor->i_max, motor->i_max);
}

/* ============================================================================
 * 2. 保护检测、MTPA 解析分配/闭环弱磁/过调制快环步进与故障清除
 * ============================================================================ */

static uint32_t dpc_priv_mtpa_check(const dpc_mc_mtpa_fw_f32_t *motor, const dpc_mc_mtpa_fw_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->mode > DPC_MTPA_MODE_TORQUE) ||
        !dpc_isfinite_f32(in->currents.a) || !dpc_isfinite_f32(in->currents.b) || !dpc_isfinite_f32(in->currents.c) ||
        !dpc_isfinite_f32(in->theta_e) || !dpc_isfinite_f32(in->omega_m) || !dpc_isfinite_f32(in->vdc) ||
        !dpc_isfinite_f32(in->is_cmd))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vdc < motor->bus_min) || (in->vdc >= motor->bus_max))
    {
        return (in->vdc >= motor->bus_max) ? DPC_FAULT_OVERVOLTAGE : DPC_FAULT_BUS;
    }
    if ((in->currents.a >= motor->i_trip) || (in->currents.a <= -motor->i_trip) ||
        (in->currents.b >= motor->i_trip) || (in->currents.b <= -motor->i_trip) ||
        (in->currents.c >= motor->i_trip) || (in->currents.c <= -motor->i_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    const dpc_f32_t speed_trip = 1.5f * motor->speed_limit;
    if ((in->omega_m >= speed_trip) || (in->omega_m <= -speed_trip))
    {
        return DPC_FAULT_OVERSPEED;
    }
    return 0u;
}

/**
 * @brief MTPA/弱磁扩速高频控制步进（PWM ISR 主入口）。
 * @details 依次执行母线/过流/超速校验、Clarke/Park 变换、解析 MTPA 电流分配、
 *          电流圆约束下的弱磁去磁合成、dq 解耦电流内环、闭环弱磁电压环与双模过调制 SVPWM。
 * @param[in,out] motor MTPA/弱磁运行实例指针。
 * @param[in]     in    当拍采样与转矩/速度模式指令输入指针。
 * @param[out]    out   当拍占空比、MTPA/弱磁电流、估算转矩与故障字输出指针。
 */
void dpc_mc_mtpa_fw_fast_step_f32(dpc_mc_mtpa_fw_f32_t *motor, const dpc_mc_mtpa_fw_in_f32_t *in,
                                  dpc_mc_mtpa_fw_out_f32_t *out)
{
    static const dpc_mc_mtpa_fw_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((motor == NULL) || (motor->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        motor->armed = 1u;
        dpc_fault_set(&motor->fault, DPC_FAULT_INPUT);
        out->faults = motor->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_mtpa_reset(motor);
        motor->armed = 0u;
        out->faults  = motor->fault.active;
        return;
    }

    motor->armed = 1u;
    dpc_fault_set(&motor->fault, dpc_priv_mtpa_check(motor, in));
    if (motor->fault.active != 0u)
    {
        out->faults = motor->fault.active;
        return;
    }

    motor->omega_m_fb      = in->omega_m;
    const dpc_f32_t omega_e = in->omega_m * (dpc_f32_t)motor->pole_pairs;
    const dpc_f32_t theta_w = dpc_angle_wrap_0_2pi_f32(in->theta_e);

    /* 1. Clarke / Park 坐标变换 */
    dpc_sincos_f32_t trig;
    dpc_ab_f32_t     i_ab;
    dpc_trig_sincos_f32(theta_w, &trig);
    dpc_clarke_f32(&in->currents, &i_ab);
    dpc_park_f32(&i_ab, &trig, &out->current_dq);

    /* 2. MTPA 解析分配：id_mtpa = a - sqrt(a² + 0.5*Is²) (≤ 0) */
    const dpc_f32_t is_req =
        dpc_priv_mtpa_clamp((in->mode == DPC_MTPA_MODE_TORQUE) ? in->is_cmd : motor->is_speed, -motor->i_max,
                            motor->i_max);
    const dpc_f32_t is_abs  = (is_req < 0.0f) ? -is_req : is_req;
    dpc_f32_t       id_mtpa = 0.0f;
    dpc_f32_t       iq_mtpa = is_req;
    if ((motor->salient != 0u) && (is_abs > 1.0e-5f))
    {
        const dpc_f32_t a = motor->mtpa_a;
        id_mtpa           = a - dpc_port_sqrt_f32(a * a + 0.5f * is_abs * is_abs);
        if (id_mtpa < -is_abs)
        {
            id_mtpa = -is_abs;
        }
        const dpc_f32_t iq_sq = is_abs * is_abs - id_mtpa * id_mtpa;
        const dpc_f32_t iq_m  = (iq_sq > 0.0f) ? dpc_port_sqrt_f32(iq_sq) : 0.0f;
        iq_mtpa               = (is_req < 0.0f) ? -iq_m : iq_m;
    }

    /* 3. 合成弱磁去磁电流（使用上一拍生效的弱磁输出 id_fw）并满足电流圆约束 id² + iq² ≤ i_max² */
    const dpc_f32_t id_fw_cur = dpc_priv_mtpa_clamp(motor->id_fw, motor->id_fw_min, 0.0f);
    const dpc_f32_t id_ref    = dpc_priv_mtpa_clamp(id_mtpa + id_fw_cur, motor->id_fw_min, 0.0f);
    const dpc_f32_t iq_cap_sq = motor->i_max * motor->i_max - id_ref * id_ref;
    const dpc_f32_t iq_cap    = (iq_cap_sq > 0.0f) ? dpc_port_sqrt_f32(iq_cap_sq) : 0.0f;
    const dpc_f32_t iq_ref    = dpc_priv_mtpa_clamp(iq_mtpa, -iq_cap, iq_cap);

    /* 4. dq 解耦电流内环 */
    const dpc_f32_t err_d = id_ref - out->current_dq.d;
    const dpc_f32_t err_q = iq_ref - out->current_dq.q;
    const dpc_f32_t old_d = motor->id_pi.integ;
    const dpc_f32_t old_q = motor->iq_pi.integ;
    dpc_f32_t       vd    = dpc_pi_run_f32(&motor->id_pi, err_d) - omega_e * motor->lq * out->current_dq.q;
    dpc_f32_t       vq = dpc_pi_run_f32(&motor->iq_pi, err_q) + omega_e * (motor->ld * out->current_dq.d + motor->flux);

    const dpc_f32_t v_sq_raw = vd * vd + vq * vq;
    const dpc_f32_t v_mag    = (v_sq_raw > 0.0f) ? dpc_port_sqrt_f32(v_sq_raw) : 0.0f;
    const dpc_f32_t v_fw_lim = motor->fw_v_ratio * in->vdc;

    /* 5. 闭环弱磁电压环更新：v_mag > v_fw_lim 时负向积分去磁，低速时回退至 0 */
    const dpc_f32_t err_fw = v_fw_lim - v_mag;
    const dpc_f32_t id_fw  = dpc_priv_mtpa_clamp(dpc_pi_run_f32(&motor->fw_pi, err_fw), motor->id_fw_min, 0.0f);
    motor->id_fw           = id_fw;
    motor->fw_pi.integ     = dpc_priv_mtpa_clamp(motor->fw_pi.integ, motor->id_fw_min, 0.0f);

    /* 6. 双模过调制与 SVPWM + 死区补偿 */
    const dpc_f32_t    inv_vdc = 1.0f / in->vdc;
    const dpc_dq_f32_t v_norm  = {vd * inv_vdc, vq * inv_vdc};
    dpc_ab_f32_t       v_ab_req;
    dpc_park_inv_f32(&v_norm, &trig, &v_ab_req);

    /* 防止极端电压请求超出过调制器 |alpha|,|beta| <= 2 输入契约。 */
    const dpc_f32_t ab_sq = v_ab_req.alpha * v_ab_req.alpha + v_ab_req.beta * v_ab_req.beta;
    if (ab_sq > 2.25f)
    {
        const dpc_f32_t sc = 1.5f * dpc_port_rsqrt_f32(ab_sq);
        v_ab_req.alpha *= sc;
        v_ab_req.beta *= sc;
    }

    dpc_overmod_out_f32_t om_out;
    if (dpc_overmod_run_f32(&motor->overmod, &v_ab_req, &om_out) != DPC_OK)
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_NUMERIC);
        *out        = off;
        out->faults = motor->fault.active;
        return;
    }
    if (om_out.region != DPC_OVERMOD_LINEAR)
    {
        if (err_d * vd > 0.0f)
        {
            motor->id_pi.integ = old_d;
        }
        if (err_q * vq > 0.0f)
        {
            motor->iq_pi.integ = old_q;
        }
        dpc_dq_f32_t v_lim_norm;
        dpc_park_f32(&om_out.out, &trig, &v_lim_norm);
        vd = v_lim_norm.d * in->vdc;
        vq = v_lim_norm.q * in->vdc;
    }

    dpc_svpwm_run_f32(&om_out.out, motor->guard, &out->duty);
    out->duty.a = dpc_deadtime_comp_run_f32(&motor->deadtime, out->duty.a, in->currents.a, motor->guard);
    out->duty.b = dpc_deadtime_comp_run_f32(&motor->deadtime, out->duty.b, in->currents.b, motor->guard);
    out->duty.c = dpc_deadtime_comp_run_f32(&motor->deadtime, out->duty.c, in->currents.c, motor->guard);

    const dpc_f32_t te = 1.5f * (dpc_f32_t)motor->pole_pairs *
                         (motor->flux * out->current_dq.q +
                          (motor->ld - motor->lq) * out->current_dq.d * out->current_dq.q);
    if (!dpc_isfinite_f32(out->duty.a) || !dpc_isfinite_f32(out->duty.b) || !dpc_isfinite_f32(out->duty.c) ||
        !dpc_isfinite_f32(te))
    {
        dpc_fault_set(&motor->fault, DPC_FAULT_NUMERIC);
        *out        = off;
        out->faults = motor->fault.active;
        return;
    }

    out->ref_dq.d       = id_ref;
    out->ref_dq.q       = iq_ref;
    out->voltage_dq.d   = vd;
    out->voltage_dq.q   = vq;
    out->id_mtpa        = id_mtpa;
    out->id_fw          = id_fw;
    out->torque_est     = te;
    out->mod_index      = om_out.mi;
    out->overmod_region = (uint32_t)om_out.region;
    out->fw_active      = (id_fw < -0.05f) ? 1u : 0u;
    out->pwm_enable     = 1u;
    out->faults         = 0u;
}

/**
 * @brief 清除 MTPA/弱磁控制器故障锁存并复位全部 PI 积分器。
 * @details 安全联锁：要求快环已观测到 enable == 0（armed == 0）后方可清故障。
 * @param[in,out] motor MTPA/弱磁运行实例指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 指针为空；DPC_ERR_STATE 未就绪或仍在使能态。
 */
dpc_status_t dpc_mc_mtpa_fw_clear_f32(dpc_mc_mtpa_fw_f32_t *motor)
{
    if (motor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((motor->ready == 0u) || (motor->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_mtpa_reset(motor);
    dpc_fault_clear(&motor->fault, UINT32_MAX);
    return DPC_OK;
}
