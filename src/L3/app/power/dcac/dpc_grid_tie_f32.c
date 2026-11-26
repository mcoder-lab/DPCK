/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_grid_tie_f32.c
 *  @brief 三相 LCL 并网逆变器控制实现：SRF-PLL、LVRT/HVRT 无功优先、有源阻尼与 SVPWM。
 *  @details
 *    控制框图：
 *      1. SRF-PLL 锁相（含失锁滞回防抖，保障 LVRT 瞬间相角跳变不误脱网）；
 *      2. 故障穿越无功优先：电网跌落（<0.9Un）/骤升（>1.1Un）优先注入无功 iq，
 *         有功电流容量按欧氏圆 Id_max = sqrt(I_lim^2 - Iq^2) 动态分配；
 *      3. dq 解耦电流内环：v_dq = vg_dq + PI(i_ref - i) ∓ ωL*i_qd - R_damp*i_cap_dq，
 *         超电压圆按轴同向抗饱和，归一化后送 SVPWM 输出三相占空比。
 */
#include "L3/app/power/dcac/dpc_grid_tie_f32.h"
#include "L0/core/dpc_finite.h"

/* ============================================================================
 * 1. 参数校验、初始化与复位
 * ============================================================================ */
#include <stddef.h>

static uint32_t dpc_priv_grid_finite(const dpc_grid_tie_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->grid_nominal) &&
                      dpc_isfinite_f32(cfg->grid_min) && dpc_isfinite_f32(cfg->grid_max) &&
                      dpc_isfinite_f32(cfg->bus_min) && dpc_isfinite_f32(cfg->bus_trip) &&
                      dpc_isfinite_f32(cfg->current_trip) && dpc_isfinite_f32(cfg->current_limit) &&
                      dpc_isfinite_f32(cfg->reference_slew) && dpc_isfinite_f32(cfg->filter_l) &&
                      dpc_isfinite_f32(cfg->active_damping) && dpc_isfinite_f32(cfg->ride_reactive) &&
                      dpc_isfinite_f32(cfg->duty_guard) && dpc_isfinite_f32(cfg->lock_tol));
}

dpc_status_t dpc_grid_tie_init_f32(dpc_grid_tie_f32_t *grid, const dpc_grid_tie_cfg_f32_t *cfg)
{
    if (grid == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_grid_tie_f32_t empty = {0};
    *grid                                 = empty;
    if ((cfg == NULL) || !dpc_priv_grid_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->grid_nominal < 1.0f) || (cfg->grid_nominal > 1000.0f) ||
        (cfg->grid_min < 0.5f * cfg->grid_nominal) || (cfg->grid_min >= cfg->grid_nominal) ||
        (cfg->grid_max <= cfg->grid_nominal) || (cfg->grid_max > 1.5f * cfg->grid_nominal) ||
        (cfg->bus_min < 1.8f * cfg->grid_nominal) || (cfg->bus_trip <= cfg->bus_min) || (cfg->bus_trip > 1.0e6f) ||
        (cfg->current_limit <= 0.0f) || (cfg->current_trip <= cfg->current_limit) || (cfg->current_trip > 1.0e4f) ||
        (cfg->reference_slew <= 0.0f) || (cfg->reference_slew > 1.0e6f) || (cfg->filter_l < 1.0e-6f) ||
        (cfg->filter_l > 1.0f) || (cfg->active_damping < 0.0f) || (cfg->active_damping > 1000.0f) ||
        (cfg->ride_reactive < 0.0f) || (cfg->ride_reactive > 100.0f) || (cfg->duty_guard < 0.0f) ||
        (cfg->duty_guard > 0.1f) || (cfg->lock_tol < 0.005f) || (cfg->lock_tol > 0.2f) || (cfg->lock_samples < 10u) ||
        (cfg->lock_samples > 20000u) || (cfg->pll.ts < cfg->ts) || (cfg->pll.ts > cfg->ts) || (cfg->d.ts < cfg->ts) ||
        (cfg->d.ts > cfg->ts) || (cfg->q.ts < cfg->ts) || (cfg->q.ts > cfg->ts) || (cfg->d.kp > 1.0e6f) ||
        (cfg->d.ki > 1.0e6f) || (cfg->q.kp > 1.0e6f) || (cfg->q.ki > 1.0e6f) ||
        (dpc_srf_pll_init_f32(&grid->pll, &cfg->pll) != DPC_OK) || (dpc_pi_init_f32(&grid->d, &cfg->d) != DPC_OK) ||
        (dpc_pi_init_f32(&grid->q, &cfg->q) != DPC_OK))
    {
        *grid = empty;
        return DPC_ERR_RANGE;
    }
    grid->inv_grid      = 1.0f / cfg->grid_nominal;
    grid->grid_nominal  = cfg->grid_nominal;
    grid->grid_min      = cfg->grid_min;
    grid->grid_max      = cfg->grid_max;
    grid->bus_min       = cfg->bus_min;
    grid->bus_trip      = cfg->bus_trip;
    grid->current_trip  = cfg->current_trip;
    grid->current_limit = cfg->current_limit;
    grid->ref_step      = cfg->reference_slew * cfg->ts;
    grid->filter_l      = cfg->filter_l;
    grid->damping       = cfg->active_damping;
    grid->reactive      = cfg->ride_reactive;
    grid->guard         = cfg->duty_guard;
    grid->lock_tol      = cfg->lock_tol;
    grid->lock_samples  = cfg->lock_samples;
    grid->ready         = 1u;
    return DPC_OK;
}

static void dpc_priv_grid_reset(dpc_grid_tie_f32_t *grid)
{
    grid->lock_count   = 0u;
    grid->unlock_count = 0u;
    grid->was_locked   = 0u;
    grid->d_ref        = 0.0f;
    grid->q_ref        = 0.0f;
    dpc_pi_reset_f32(&grid->d, 0.0f);
    dpc_pi_reset_f32(&grid->q, 0.0f);
    dpc_pi_reset_f32(&grid->pll.loop, 0.0f);
    grid->pll.theta = 0.0f;
    grid->pll.omega = grid->pll.omega_nom;
}

/* ============================================================================
 * 2. 电网/母线/过流保护与 SRF-PLL + LVRT/HVRT + LCL 有源阻尼核心步进
 * ============================================================================ */

static uint32_t dpc_priv_grid_sample(const dpc_grid_tie_f32_t *grid, const dpc_grid_tie_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->grid_valid != 1u) || (in->interlock_ok != 1u) ||
        !dpc_isfinite_f32(in->grid_v.a) || !dpc_isfinite_f32(in->grid_v.b) || !dpc_isfinite_f32(in->grid_v.c) ||
        !dpc_isfinite_f32(in->current.a) || !dpc_isfinite_f32(in->current.b) || !dpc_isfinite_f32(in->current.c) ||
        !dpc_isfinite_f32(in->capacitor_i.a) || !dpc_isfinite_f32(in->capacitor_i.b) ||
        !dpc_isfinite_f32(in->capacitor_i.c) || !dpc_isfinite_f32(in->vbus) || !dpc_isfinite_f32(in->id_ref) ||
        !dpc_isfinite_f32(in->iq_ref))
    {
        return DPC_FAULT_INPUT;
    }
    /* 在 Clarke 前限幅，避免巨大但仍有限的 ADC 噪声使平方在 FP trap 下溢出。 */
    if ((in->grid_v.a > 1500.0f) || (in->grid_v.a < -1500.0f) || (in->grid_v.b > 1500.0f) ||
        (in->grid_v.b < -1500.0f) || (in->grid_v.c > 1500.0f) || (in->grid_v.c < -1500.0f))
    {
        return DPC_FAULT_BUS;
    }
    /* LCL 电容电流也必须有界；不能让异常 ADC 值进入阻尼乘法。 */
    if ((in->capacitor_i.a >= grid->current_trip) || (in->capacitor_i.a <= -grid->current_trip) ||
        (in->capacitor_i.b >= grid->current_trip) || (in->capacitor_i.b <= -grid->current_trip) ||
        (in->capacitor_i.c >= grid->current_trip) || (in->capacitor_i.c <= -grid->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->vbus < grid->bus_min) || (in->vbus >= grid->bus_trip))
    {
        return DPC_FAULT_BUS;
    }
    if ((in->current.a >= grid->current_trip) || (in->current.a <= -grid->current_trip) ||
        (in->current.b >= grid->current_trip) || (in->current.b <= -grid->current_trip) ||
        (in->current.c >= grid->current_trip) || (in->current.c <= -grid->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->id_ref > grid->current_limit) || (in->id_ref < -grid->current_limit) ||
        (in->iq_ref > grid->current_limit) || (in->iq_ref < -grid->current_limit))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

static dpc_f32_t dpc_priv_grid_ramp(dpc_f32_t previous, dpc_f32_t target, dpc_f32_t step)
{
    const dpc_f32_t diff = target - previous;
    if (diff > step)
    {
        return previous + step;
    }
    if (diff < -step)
    {
        return previous - step;
    }
    return target;
}

static void dpc_priv_grid_run(dpc_grid_tie_f32_t *grid, const dpc_grid_tie_in_f32_t *in, const dpc_ab_f32_t *vg,
                              dpc_f32_t peak, dpc_grid_tie_out_f32_t *out)
{
    const dpc_ab_f32_t normalized = {vg->alpha * grid->inv_grid, vg->beta * grid->inv_grid};
    out->theta                    = dpc_srf_pll_run_f32(&grid->pll, &normalized);
    out->omega                    = grid->pll.omega;
    /* PLL 锁相滞回防抖：锁定后放宽失锁门限至 1.5*lock_tol 并要求连续多拍超限，
     * 防止低电压穿越（LVRT）瞬间相角跳变导致单拍误脱网并清空电流环积分器。
     */
    const dpc_f32_t q_error       = grid->pll.q_error;
    const uint32_t  unlock_thresh = (grid->lock_samples >= 4u) ? (grid->lock_samples / 2u) : 2u;
    if (grid->was_locked == 0u)
    {
        if ((q_error < grid->lock_tol) && (q_error > -grid->lock_tol) && (grid->pll.d_axis > 0.4f))
        {
            if (grid->lock_count < grid->lock_samples)
            {
                ++grid->lock_count;
            }
        }
        else
        {
            grid->lock_count = 0u;
        }
        out->locked = (grid->lock_count >= grid->lock_samples) ? 1u : 0u;
    }
    else
    {
        const dpc_f32_t unlock_tol = 1.5f * grid->lock_tol;
        if ((q_error < unlock_tol) && (q_error > -unlock_tol) && (grid->pll.d_axis > 0.25f))
        {
            grid->unlock_count = 0u;
            out->locked        = 1u;
        }
        else
        {
            ++grid->unlock_count;
            if (grid->unlock_count >= unlock_thresh)
            {
                grid->lock_count   = 0u;
                grid->unlock_count = 0u;
                out->locked        = 0u;
            }
            else
            {
                out->locked = 1u;
            }
        }
    }
    if (out->locked == 0u)
    {
        dpc_pi_reset_f32(&grid->d, 0.0f);
        dpc_pi_reset_f32(&grid->q, 0.0f);
        grid->d_ref        = 0.0f;
        grid->q_ref        = 0.0f;
        grid->was_locked   = 0u;
        grid->unlock_count = 0u;
        return;
    }
    grid->was_locked = 1u;

    dpc_sincos_f32_t trig;
    dpc_ab_f32_t     measured;
    dpc_ab_f32_t     capacitor;
    dpc_dq_f32_t     vg_dq;
    dpc_dq_f32_t     cap_dq;
    dpc_trig_sincos_f32(out->theta, &trig);
    dpc_clarke_f32(&in->current, &measured);
    dpc_clarke_f32(&in->capacitor_i, &capacitor);
    dpc_park_f32(&measured, &trig, &out->current);
    dpc_park_f32(&capacitor, &trig, &cap_dq);
    dpc_park_f32(vg, &trig, &vg_dq);
    dpc_f32_t q_request = in->iq_ref;
    if (peak < 0.9f * grid->grid_nominal)
    {
        q_request      = -grid->reactive * (grid->grid_nominal - peak);
        out->ride_mode = 1u;
    }
    else if (peak > 1.1f * grid->grid_nominal)
    {
        q_request      = grid->reactive * (peak - grid->grid_nominal);
        out->ride_mode = 2u;
    }
    if (q_request > grid->current_limit)
    {
        q_request = grid->current_limit;
    }
    else if (q_request < -grid->current_limit)
    {
        q_request = -grid->current_limit;
    }
    /* 无功优先下的有功电流欧氏圆余量：Id_max = sqrt(I_lim^2 - Iq^2)，较菱形范数提升至多 29.3% 有功输出能力。 */
    const dpc_f32_t rem_sq     = grid->current_limit * grid->current_limit - q_request * q_request;
    const dpc_f32_t d_capacity = (rem_sq > 0.0f) ? (rem_sq * dpc_port_rsqrt_f32(rem_sq)) : 0.0f;
    dpc_f32_t       d_request  = in->id_ref;
    if (d_request > d_capacity)
    {
        d_request = d_capacity;
    }
    else if (d_request < -d_capacity)
    {
        d_request = -d_capacity;
    }
    grid->d_ref           = dpc_priv_grid_ramp(grid->d_ref, d_request, grid->ref_step);
    grid->q_ref           = dpc_priv_grid_ramp(grid->q_ref, q_request, grid->ref_step);
    const dpc_f32_t err_d = grid->d_ref - out->current.d;
    const dpc_f32_t err_q = grid->q_ref - out->current.q;
    const dpc_f32_t old_d = grid->d.integ;
    const dpc_f32_t old_q = grid->q.integ;
    dpc_f32_t       vd    = vg_dq.d + dpc_pi_run_f32(&grid->d, err_d) - out->omega * grid->filter_l * out->current.q -
                   grid->damping * cap_dq.d;
    dpc_f32_t vq = vg_dq.q + dpc_pi_run_f32(&grid->q, err_q) + out->omega * grid->filter_l * out->current.d -
                   grid->damping * cap_dq.q;
    const dpc_f32_t radius = 0.54f * in->vbus;
    const dpc_f32_t square = vd * vd + vq * vq;
    if (square > radius * radius)
    {
        const dpc_f32_t scale = radius * dpc_port_rsqrt_f32(square);
        if (err_d * vd > 0.0f)
        {
            grid->d.integ = old_d;
        }
        if (err_q * vq > 0.0f)
        {
            grid->q.integ = old_q;
        }
        vd *= scale;
        vq *= scale;
    }
    out->voltage.d = vd;
    out->voltage.q = vq;
    /* 同拍电压归一化只做一次除法；避免两个 d/q 轴分别调用慢速软件除法。 */
    const dpc_f32_t    inv_bus            = 1.0f / in->vbus;
    const dpc_dq_f32_t normalized_voltage = {vd * inv_bus, vq * inv_bus};
    dpc_park_inv_f32(&normalized_voltage, &trig, &measured);
    dpc_svpwm_run_f32(&measured, grid->guard, &out->duty);
    out->active_p   = 1.5f * (vg_dq.d * out->current.d + vg_dq.q * out->current.q);
    out->reactive_q = 1.5f * (vg_dq.q * out->current.d - vg_dq.d * out->current.q);
    if (dpc_isfinite_f32(out->duty.a) && dpc_isfinite_f32(out->duty.b) && dpc_isfinite_f32(out->duty.c) &&
        dpc_isfinite_f32(out->active_p) && dpc_isfinite_f32(out->reactive_q))
    {
        out->pwm_enable = 1u;
    }
    else
    {
        dpc_fault_set(&grid->fault, DPC_FAULT_NUMERIC);
    }
}

/* ============================================================================
 * 3. 对外快环入口与故障清除
 * ============================================================================ */

void dpc_grid_tie_fast_step_f32(dpc_grid_tie_f32_t *grid, const dpc_grid_tie_in_f32_t *in, dpc_grid_tie_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_grid_tie_out_f32_t off = {0};
    *out                                    = off;
    if ((grid == NULL) || (grid->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        /* 输入缺失或使能非法时，必须在明确观察到停机后才能清故障。 */
        grid->armed = 1u;
        dpc_fault_set(&grid->fault, DPC_FAULT_INPUT);
    }
    else if (in->enable == 0u)
    {
        dpc_priv_grid_reset(grid);
        grid->armed = 0u;
    }
    else
    {
        grid->armed = 1u;
        dpc_fault_set(&grid->fault, dpc_priv_grid_sample(grid, in));
        if (grid->fault.active == 0u)
        {
            dpc_ab_f32_t vg;
            dpc_clarke_f32(&in->grid_v, &vg);
            const dpc_f32_t square = vg.alpha * vg.alpha + vg.beta * vg.beta;
            if (square < grid->grid_min * grid->grid_min)
            {
                dpc_fault_set(&grid->fault, DPC_FAULT_BUS);
            }
            else if (square > grid->grid_max * grid->grid_max)
            {
                dpc_fault_set(&grid->fault, DPC_FAULT_OVERVOLTAGE);
            }
            else
            {
                const dpc_f32_t peak = dpc_port_sqrt_f32(square);
                dpc_priv_grid_run(grid, in, &vg, peak, out);
                if (grid->fault.active != 0u)
                {
                    *out = off;
                }
            }
        }
    }
    out->faults = grid->fault.active;
}

dpc_status_t dpc_grid_tie_clear_f32(dpc_grid_tie_f32_t *grid)
{
    if (grid == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((grid->ready == 0u) || (grid->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_grid_reset(grid);
    dpc_fault_clear(&grid->fault, UINT32_MAX);
    return DPC_OK;
}
