/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_afe_3ph_f32.c
 *  @brief 三相两电平双向 PWM 整流器 / 有源前端（AFE）实现：SRF-PLL、双向母线外环、dq 解耦与 SVPWM。
 *  @details
 *    控制框图：
 *      1. 三相 SRF-PLL 锁相（带滞回失锁防抖），锁定后从实测 v_dc 起坡软启直流母线电压给定；
 *      2. 直流母线电压外环 PI 输出四象限有功电流指令 id_ref ∈ [-current_limit_regen, +current_limit_rect]，
 *         直流侧再生能量抬高 v_dc 时 id_ref 自动翻负将能量回馈电网；
 *      3. dq 解耦电流内环（流入整流器为正：v_r = v_g ± ωL*i - u_pi），结合内切圆限幅（0.577*v_dc）
 *         与误差方向抗饱和，经逆 Park 变换输入 L2 SVPWM 生成三相六管占空比。
 */
#include "L3/app/power/pfc/dpc_afe_3ph_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static dpc_f32_t dpc_priv_afe_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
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

static dpc_f32_t dpc_priv_afe_ramp(dpc_f32_t prev, dpc_f32_t target, dpc_f32_t step)
{
    const dpc_f32_t diff = target - prev;
    if (diff > step)
    {
        return prev + step;
    }
    if (diff < -step)
    {
        return prev - step;
    }
    return target;
}

static uint32_t dpc_priv_afe_cfg_finite(const dpc_afe_3ph_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->grid_nominal) &&
                      dpc_isfinite_f32(cfg->grid_min) && dpc_isfinite_f32(cfg->grid_max) &&
                      dpc_isfinite_f32(cfg->bus_min) && dpc_isfinite_f32(cfg->bus_trip) &&
                      dpc_isfinite_f32(cfg->current_limit_rect) && dpc_isfinite_f32(cfg->current_limit_regen) &&
                      dpc_isfinite_f32(cfg->iq_limit) && dpc_isfinite_f32(cfg->current_trip) &&
                      dpc_isfinite_f32(cfg->v_ref_slew) && dpc_isfinite_f32(cfg->line_l) &&
                      dpc_isfinite_f32(cfg->duty_guard) && dpc_isfinite_f32(cfg->lock_tol));
}

static void dpc_priv_afe_reset(dpc_afe_3ph_f32_t *afe)
{
    dpc_pi_reset_f32(&afe->vbus_pi, 0.0f);
    dpc_pi_reset_f32(&afe->id_pi, 0.0f);
    dpc_pi_reset_f32(&afe->iq_pi, 0.0f);
    dpc_pi_reset_f32(&afe->pll.loop, 0.0f);
    afe->pll.theta    = 0.0f;
    afe->pll.omega    = afe->pll.omega_nom;
    afe->lock_count   = 0u;
    afe->unlock_count = 0u;
    afe->was_locked   = 0u;
    afe->v_ref_track  = afe->bus_min;
}

/** @brief 初始化三相两电平双向 AFE 控制器（SRF-PLL、双向母线外环、dq 内环与保护门限）。
 *  @details 校验电网电压窗、直流母线最低升压比（>= 1.75*grid_nominal）、整流/回馈限流及三套 PI
 *           参数一致性；任何参数非法时清零实例。
 *  @param[out] afe AFE 控制器实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（含网压/母线窗、整流与回馈电流限值、电感、PLL 与三套 PI）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；允许配置 current_limit_regen=0 退化为单向两电平 PWM 整流器。
 */
dpc_status_t dpc_afe_3ph_init_f32(dpc_afe_3ph_f32_t *afe, const dpc_afe_3ph_cfg_f32_t *cfg)
{
    static const dpc_afe_3ph_f32_t empty = {0};
    if (afe == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *afe = empty;
    if ((cfg == NULL) || !dpc_priv_afe_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t i_lim_max =
        (cfg->current_limit_rect > cfg->current_limit_regen) ? cfg->current_limit_rect : cfg->current_limit_regen;
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->grid_nominal < 10.0f) || (cfg->grid_nominal > 1000.0f) ||
        (cfg->grid_min < 0.5f * cfg->grid_nominal) || (cfg->grid_min >= cfg->grid_nominal) ||
        (cfg->grid_max <= cfg->grid_nominal) || (cfg->grid_max > 1.5f * cfg->grid_nominal) ||
        (cfg->bus_min < 1.75f * cfg->grid_nominal) || (cfg->bus_trip <= cfg->bus_min) || (cfg->bus_trip > 3000.0f) ||
        (cfg->current_limit_rect <= 0.0f) || (cfg->current_limit_regen < 0.0f) || (cfg->iq_limit < 0.0f) ||
        (cfg->iq_limit > i_lim_max) || (cfg->current_trip <= i_lim_max) || (cfg->current_trip > 1.0e4f) ||
        (cfg->v_ref_slew <= 0.0f) || (cfg->v_ref_slew > 1.0e6f) || (cfg->line_l < 1.0e-6f) || (cfg->line_l > 1.0f) ||
        (cfg->duty_guard < 0.0f) || (cfg->duty_guard > 0.1f) || (cfg->lock_tol < 0.005f) || (cfg->lock_tol > 0.2f) ||
        (cfg->lock_samples < 10u) || (cfg->lock_samples > 20000u) || (cfg->pll.ts < cfg->ts) ||
        (cfg->pll.ts > cfg->ts) || (cfg->vbus_pi.ts < cfg->ts) || (cfg->vbus_pi.ts > cfg->ts) ||
        (cfg->id_pi.ts < cfg->ts) || (cfg->id_pi.ts > cfg->ts) || (cfg->iq_pi.ts < cfg->ts) ||
        (cfg->iq_pi.ts > cfg->ts) || (cfg->vbus_pi.kp > 1.0e6f) || (cfg->vbus_pi.ki > 1.0e6f) ||
        (cfg->id_pi.kp > 1.0e6f) || (cfg->id_pi.ki > 1.0e6f) || (cfg->iq_pi.kp > 1.0e6f) ||
        (cfg->iq_pi.ki > 1.0e6f) ||
        (dpc_srf_pll_init_f32(&afe->pll, &cfg->pll) != DPC_OK) ||
        (dpc_pi_init_f32(&afe->vbus_pi, &cfg->vbus_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&afe->id_pi, &cfg->id_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&afe->iq_pi, &cfg->iq_pi) != DPC_OK))
    {
        *afe = empty;
        return DPC_ERR_RANGE;
    }

    afe->inv_grid            = 1.0f / cfg->grid_nominal;
    afe->grid_min            = cfg->grid_min;
    afe->grid_max            = cfg->grid_max;
    afe->bus_min             = cfg->bus_min;
    afe->bus_trip            = cfg->bus_trip;
    afe->current_limit_rect  = cfg->current_limit_rect;
    afe->current_limit_regen = cfg->current_limit_regen;
    afe->iq_limit            = cfg->iq_limit;
    afe->current_trip        = cfg->current_trip;
    afe->v_ref_step          = cfg->v_ref_slew * cfg->ts;
    afe->line_l              = cfg->line_l;
    afe->guard               = cfg->duty_guard;
    afe->lock_tol            = cfg->lock_tol;
    afe->lock_samples        = cfg->lock_samples;
    dpc_priv_afe_reset(afe);
    afe->ready = 1u;
    return DPC_OK;
}

static uint32_t dpc_priv_afe_check(const dpc_afe_3ph_f32_t *afe, const dpc_afe_3ph_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->grid_valid != 1u) || (in->interlock_ok != 1u) ||
        !dpc_isfinite_f32(in->grid_v.a) || !dpc_isfinite_f32(in->grid_v.b) || !dpc_isfinite_f32(in->grid_v.c) ||
        !dpc_isfinite_f32(in->current.a) || !dpc_isfinite_f32(in->current.b) || !dpc_isfinite_f32(in->current.c) ||
        !dpc_isfinite_f32(in->v_dc) || !dpc_isfinite_f32(in->v_dc_ref) || !dpc_isfinite_f32(in->iq_ref))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->grid_v.a > 1500.0f) || (in->grid_v.a < -1500.0f) || (in->grid_v.b > 1500.0f) ||
        (in->grid_v.b < -1500.0f) || (in->grid_v.c > 1500.0f) || (in->grid_v.c < -1500.0f))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if (in->v_dc >= afe->bus_trip)
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if (in->v_dc < afe->bus_min)
    {
        return DPC_FAULT_BUS;
    }
    if ((in->current.a >= afe->current_trip) || (in->current.a <= -afe->current_trip) ||
        (in->current.b >= afe->current_trip) || (in->current.b <= -afe->current_trip) ||
        (in->current.c >= afe->current_trip) || (in->current.c <= -afe->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->v_dc_ref < afe->bus_min) || (in->v_dc_ref >= afe->bus_trip))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

static void dpc_priv_afe_run(dpc_afe_3ph_f32_t *afe, const dpc_afe_3ph_in_f32_t *in, const dpc_ab_f32_t *vg,
                             dpc_afe_3ph_out_f32_t *out)
{
    const dpc_ab_f32_t norm_vg = {vg->alpha * afe->inv_grid, vg->beta * afe->inv_grid};
    out->theta                 = dpc_srf_pll_run_f32(&afe->pll, &norm_vg);
    out->omega                 = afe->pll.omega;

    /* 1. SRF-PLL 滞回锁定与防抖。 */
    const dpc_f32_t q_err         = afe->pll.q_error;
    const uint32_t  unlock_thresh = (afe->lock_samples >= 4u) ? (afe->lock_samples / 2u) : 2u;
    if (afe->was_locked == 0u)
    {
        if ((q_err < afe->lock_tol) && (q_err > -afe->lock_tol) && (afe->pll.d_axis > 0.4f))
        {
            if (afe->lock_count < afe->lock_samples)
            {
                ++afe->lock_count;
            }
        }
        else
        {
            afe->lock_count = 0u;
        }
        out->locked = (afe->lock_count >= afe->lock_samples) ? 1u : 0u;
    }
    else
    {
        const dpc_f32_t unlock_tol = 1.5f * afe->lock_tol;
        if ((q_err < unlock_tol) && (q_err > -unlock_tol) && (afe->pll.d_axis > 0.25f))
        {
            afe->unlock_count = 0u;
            out->locked       = 1u;
        }
        else if (++afe->unlock_count >= unlock_thresh)
        {
            afe->lock_count   = 0u;
            afe->unlock_count = 0u;
            out->locked       = 0u;
        }
        else
        {
            out->locked = 1u;
        }
    }

    if (out->locked == 0u)
    {
        dpc_pi_reset_f32(&afe->vbus_pi, 0.0f);
        dpc_pi_reset_f32(&afe->id_pi, 0.0f);
        dpc_pi_reset_f32(&afe->iq_pi, 0.0f);
        afe->was_locked   = 0u;
        afe->unlock_count = 0u;
        afe->v_ref_track  = in->v_dc;
        return;
    }

    if (afe->was_locked == 0u)
    {
        afe->v_ref_track = in->v_dc;
        afe->was_locked  = 1u;
    }
    afe->v_ref_track = dpc_priv_afe_ramp(afe->v_ref_track, in->v_dc_ref, afe->v_ref_step);

    /* 2. 双向母线电压外环 PI → id_ref ∈ [-current_limit_regen, +current_limit_rect]。 */
    const dpc_f32_t err_v   = afe->v_ref_track - in->v_dc;
    const dpc_f32_t old_v_i = afe->vbus_pi.integ;
    dpc_f32_t       id_ref  = dpc_pi_run_f32(&afe->vbus_pi, err_v);
    if (id_ref > afe->current_limit_rect)
    {
        id_ref = afe->current_limit_rect;
        if (err_v > 0.0f)
        {
            afe->vbus_pi.integ = old_v_i;
        }
    }
    else if (id_ref < -afe->current_limit_regen)
    {
        id_ref = -afe->current_limit_regen;
        if (err_v < 0.0f)
        {
            afe->vbus_pi.integ = old_v_i;
        }
    }
    const dpc_f32_t iq_ref = dpc_priv_afe_clamp(in->iq_ref, -afe->iq_limit, afe->iq_limit);
    out->id_ref            = id_ref;

    /* 3. dq 解耦电流内环与 SVPWM 内切圆限幅（v_r = v_g ± ωL*i - u_pi）。 */
    dpc_sincos_f32_t trig;
    dpc_ab_f32_t     i_ab;
    dpc_dq_f32_t     vg_dq;
    dpc_trig_sincos_f32(out->theta, &trig);
    dpc_clarke_f32(&in->current, &i_ab);
    dpc_park_f32(&i_ab, &trig, &out->current_dq);
    dpc_park_f32(vg, &trig, &vg_dq);

    const dpc_f32_t err_d   = id_ref - out->current_dq.d;
    const dpc_f32_t err_q   = iq_ref - out->current_dq.q;
    const dpc_f32_t old_d_i = afe->id_pi.integ;
    const dpc_f32_t old_q_i = afe->iq_pi.integ;
    const dpc_f32_t u_d     = dpc_pi_run_f32(&afe->id_pi, err_d);
    const dpc_f32_t u_q     = dpc_pi_run_f32(&afe->iq_pi, err_q);

    dpc_f32_t v_rd = vg_dq.d + out->omega * afe->line_l * out->current_dq.q - u_d;
    dpc_f32_t v_rq = vg_dq.q - out->omega * afe->line_l * out->current_dq.d - u_q;

    const dpc_f32_t radius = 0.56f * in->v_dc;
    const dpc_f32_t sq     = v_rd * v_rd + v_rq * v_rq;
    if (sq > radius * radius)
    {
        const dpc_f32_t scale = radius * dpc_port_rsqrt_f32(sq);
        if (err_d * v_rd < 0.0f)
        {
            afe->id_pi.integ = old_d_i;
        }
        if (err_q * v_rq < 0.0f)
        {
            afe->iq_pi.integ = old_q_i;
        }
        v_rd *= scale;
        v_rq *= scale;
    }

    /* 4. 逆 Park 变换 + L2 SVPWM 生成两电平三相桥臂占空比。 */
    const dpc_f32_t    inv_vdc = 1.0f / in->v_dc;
    const dpc_dq_f32_t u_dq    = {v_rd * inv_vdc, v_rq * inv_vdc};
    dpc_ab_f32_t       u_ab;
    dpc_park_inv_f32(&u_dq, &trig, &u_ab);
    dpc_svpwm_run_f32(&u_ab, afe->guard, &out->duty_abc);

    out->active_p     = 1.5f * (vg_dq.d * out->current_dq.d + vg_dq.q * out->current_dq.q);
    out->reactive_q   = 1.5f * (vg_dq.q * out->current_dq.d - vg_dq.d * out->current_dq.q);
    out->regen_active = (out->active_p < 0.0f) ? 1u : 0u;

    if (dpc_isfinite_f32(out->duty_abc.a) && dpc_isfinite_f32(out->duty_abc.b) &&
        dpc_isfinite_f32(out->duty_abc.c) && dpc_isfinite_f32(out->active_p) &&
        dpc_isfinite_f32(out->reactive_q))
    {
        out->pwm_enable = 1u;
    }
    else
    {
        dpc_fault_set(&afe->fault, DPC_FAULT_NUMERIC);
    }
}

/** @brief 三相双向 AFE 快环单拍执行（SRF-PLL + 双向母线外环 + dq 解耦 + SVPWM）。
 *  @details
 *    阶段 1：默认安全封波输出，检查句柄、使能合法性、母线过欠压与三相电感过流；
 *    阶段 2：校验电网正序电压幅值处于 [grid_min, grid_max] 安全窗；
 *    阶段 3：执行 SRF-PLL 锁相、双向母线电压外环（支持负 id_ref 能量回馈）、dq 解耦内环
 *           与 L2 SVPWM 调制，并实时上报有功/无功功率与 regen_active 回馈标志。
 *  @param[in,out] afe 已初始化的 AFE 控制器实例（单写者）。
 *  @param[in]     in  本拍三相网压、三相输入电流、直流母线、目标电压、无功设定与互锁使能。
 *  @param[out]    out 完全覆写的三相 SVPWM 占空比、dq 电流、功率流、PWM 许可与故障位。
 *  @note 快环 ISR 调用；预充接触器、上下管硬件死区与过流快断须由外部硬件与 BSP 保障。
 */
void dpc_afe_3ph_fast_step_f32(dpc_afe_3ph_f32_t *afe, const dpc_afe_3ph_in_f32_t *in, dpc_afe_3ph_out_f32_t *out)
{
    static const dpc_afe_3ph_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((afe == NULL) || (afe->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        afe->armed = 1u;
        dpc_fault_set(&afe->fault, DPC_FAULT_INPUT);
        out->faults = afe->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_afe_reset(afe);
        afe->armed  = 0u;
        out->faults = afe->fault.active;
        return;
    }

    afe->armed = 1u;
    dpc_fault_set(&afe->fault, dpc_priv_afe_check(afe, in));
    if (afe->fault.active == 0u)
    {
        dpc_ab_f32_t vg;
        dpc_clarke_f32(&in->grid_v, &vg);
        const dpc_f32_t sq = vg.alpha * vg.alpha + vg.beta * vg.beta;
        if (sq < afe->grid_min * afe->grid_min)
        {
            dpc_fault_set(&afe->fault, DPC_FAULT_BUS);
        }
        else if (sq > afe->grid_max * afe->grid_max)
        {
            dpc_fault_set(&afe->fault, DPC_FAULT_OVERVOLTAGE);
        }
        else
        {
            dpc_priv_afe_run(afe, in, &vg, out);
            if (afe->fault.active != 0u)
            {
                *out = off;
            }
        }
    }
    out->faults = afe->fault.active;
}

/** @brief 停机确认（armed==0）后清除 AFE 故障锁存并复位 PLL 与三套 PI。
 *  @param[in,out] afe 已初始化的 AFE 控制器实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_afe_3ph_clear_f32(dpc_afe_3ph_f32_t *afe)
{
    if (afe == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((afe->ready == 0u) || (afe->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_afe_reset(afe);
    dpc_fault_clear(&afe->fault, UINT32_MAX);
    return DPC_OK;
}
