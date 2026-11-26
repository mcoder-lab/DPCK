/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_vienna_pfc_f32.c
 *  @brief 三相三电平 Vienna 整流器实现：SRF-PLL、总压外环、中点平衡零序注入与 dq 电流环。
 *  @details
 *    控制框图：
 *      1. SRF-PLL 锁相（带滞回失锁防抖），锁定后以实测总母线 v_dc 为起点斜坡跟踪 v_dc_ref；
 *      2. 总母线电压外环 PI 输出单向整流有功电流参考 id_ref ∈ [0, current_limit]；
 *      3. dq 解耦电流内环：v_r = v_g ± ωL*i - u_pi，超电压圆时按误差方向逐轴冻结积分；
 *      4. 中点平衡：PI(v_dc_neg - v_dc_pos) 生成零序 m_np（轻载冻结防饱和），
 *         叠加 min-max 零序后得双向开关占空比 d_sw = 1 - |m|。
 */
#include "L3/app/power/pfc/dpc_vienna_pfc_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 内部辅助：浮点区间钳位 [lo, hi]。 */
static dpc_f32_t dpc_priv_vn_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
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

static dpc_f32_t dpc_priv_vn_abs(dpc_f32_t x)
{
    return (x < 0.0f) ? -x : x;
}

static dpc_f32_t dpc_priv_vn_ramp(dpc_f32_t prev, dpc_f32_t target, dpc_f32_t step)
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

static uint32_t dpc_priv_vn_cfg_finite(const dpc_vienna_pfc_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->grid_nominal) &&
                      dpc_isfinite_f32(cfg->grid_min) && dpc_isfinite_f32(cfg->grid_max) &&
                      dpc_isfinite_f32(cfg->bus_min) && dpc_isfinite_f32(cfg->bus_trip) &&
                      dpc_isfinite_f32(cfg->half_bus_trip) && dpc_isfinite_f32(cfg->np_imbalance_trip) &&
                      dpc_isfinite_f32(cfg->np_inject_limit) && dpc_isfinite_f32(cfg->current_limit) &&
                      dpc_isfinite_f32(cfg->iq_limit) && dpc_isfinite_f32(cfg->current_trip) &&
                      dpc_isfinite_f32(cfg->v_ref_slew) && dpc_isfinite_f32(cfg->boost_l) &&
                      dpc_isfinite_f32(cfg->duty_guard) && dpc_isfinite_f32(cfg->lock_tol));
}

static void dpc_priv_vn_reset(dpc_vienna_pfc_f32_t *vienna)
{
    dpc_pi_reset_f32(&vienna->vbus_pi, 0.0f);
    dpc_pi_reset_f32(&vienna->np_pi, 0.0f);
    dpc_pi_reset_f32(&vienna->id_pi, 0.0f);
    dpc_pi_reset_f32(&vienna->iq_pi, 0.0f);
    dpc_pi_reset_f32(&vienna->pll.loop, 0.0f);
    vienna->pll.theta   = 0.0f;
    vienna->pll.omega   = vienna->pll.omega_nom;
    vienna->lock_count   = 0u;
    vienna->unlock_count = 0u;
    vienna->was_locked   = 0u;
    vienna->v_ref_track = vienna->bus_min;
}

/** @brief 初始化三相三电平 Vienna 整流器（SRF-PLL、总压外环、中点平衡与 dq 电流内环）。
 *  @details 校验电网窗、分裂母线上下半压/失衡门限、零序注入上限及 4 个 PI 参数；失败清零实例。
 *  @param[out] vienna Vienna 整流器实例指针（不可为 NULL）。
 *  @param[in]  cfg    配置结构体（含总母线/半母线/中点失衡阈值、升压电感、PLL 与 4 套 PI）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；Vienna 为单向整流拓扑，输出有功电流参考 id_ref 严格非负。
 */
dpc_status_t dpc_vienna_pfc_init_f32(dpc_vienna_pfc_f32_t *vienna, const dpc_vienna_pfc_cfg_f32_t *cfg)
{
    static const dpc_vienna_pfc_f32_t empty = {0};
    if (vienna == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *vienna = empty;
    if ((cfg == NULL) || !dpc_priv_vn_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->grid_nominal < 10.0f) || (cfg->grid_nominal > 1000.0f) ||
        (cfg->grid_min < 0.5f * cfg->grid_nominal) || (cfg->grid_min >= cfg->grid_nominal) ||
        (cfg->grid_max <= cfg->grid_nominal) || (cfg->grid_max > 1.5f * cfg->grid_nominal) ||
        (cfg->bus_min < 1.75f * cfg->grid_nominal) || (cfg->bus_trip <= cfg->bus_min) || (cfg->bus_trip > 3000.0f) ||
        (cfg->half_bus_trip <= 0.5f * cfg->bus_min) || (cfg->half_bus_trip > cfg->bus_trip) ||
        (cfg->np_imbalance_trip <= 0.0f) || (cfg->np_imbalance_trip >= 0.5f * cfg->bus_trip) ||
        (cfg->np_inject_limit < 0.0f) || (cfg->np_inject_limit > 0.35f) || (cfg->current_limit <= 0.0f) ||
        (cfg->iq_limit < 0.0f) || (cfg->iq_limit > 0.5f * cfg->current_limit) ||
        (cfg->current_trip <= cfg->current_limit) || (cfg->current_trip > 1.0e4f) || (cfg->v_ref_slew <= 0.0f) ||
        (cfg->v_ref_slew > 1.0e6f) || (cfg->boost_l < 1.0e-6f) || (cfg->boost_l > 1.0f) || (cfg->duty_guard < 0.0f) ||
        (cfg->duty_guard > 0.1f) || (cfg->lock_tol < 0.005f) || (cfg->lock_tol > 0.2f) || (cfg->lock_samples < 10u) ||
        (cfg->lock_samples > 20000u) || (cfg->pll.ts < cfg->ts) || (cfg->pll.ts > cfg->ts) ||
        (cfg->vbus_pi.ts < cfg->ts) || (cfg->vbus_pi.ts > cfg->ts) || (cfg->np_pi.ts < cfg->ts) ||
        (cfg->np_pi.ts > cfg->ts) || (cfg->id_pi.ts < cfg->ts) || (cfg->id_pi.ts > cfg->ts) ||
        (cfg->iq_pi.ts < cfg->ts) || (cfg->iq_pi.ts > cfg->ts) || (cfg->vbus_pi.kp > 1.0e6f) ||
        (cfg->vbus_pi.ki > 1.0e6f) || (cfg->np_pi.kp > 1.0e6f) || (cfg->np_pi.ki > 1.0e6f) ||
        (cfg->id_pi.kp > 1.0e6f) || (cfg->id_pi.ki > 1.0e6f) || (cfg->iq_pi.kp > 1.0e6f) ||
        (cfg->iq_pi.ki > 1.0e6f) ||
        (dpc_srf_pll_init_f32(&vienna->pll, &cfg->pll) != DPC_OK) ||
        (dpc_pi_init_f32(&vienna->vbus_pi, &cfg->vbus_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&vienna->np_pi, &cfg->np_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&vienna->id_pi, &cfg->id_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&vienna->iq_pi, &cfg->iq_pi) != DPC_OK))
    {
        *vienna = empty;
        return DPC_ERR_RANGE;
    }

    vienna->inv_grid          = 1.0f / cfg->grid_nominal;
    vienna->grid_min          = cfg->grid_min;
    vienna->grid_max          = cfg->grid_max;
    vienna->bus_min           = cfg->bus_min;
    vienna->bus_trip          = cfg->bus_trip;
    vienna->half_bus_trip     = cfg->half_bus_trip;
    vienna->np_imbalance_trip = cfg->np_imbalance_trip;
    vienna->np_inject_limit   = cfg->np_inject_limit;
    vienna->current_limit     = cfg->current_limit;
    vienna->iq_limit          = cfg->iq_limit;
    vienna->current_trip      = cfg->current_trip;
    vienna->v_ref_step        = cfg->v_ref_slew * cfg->ts;
    vienna->boost_l           = cfg->boost_l;
    vienna->guard             = cfg->duty_guard;
    vienna->lock_tol          = cfg->lock_tol;
    vienna->lock_samples      = cfg->lock_samples;
    dpc_priv_vn_reset(vienna);
    vienna->ready = 1u;
    return DPC_OK;
}

/* 内部辅助：校验采样/互锁/电网有效及上下半母线过压、中点失衡与三相输入过流保护。 */
static uint32_t dpc_priv_vn_check(const dpc_vienna_pfc_f32_t *vienna, const dpc_vienna_pfc_in_f32_t *in,
                                  dpc_f32_t *v_dc_out)
{
    if ((in->sample_valid != 1u) || (in->grid_valid != 1u) || (in->interlock_ok != 1u) ||
        !dpc_isfinite_f32(in->grid_v.a) || !dpc_isfinite_f32(in->grid_v.b) || !dpc_isfinite_f32(in->grid_v.c) ||
        !dpc_isfinite_f32(in->current.a) || !dpc_isfinite_f32(in->current.b) || !dpc_isfinite_f32(in->current.c) ||
        !dpc_isfinite_f32(in->v_dc_pos) || !dpc_isfinite_f32(in->v_dc_neg) || !dpc_isfinite_f32(in->v_dc_ref) ||
        !dpc_isfinite_f32(in->iq_ref))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->grid_v.a > 1500.0f) || (in->grid_v.a < -1500.0f) || (in->grid_v.b > 1500.0f) ||
        (in->grid_v.b < -1500.0f) || (in->grid_v.c > 1500.0f) || (in->grid_v.c < -1500.0f))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->v_dc_pos < 0.0f) || (in->v_dc_neg < 0.0f))
    {
        return DPC_FAULT_BUS;
    }
    const dpc_f32_t v_dc = in->v_dc_pos + in->v_dc_neg;
    *v_dc_out            = v_dc;
    if ((in->v_dc_pos >= vienna->half_bus_trip) || (in->v_dc_neg >= vienna->half_bus_trip) ||
        (v_dc >= vienna->bus_trip))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if (v_dc < vienna->bus_min)
    {
        return DPC_FAULT_BUS;
    }
    if (dpc_priv_vn_abs(in->v_dc_pos - in->v_dc_neg) >= vienna->np_imbalance_trip)
    {
        return DPC_FAULT_BUS;
    }
    if ((in->current.a >= vienna->current_trip) || (in->current.a <= -vienna->current_trip) ||
        (in->current.b >= vienna->current_trip) || (in->current.b <= -vienna->current_trip) ||
        (in->current.c >= vienna->current_trip) || (in->current.c <= -vienna->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->v_dc_ref < vienna->bus_min) || (in->v_dc_ref >= vienna->bus_trip))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

static void dpc_priv_vn_run(dpc_vienna_pfc_f32_t *vienna, const dpc_vienna_pfc_in_f32_t *in, const dpc_ab_f32_t *vg,
                            dpc_f32_t v_dc, dpc_vienna_pfc_out_f32_t *out)
{
    const dpc_ab_f32_t norm_vg = {vg->alpha * vienna->inv_grid, vg->beta * vienna->inv_grid};
    out->theta                 = dpc_srf_pll_run_f32(&vienna->pll, &norm_vg);
    out->omega                 = vienna->pll.omega;
    out->v_dc                  = v_dc;
    out->v_np_err              = in->v_dc_pos - in->v_dc_neg;

    /* PLL 锁相滞回防抖：锁定前严格满足 lock_tol 连续 lock_samples 拍；
     * 锁定后放宽失锁门限至 1.5*lock_tol 并要求连续多拍超限才判失锁，避免单拍噪声清零全部 PI 积分器。
     */
    const dpc_f32_t q_err         = vienna->pll.q_error;
    const uint32_t  unlock_thresh = (vienna->lock_samples >= 4u) ? (vienna->lock_samples / 2u) : 2u;
    if (vienna->was_locked == 0u)
    {
        if ((q_err < vienna->lock_tol) && (q_err > -vienna->lock_tol) && (vienna->pll.d_axis > 0.4f))
        {
            if (vienna->lock_count < vienna->lock_samples)
            {
                ++vienna->lock_count;
            }
        }
        else
        {
            vienna->lock_count = 0u;
        }
        out->locked = (vienna->lock_count >= vienna->lock_samples) ? 1u : 0u;
    }
    else
    {
        const dpc_f32_t unlock_tol = 1.5f * vienna->lock_tol;
        if ((q_err < unlock_tol) && (q_err > -unlock_tol) && (vienna->pll.d_axis > 0.25f))
        {
            vienna->unlock_count = 0u;
            out->locked          = 1u;
        }
        else
        {
            ++vienna->unlock_count;
            if (vienna->unlock_count >= unlock_thresh)
            {
                vienna->lock_count   = 0u;
                vienna->unlock_count = 0u;
                out->locked          = 0u;
            }
            else
            {
                out->locked = 1u;
            }
        }
    }
    if (out->locked == 0u)
    {
        dpc_pi_reset_f32(&vienna->vbus_pi, 0.0f);
        dpc_pi_reset_f32(&vienna->np_pi, 0.0f);
        dpc_pi_reset_f32(&vienna->id_pi, 0.0f);
        dpc_pi_reset_f32(&vienna->iq_pi, 0.0f);
        vienna->was_locked   = 0u;
        vienna->unlock_count = 0u;
        vienna->v_ref_track  = v_dc;
        return;
    }

    if (vienna->was_locked == 0u)
    {
        vienna->v_ref_track = v_dc;
        vienna->was_locked  = 1u;
    }
    vienna->v_ref_track = dpc_priv_vn_ramp(vienna->v_ref_track, in->v_dc_ref, vienna->v_ref_step);

    /* 1. 外环总母线电压 PI → 单向整流有功电流参考 id_ref ∈ [0, current_limit]。 */
    const dpc_f32_t err_v   = vienna->v_ref_track - v_dc;
    const dpc_f32_t old_v_i = vienna->vbus_pi.integ;
    dpc_f32_t       id_ref  = dpc_pi_run_f32(&vienna->vbus_pi, err_v);
    if (id_ref > vienna->current_limit)
    {
        id_ref = vienna->current_limit;
        if (err_v > 0.0f)
        {
            vienna->vbus_pi.integ = old_v_i;
        }
    }
    else if (id_ref < 0.0f)
    {
        id_ref = 0.0f;
        if (err_v < 0.0f)
        {
            vienna->vbus_pi.integ = old_v_i;
        }
    }
    const dpc_f32_t iq_ref = dpc_priv_vn_clamp(in->iq_ref, -vienna->iq_limit, vienna->iq_limit);
    out->id_ref            = id_ref;

    /* 2. dq 变换与整流器解耦电流内环（流入整流器为正：v_r = v_g ± ωL*i - u_pi）。 */
    dpc_sincos_f32_t trig;
    dpc_ab_f32_t     i_ab;
    dpc_dq_f32_t     vg_dq;
    dpc_trig_sincos_f32(out->theta, &trig);
    dpc_clarke_f32(&in->current, &i_ab);
    dpc_park_f32(&i_ab, &trig, &out->current_dq);
    dpc_park_f32(vg, &trig, &vg_dq);

    const dpc_f32_t err_d   = id_ref - out->current_dq.d;
    const dpc_f32_t err_q   = iq_ref - out->current_dq.q;
    const dpc_f32_t old_d_i = vienna->id_pi.integ;
    const dpc_f32_t old_q_i = vienna->iq_pi.integ;
    const dpc_f32_t u_d     = dpc_pi_run_f32(&vienna->id_pi, err_d);
    const dpc_f32_t u_q     = dpc_pi_run_f32(&vienna->iq_pi, err_q);

    dpc_f32_t v_rd = vg_dq.d + out->omega * vienna->boost_l * out->current_dq.q - u_d;
    dpc_f32_t v_rq = vg_dq.q - out->omega * vienna->boost_l * out->current_dq.d - u_q;

    const dpc_f32_t radius = 0.56f * v_dc;
    const dpc_f32_t sq     = v_rd * v_rd + v_rq * v_rq;
    if (sq > radius * radius)
    {
        /* 电压圆按比例缩放；因 v_r = v_g ± ωLi - u_pi 为负号，仅在 err * v_r < 0（向圆外推）时冻结该轴积分。 */
        const dpc_f32_t scale = radius * dpc_port_rsqrt_f32(sq);
        if (err_d * v_rd < 0.0f)
        {
            vienna->id_pi.integ = old_d_i;
        }
        if (err_q * v_rq < 0.0f)
        {
            vienna->iq_pi.integ = old_q_i;
        }
        v_rd *= scale;
        v_rq *= scale;
    }

    /* 3. 反变换至三相调制波，叠加 min-max 零序与分裂母线中点平衡零序注入。 */
    const dpc_f32_t    inv_half_dc = 2.0f / v_dc;
    const dpc_dq_f32_t m_dq        = {v_rd * inv_half_dc, v_rq * inv_half_dc};
    dpc_ab_f32_t       m_ab;
    dpc_abc_f32_t      m0;
    dpc_park_inv_f32(&m_dq, &trig, &m_ab);
    dpc_clarke_inv_f32(&m_ab, &m0);

    dpc_f32_t m_hi = (m0.a > m0.b) ? m0.a : m0.b;
    m_hi           = (m0.c > m_hi) ? m0.c : m_hi;
    dpc_f32_t m_lo = (m0.a < m0.b) ? m0.a : m0.b;
    m_lo           = (m0.c < m_lo) ? m0.c : m_lo;
    const dpc_f32_t m_sv = -0.5f * (m_hi + m_lo);

    /* 中点平衡：e_np = v_dc_neg - v_dc_pos，正零序 m_np 使 i_P - i_M 增大，抬升 v_dc_pos。
     * 空载/极轻载时相电流接近 0，零序注入无物理调节能力，冻结 np_pi 积分防止空载累积至限幅。
     */
    const dpc_f32_t i_dq_sq   = out->current_dq.d * out->current_dq.d + out->current_dq.q * out->current_dq.q;
    const dpc_f32_t i_np_min  = 0.02f * vienna->current_limit;
    const dpc_f32_t err_np    = in->v_dc_neg - in->v_dc_pos;
    const dpc_f32_t old_np_i  = vienna->np_pi.integ;
    dpc_f32_t       m_np      = 0.0f;
    if (i_dq_sq >= i_np_min * i_np_min)
    {
        m_np = dpc_pi_run_f32(&vienna->np_pi, err_np);
        if (m_np > vienna->np_inject_limit)
        {
            m_np = vienna->np_inject_limit;
            if (err_np > 0.0f)
            {
                vienna->np_pi.integ = old_np_i;
            }
        }
        else if (m_np < -vienna->np_inject_limit)
        {
            m_np = -vienna->np_inject_limit;
            if (err_np < 0.0f)
            {
                vienna->np_pi.integ = old_np_i;
            }
        }
    }
    out->m_np = m_np;

    const dpc_f32_t m_max  = 1.0f - vienna->guard;
    const dpc_f32_t m_z    = m_sv + m_np;
    out->mod_abc.a         = dpc_priv_vn_clamp(m0.a + m_z, -m_max, m_max);
    out->mod_abc.b         = dpc_priv_vn_clamp(m0.b + m_z, -m_max, m_max);
    out->mod_abc.c         = dpc_priv_vn_clamp(m0.c + m_z, -m_max, m_max);

    /* Vienna 双向开关导通占空比 d_sw = 1 - |m|，由电流极性决定经上管或下管二极管续流。 */
    out->duty_sw.a = dpc_priv_vn_clamp(1.0f - dpc_priv_vn_abs(out->mod_abc.a), vienna->guard, m_max);
    out->duty_sw.b = dpc_priv_vn_clamp(1.0f - dpc_priv_vn_abs(out->mod_abc.b), vienna->guard, m_max);
    out->duty_sw.c = dpc_priv_vn_clamp(1.0f - dpc_priv_vn_abs(out->mod_abc.c), vienna->guard, m_max);

    uint32_t pol = 0u;
    if (in->current.a >= 0.0f)
    {
        pol |= 1u;
    }
    if (in->current.b >= 0.0f)
    {
        pol |= 2u;
    }
    if (in->current.c >= 0.0f)
    {
        pol |= 4u;
    }
    out->i_polarity_mask = pol;
    out->active_p        = 1.5f * (vg_dq.d * out->current_dq.d + vg_dq.q * out->current_dq.q);
    out->reactive_q      = 1.5f * (vg_dq.q * out->current_dq.d - vg_dq.d * out->current_dq.q);

    if (dpc_isfinite_f32(out->duty_sw.a) && dpc_isfinite_f32(out->duty_sw.b) && dpc_isfinite_f32(out->duty_sw.c) &&
        dpc_isfinite_f32(out->active_p) && dpc_isfinite_f32(out->reactive_q))
    {
        out->pwm_enable = 1u;
    }
    else
    {
        dpc_fault_set(&vienna->fault, DPC_FAULT_NUMERIC);
    }
}

/** @brief 三相三电平 Vienna 整流器快环单拍执行（SRF-PLL + 总压/dq 解耦 + 中点平衡调制）。
 *  @details
 *    阶段 1：安全封波初始化，执行分裂母线过压/中点失衡/过流及网压幅值窗检查；
 *    阶段 2：运行 SRF-PLL 与失锁滞回防抖，锁定后从实测 v_dc 起坡软启总母线参考；
 *    阶段 3：总压外环输出单向有功电流指令，dq 内环计算 v_r = v_g ± ωL*i - u_pi 并做电压圆方向抗饱和；
 *    阶段 4：中点平衡 PI（轻载 <2% 冻结防饱和）叠加 min-max 零序生成双向开关占空比 d_sw = 1 - |m|。
 *  @param[in,out] vienna 已初始化的 Vienna 整流器实例（单写者）。
 *  @param[in]     in     本拍三相网压、三相输入电流、上下半母线电压、给定总母线与互锁使能。
 *  @param[out]    out    完全覆写的三相双向开关占空比、电流极性掩码、中点注入量、PWM 许可与故障位。
 *  @note 快环 ISR 调用；预充接触器与硬件过流快断由外部硬件保障。
 */
void dpc_vienna_pfc_fast_step_f32(dpc_vienna_pfc_f32_t *vienna, const dpc_vienna_pfc_in_f32_t *in,
                                  dpc_vienna_pfc_out_f32_t *out)
{
    static const dpc_vienna_pfc_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((vienna == NULL) || (vienna->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        vienna->armed = 1u;
        dpc_fault_set(&vienna->fault, DPC_FAULT_INPUT);
        out->faults = vienna->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_vn_reset(vienna);
        vienna->armed = 0u;
        out->faults   = vienna->fault.active;
        return;
    }

    vienna->armed  = 1u;
    dpc_f32_t v_dc = 0.0f;
    dpc_fault_set(&vienna->fault, dpc_priv_vn_check(vienna, in, &v_dc));
    if (vienna->fault.active == 0u)
    {
        dpc_ab_f32_t vg;
        dpc_clarke_f32(&in->grid_v, &vg);
        const dpc_f32_t sq = vg.alpha * vg.alpha + vg.beta * vg.beta;
        if (sq < vienna->grid_min * vienna->grid_min)
        {
            dpc_fault_set(&vienna->fault, DPC_FAULT_BUS);
        }
        else if (sq > vienna->grid_max * vienna->grid_max)
        {
            dpc_fault_set(&vienna->fault, DPC_FAULT_OVERVOLTAGE);
        }
        else
        {
            dpc_priv_vn_run(vienna, in, &vg, v_dc, out);
            if (vienna->fault.active != 0u)
            {
                *out = off;
            }
        }
    }
    out->faults = vienna->fault.active;
}

/** @brief 停机确认（armed==0）后清除 Vienna 整流器故障锁存并复位 PLL 与四套 PI。
 *  @param[in,out] vienna 已初始化的 Vienna 整流器实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_vienna_pfc_clear_f32(dpc_vienna_pfc_f32_t *vienna)
{
    if (vienna == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((vienna->ready == 0u) || (vienna->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_vn_reset(vienna);
    dpc_fault_clear(&vienna->fault, UINT32_MAX);
    return DPC_OK;
}
