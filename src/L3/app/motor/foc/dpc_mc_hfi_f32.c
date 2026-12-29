/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_hfi_f32.c
 *  @brief 高频脉振方波注入（HFI）零/低速无感 IPMSM FOC、极性辨识与 SMO 融合实现。
 *  @details
 *    全速域无感状态机：
 *      1. INIT_LOCK：向估计 d 轴注入高频方波电压 ±V_inj，利用凸极电感差异（Lq != Ld）在
 *         估计 q 轴感应出与角误差 sin(2Δθ) 成正比的高频响应电流，经锁相收敛至 0° 或 180°；
 *      2. POLARITY ：施加正/负 d 轴脉冲，利用铁芯磁饱和效应（正向叠磁电感小、电流峰值大）
 *         区分 N/S 磁极，必要时修正 +π；
 *      3. RUN_HFI -> BLEND -> RUN_SMO：低速用 HFI，过渡带按速度权重平滑融合 HFI 与 SMO，
 *         高速切入纯 SMO 并关闭高频注入以消除高频啸叫。
 */
#include "L3/app/motor/foc/dpc_mc_hfi_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* ============================================================================
 * 1. 辅助函数、参数校验、复位与初始化
 * ============================================================================ */

static dpc_f32_t dpc_priv_hfi_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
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

static dpc_f32_t dpc_priv_hfi_abs(dpc_f32_t x)
{
    return (x < 0.0f) ? -x : x;
}

static uint32_t dpc_priv_hfi_cfg_finite(const dpc_mc_hfi_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->ld) && dpc_isfinite_f32(cfg->lq) &&
                      dpc_isfinite_f32(cfg->flux) && dpc_isfinite_f32(cfg->v_hfi) && dpc_isfinite_f32(cfg->v_pol) &&
                      dpc_isfinite_f32(cfg->pol_margin) && dpc_isfinite_f32(cfg->omega_blend_lo) &&
                      dpc_isfinite_f32(cfg->omega_blend_hi) && dpc_isfinite_f32(cfg->i_limit) &&
                      dpc_isfinite_f32(cfg->i_trip) && dpc_isfinite_f32(cfg->bus_min) &&
                      dpc_isfinite_f32(cfg->bus_max) && dpc_isfinite_f32(cfg->speed_limit) &&
                      dpc_isfinite_f32(cfg->duty_guard) && dpc_isfinite_f32(cfg->dead_fraction) &&
                      dpc_isfinite_f32(cfg->dead_band));
}

static void dpc_priv_hfi_reset(dpc_mc_hfi_f32_t *hfi)
{
    dpc_pi_reset_f32(&hfi->id_pi, 0.0f);
    dpc_pi_reset_f32(&hfi->iq_pi, 0.0f);
    dpc_pi_reset_f32(&hfi->speed_pi, 0.0f);
    (void)dpc_ato_reset_f32(&hfi->ato, 0.0f);
    dpc_smo_reset_f32(&hfi->smo);
    hfi->prev_i_ab.alpha      = 0.0f;
    hfi->prev_i_ab.beta       = 0.0f;
    hfi->prev_di_ab.alpha     = 0.0f;
    hfi->prev_di_ab.beta      = 0.0f;
    hfi->prev_v_fund_ab.alpha = 0.0f;
    hfi->prev_v_fund_ab.beta  = 0.0f;
    hfi->inj_sign             = 1.0f;
    hfi->prev_sign            = 1.0f;
    hfi->blend_w              = 0.0f;
    hfi->pol_pos_peak         = 0.0f;
    hfi->pol_neg_peak         = 0.0f;
    hfi->state_cnt            = 0u;
    hfi->state                = DPC_HFI_STATE_STOP;
    hfi->has_prev             = 0u;
    hfi->pol_flipped          = 0u;
}

/**
 * @brief 初始化 HFI + SMO 全速域无感 FOC 控制器。
 * @details 校验凸极比（Lq > 1.05 * Ld）、方波注入幅值与极性辨识参数，
 *          预计算二阶差分解调增益倒数 inv_2k_hfi 与融合速度斜率并初始化 ATO/SMO。
 * @param[out] hfi HFI 无感控制实例指针。
 * @param[in]  cfg 配置结构体指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 参数为空或含非有限数；DPC_ERR_RANGE 参数越界。
 */
dpc_status_t dpc_mc_hfi_init_f32(dpc_mc_hfi_f32_t *hfi, const dpc_mc_hfi_cfg_f32_t *cfg)
{
    static const dpc_mc_hfi_f32_t empty = {0};
    if (hfi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *hfi = empty;
    if ((cfg == NULL) || !dpc_priv_hfi_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->ld <= 1.0e-6f) || (cfg->lq <= (cfg->ld * 1.05f)) ||
        (cfg->lq > 1.0f) || (cfg->flux <= 0.0f) || (cfg->flux > 5.0f) || (cfg->pole_pairs < 1u) ||
        (cfg->pole_pairs > 128u) || (cfg->v_hfi <= 0.0f) || (cfg->v_hfi > 200.0f) || (cfg->v_pol < 0.0f) ||
        (cfg->v_pol > 200.0f) || (cfg->pol_margin < 0.0f) || (cfg->lock_ticks < 20u) || (cfg->lock_ticks > 20000u) ||
        ((cfg->polarity_ticks != 0u) && ((cfg->polarity_ticks < 16u) || (cfg->polarity_ticks > 4000u))) ||
        (cfg->omega_blend_lo <= 0.0f) || (cfg->omega_blend_hi <= cfg->omega_blend_lo) || (cfg->i_limit <= 0.0f) ||
        (cfg->i_trip <= cfg->i_limit) || (cfg->i_trip > 1.0e4f) || (cfg->bus_min <= 0.0f) ||
        (cfg->bus_max <= cfg->bus_min) || (cfg->bus_max > 3000.0f) || (cfg->speed_limit <= 0.0f) ||
        (cfg->duty_guard < 0.0f) || (cfg->duty_guard > 0.15f) || (cfg->dead_fraction < 0.0f) ||
        (cfg->dead_fraction > 0.1f) || (cfg->dead_band < 0.0f) || (cfg->id_pi.ts < cfg->ts) ||
        (cfg->id_pi.ts > cfg->ts) || (cfg->iq_pi.ts < cfg->ts) || (cfg->iq_pi.ts > cfg->ts) ||
        (cfg->speed_pi.ts < cfg->ts) || (cfg->speed_pi.ts > cfg->ts) || (cfg->id_pi.kp > 1.0e6f) ||
        (cfg->id_pi.ki > 1.0e6f) || (cfg->iq_pi.kp > 1.0e6f) || (cfg->iq_pi.ki > 1.0e6f) ||
        (cfg->speed_pi.kp > 1.0e6f) || (cfg->speed_pi.ki > 1.0e6f) || (cfg->ato.ts < cfg->ts) ||
        (cfg->ato.ts > cfg->ts) || (cfg->smo.pll.ts < cfg->ts) || (cfg->smo.pll.ts > cfg->ts) ||
        (dpc_pi_init_f32(&hfi->id_pi, &cfg->id_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&hfi->iq_pi, &cfg->iq_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&hfi->speed_pi, &cfg->speed_pi) != DPC_OK) ||
        (dpc_ato_init_f32(&hfi->ato, &cfg->ato) != DPC_OK) || (dpc_smo_init_f32(&hfi->smo, &cfg->smo) != DPC_OK) ||
        (dpc_deadtime_comp_init_f32(&hfi->deadtime, cfg->dead_fraction, cfg->dead_band) != DPC_OK))
    {
        *hfi = empty;
        return DPC_ERR_RANGE;
    }

    const dpc_f32_t k2_hfi = cfg->v_hfi * cfg->ts * ((cfg->lq - cfg->ld) / (cfg->ld * cfg->lq));
    if (!dpc_isfinite_f32(k2_hfi) || (k2_hfi < 1.0e-7f))
    {
        *hfi = empty;
        return DPC_ERR_RANGE;
    }

    hfi->ld             = cfg->ld;
    hfi->lq             = cfg->lq;
    hfi->flux           = cfg->flux;
    hfi->v_hfi          = cfg->v_hfi;
    hfi->inv_2k_hfi     = 1.0f / k2_hfi;
    hfi->v_pol          = cfg->v_pol;
    hfi->pol_margin     = cfg->pol_margin;
    hfi->omega_blend_lo = cfg->omega_blend_lo;
    hfi->inv_blend_span = 1.0f / (cfg->omega_blend_hi - cfg->omega_blend_lo);
    hfi->i_limit        = cfg->i_limit;
    hfi->i_trip         = cfg->i_trip;
    hfi->bus_min        = cfg->bus_min;
    hfi->bus_max        = cfg->bus_max;
    hfi->speed_limit    = cfg->speed_limit;
    hfi->guard          = cfg->duty_guard;
    hfi->pole_pairs     = cfg->pole_pairs;
    hfi->lock_ticks     = cfg->lock_ticks;
    hfi->polarity_ticks = cfg->polarity_ticks;
    dpc_priv_hfi_reset(hfi);
    hfi->ready = 1u;
    return DPC_OK;
}

/* ============================================================================
 * 2. 保护检测、HFI 注入解调/极性辨识/SMO 融合状态机与故障清除
 * ============================================================================ */

static uint32_t dpc_priv_hfi_check(const dpc_mc_hfi_f32_t *hfi, const dpc_mc_hfi_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->mode > DPC_HFI_MODE_TORQUE) ||
        !dpc_isfinite_f32(in->currents.a) || !dpc_isfinite_f32(in->currents.b) || !dpc_isfinite_f32(in->currents.c) ||
        !dpc_isfinite_f32(in->vdc) || !dpc_isfinite_f32(in->omega_m_ref) || !dpc_isfinite_f32(in->iq_cmd))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vdc < hfi->bus_min) || (in->vdc >= hfi->bus_max))
    {
        return (in->vdc >= hfi->bus_max) ? DPC_FAULT_OVERVOLTAGE : DPC_FAULT_BUS;
    }
    if ((in->currents.a >= hfi->i_trip) || (in->currents.a <= -hfi->i_trip) ||
        (in->currents.b >= hfi->i_trip) || (in->currents.b <= -hfi->i_trip) ||
        (in->currents.c >= hfi->i_trip) || (in->currents.c <= -hfi->i_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    return 0u;
}

/**
 * @brief HFI + SMO 全速域无感 FOC 高频控制步进（PWM ISR 主入口）。
 * @details 依次执行母线/过流校验、相邻两拍均值分离基波与二阶差分解调高频响应、
 *          LOCK -> POLARITY -> RUN 状态机、HFI/SMO 速度加权无扰融合与 SVPWM 输出。
 * @param[in,out] hfi HFI 无感控制实例指针。
 * @param[in]     in  当拍采样与速度/转矩指令输入指针。
 * @param[out]    out 当拍占空比、估计角、融合权重与故障字输出指针。
 */
void dpc_mc_hfi_fast_step_f32(dpc_mc_hfi_f32_t *hfi, const dpc_mc_hfi_in_f32_t *in, dpc_mc_hfi_out_f32_t *out)
{
    static const dpc_mc_hfi_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((hfi == NULL) || (hfi->ready == 0u))
    {
        out->state  = DPC_HFI_STATE_STOP;
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        hfi->armed = 1u;
        dpc_fault_set(&hfi->fault, DPC_FAULT_INPUT);
        out->faults = hfi->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_hfi_reset(hfi);
        hfi->armed  = 0u;
        out->state  = DPC_HFI_STATE_STOP;
        out->faults = hfi->fault.active;
        return;
    }

    hfi->armed = 1u;
    dpc_fault_set(&hfi->fault, dpc_priv_hfi_check(hfi, in));
    if (hfi->fault.active != 0u)
    {
        out->faults = hfi->fault.active;
        return;
    }

    if (hfi->state == DPC_HFI_STATE_STOP)
    {
        hfi->state     = DPC_HFI_STATE_LOCK;
        hfi->state_cnt = 0u;
    }

    dpc_ab_f32_t i_ab;
    dpc_clarke_f32(&in->currents, &i_ab);
    dpc_ab_f32_t i_ab_fund = i_ab;
    if (hfi->has_prev != 0u)
    {
        /* 相邻两拍均值完全消除 fs/2 方波高频载波电流，提取无相移基波分量。 */
        i_ab_fund.alpha = 0.5f * (i_ab.alpha + hfi->prev_i_ab.alpha);
        i_ab_fund.beta  = 0.5f * (i_ab.beta + hfi->prev_i_ab.beta);
    }

    /* 1. HFI 脉振方波二阶差分解调（完全抑制基波电流及其斜率 di_fund/dt 串扰）与 ATO 锁角。 */
    const dpc_f32_t di_a      = i_ab.alpha - hfi->prev_i_ab.alpha;
    const dpc_f32_t di_b      = i_ab.beta - hfi->prev_i_ab.beta;
    const dpc_f32_t hfi_scale = 1.0f - hfi->blend_w;
    if ((hfi->has_prev >= 2u) &&
        ((hfi->state == DPC_HFI_STATE_LOCK) || ((hfi->state == DPC_HFI_STATE_RUN) && (hfi_scale > 0.15f))))
    {
        dpc_sincos_f32_t trig_hfi;
        dpc_trig_sincos_f32(hfi->ato.theta, &trig_hfi);
        const dpc_f32_t dhf_a   = 0.5f * (di_a - hfi->prev_di_ab.alpha);
        const dpc_f32_t dhf_b   = 0.5f * (di_b - hfi->prev_di_ab.beta);
        const dpc_f32_t di_q    = -trig_hfi.sin * dhf_a + trig_hfi.cos * dhf_b;
        const dpc_f32_t denom   = (hfi->state == DPC_HFI_STATE_RUN) ? hfi_scale : 1.0f;
        const dpc_f32_t raw_err = hfi->prev_sign * di_q * (hfi->inv_2k_hfi / denom);
        const dpc_f32_t err_rad = dpc_priv_hfi_clamp(raw_err, -0.5f, 0.5f);
        const dpc_f32_t th_meas = dpc_angle_wrap_0_2pi_f32(hfi->ato.theta + err_rad);
        (void)dpc_ato_run_f32(&hfi->ato, th_meas);
    }

    dpc_f32_t vd_fund        = 0.0f;
    dpc_f32_t vq_fund        = 0.0f;
    dpc_f32_t v_inj_d        = 0.0f;
    dpc_f32_t theta_e        = hfi->ato.theta;
    dpc_f32_t omega_e        = hfi->ato.omega;
    uint32_t  clear_hfi_hist = 0u;

    if (hfi->state == DPC_HFI_STATE_LOCK)
    {
        v_inj_d = hfi->inj_sign * hfi->v_hfi;
        ++hfi->state_cnt;
        if (hfi->state_cnt >= hfi->lock_ticks)
        {
            hfi->state_cnt    = 0u;
            hfi->pol_pos_peak = 0.0f;
            hfi->pol_neg_peak = 0.0f;
            hfi->state        = (hfi->polarity_ticks > 0u) ? DPC_HFI_STATE_POLARITY : DPC_HFI_STATE_RUN;
        }
    }
    else if (hfi->state == DPC_HFI_STATE_POLARITY)
    {
        /* 磁极 N/S 极性辨识：沿估计 d 轴先后施加正/负脉冲，比较饱和电流峰值。 */
        dpc_sincos_f32_t trig_p;
        dpc_dq_f32_t     i_dq_p;
        dpc_trig_sincos_f32(hfi->ato.theta, &trig_p);
        dpc_park_f32(&i_ab, &trig_p, &i_dq_p);
        const uint32_t q1 = hfi->polarity_ticks / 4u;
        const uint32_t q2 = hfi->polarity_ticks / 2u;
        const uint32_t q3 = (hfi->polarity_ticks * 3u) / 4u;
        if (hfi->state_cnt < q1)
        {
            v_inj_d = hfi->v_pol;
            if (i_dq_p.d > hfi->pol_pos_peak)
            {
                hfi->pol_pos_peak = i_dq_p.d;
            }
        }
        else if (hfi->state_cnt < q2)
        {
            /* 主动阻尼泄流：用电流 PI 将 d 轴脉冲电流快速归零，消除残余电流对负脉冲的偏置。 */
            v_inj_d = dpc_priv_hfi_clamp(-hfi->id_pi.kp * i_dq_p.d, -hfi->v_pol, hfi->v_pol);
            if (i_dq_p.d > hfi->pol_pos_peak)
            {
                hfi->pol_pos_peak = i_dq_p.d;
            }
        }
        else if (hfi->state_cnt < q3)
        {
            v_inj_d = -hfi->v_pol;
            if (-i_dq_p.d > hfi->pol_neg_peak)
            {
                hfi->pol_neg_peak = -i_dq_p.d;
            }
        }
        else
        {
            v_inj_d = dpc_priv_hfi_clamp(-hfi->id_pi.kp * i_dq_p.d, -hfi->v_pol, hfi->v_pol);
            if (-i_dq_p.d > hfi->pol_neg_peak)
            {
                hfi->pol_neg_peak = -i_dq_p.d;
            }
        }
        ++hfi->state_cnt;
        if (hfi->state_cnt >= hfi->polarity_ticks)
        {
            if (hfi->pol_neg_peak > (hfi->pol_pos_peak + hfi->pol_margin))
            {
                const dpc_f32_t flipped = dpc_angle_wrap_0_2pi_f32(hfi->ato.theta + DPC_M_PI_F32);
                (void)dpc_ato_reset_f32(&hfi->ato, flipped);
                hfi->pol_flipped = 1u;
            }
            hfi->state_cnt = 0u;
            hfi->state     = DPC_HFI_STATE_RUN;
            clear_hfi_hist = 1u;
        }
        theta_e = hfi->ato.theta;
        omega_e = 0.0f;
    }
    else
    {
        /* 2. RUN 阶段：并行运行中高速 SMO，并按电角速度在 [lo, hi] 内滞回加权无缝融合。 */
        dpc_smo_run_f32(&hfi->smo, &hfi->prev_v_fund_ab, &i_ab_fund);
        const dpc_f32_t w_abs_ref =
            (hfi->blend_w > 0.5f) ? dpc_priv_hfi_abs(hfi->smo.pll.omega) : dpc_priv_hfi_abs(hfi->ato.omega);
        dpc_f32_t target_w = 0.0f;
        if ((hfi->smo.valid != 0u) && (w_abs_ref > hfi->omega_blend_lo))
        {
            target_w = dpc_priv_hfi_clamp((w_abs_ref - hfi->omega_blend_lo) * hfi->inv_blend_span, 0.0f, 1.0f);
        }
        const dpc_f32_t dw = dpc_priv_hfi_clamp(target_w - hfi->blend_w, -0.01f, 0.01f);
        hfi->blend_w       = dpc_priv_hfi_clamp(hfi->blend_w + dw, 0.0f, 1.0f);

        if (hfi->blend_w >= 0.85f)
        {
            /* 纯 SMO 区间保持 ATO 与 SMO 同步，降速切回 HFI 时零相角跳变。 */
            (void)dpc_ato_run_f32(&hfi->ato, hfi->smo.theta);
        }

        const dpc_f32_t ang_diff = dpc_angle_diff_f32(hfi->smo.theta, hfi->ato.theta);
        theta_e                  = dpc_angle_wrap_0_2pi_f32(hfi->ato.theta + hfi->blend_w * ang_diff);
        omega_e                  = (1.0f - hfi->blend_w) * hfi->ato.omega + hfi->blend_w * hfi->smo.pll.omega;

        dpc_sincos_f32_t trig_r;
        dpc_trig_sincos_f32(theta_e, &trig_r);
        dpc_park_f32(&i_ab_fund, &trig_r, &out->current_fund);

        dpc_f32_t iq_ref = 0.0f;
        if (in->mode == DPC_HFI_MODE_TORQUE)
        {
            iq_ref = dpc_priv_hfi_clamp(in->iq_cmd, -hfi->i_limit, hfi->i_limit);
        }
        else
        {
            const dpc_f32_t w_m_ref = dpc_priv_hfi_clamp(in->omega_m_ref, -hfi->speed_limit, hfi->speed_limit);
            const dpc_f32_t w_m_est = omega_e / (dpc_f32_t)hfi->pole_pairs;
            const dpc_f32_t err_w   = w_m_ref - w_m_est;
            const dpc_f32_t old_wi  = hfi->speed_pi.integ;
            iq_ref                  = dpc_pi_run_f32(&hfi->speed_pi, err_w);
            if ((iq_ref > hfi->i_limit) && (err_w > 0.0f))
            {
                hfi->speed_pi.integ = old_wi;
                iq_ref              = hfi->i_limit;
            }
            else if ((iq_ref < -hfi->i_limit) && (err_w < 0.0f))
            {
                hfi->speed_pi.integ = old_wi;
                iq_ref              = -hfi->i_limit;
            }
            else
            {
                iq_ref = dpc_priv_hfi_clamp(iq_ref, -hfi->i_limit, hfi->i_limit);
            }
        }

        const dpc_f32_t err_d = 0.0f - out->current_fund.d;
        const dpc_f32_t err_q = iq_ref - out->current_fund.q;
        const dpc_f32_t old_d = hfi->id_pi.integ;
        const dpc_f32_t old_q = hfi->iq_pi.integ;
        vd_fund               = dpc_pi_run_f32(&hfi->id_pi, err_d) - omega_e * hfi->lq * out->current_fund.q;
        vq_fund = dpc_pi_run_f32(&hfi->iq_pi, err_q) + omega_e * (hfi->ld * out->current_fund.d + hfi->flux);
        v_inj_d               = hfi->inj_sign * hfi->v_hfi * (1.0f - hfi->blend_w);

        const dpc_f32_t v_rad = 0.55f * in->vdc;
        const dpc_f32_t sq_f  = vd_fund * vd_fund + vq_fund * vq_fund;
        if (sq_f > v_rad * v_rad)
        {
            const dpc_f32_t sc = v_rad * dpc_port_rsqrt_f32(sq_f);
            if (err_d * vd_fund > 0.0f)
            {
                hfi->id_pi.integ = old_d;
            }
            if (err_q * vq_fund > 0.0f)
            {
                hfi->iq_pi.integ = old_q;
            }
            vd_fund *= sc;
            vq_fund *= sc;
        }
    }

    /* 3. 合成基波 + 高频注入电压矢量，经电压圆限幅输出 SVPWM。 */
    dpc_sincos_f32_t trig_out;
    dpc_trig_sincos_f32(theta_e, &trig_out);
    const dpc_dq_f32_t v_fund_dq = {vd_fund, vq_fund};
    dpc_park_inv_f32(&v_fund_dq, &trig_out, &hfi->prev_v_fund_ab);

    dpc_f32_t       vd_tot = vd_fund + v_inj_d;
    dpc_f32_t       vq_tot = vq_fund;
    const dpc_f32_t v_max  = 0.56f * in->vdc;
    const dpc_f32_t sq_tot = vd_tot * vd_tot + vq_tot * vq_tot;
    if (sq_tot > v_max * v_max)
    {
        const dpc_f32_t sc = v_max * dpc_port_rsqrt_f32(sq_tot);
        vd_tot *= sc;
        vq_tot *= sc;
    }

    const dpc_f32_t    inv_vdc = 1.0f / in->vdc;
    const dpc_dq_f32_t v_norm  = {vd_tot * inv_vdc, vq_tot * inv_vdc};
    dpc_ab_f32_t       v_ab_norm;
    dpc_park_inv_f32(&v_norm, &trig_out, &v_ab_norm);
    dpc_svpwm_run_f32(&v_ab_norm, hfi->guard, &out->duty);
    out->duty.a = dpc_deadtime_comp_run_f32(&hfi->deadtime, out->duty.a, in->currents.a, hfi->guard);
    out->duty.b = dpc_deadtime_comp_run_f32(&hfi->deadtime, out->duty.b, in->currents.b, hfi->guard);
    out->duty.c = dpc_deadtime_comp_run_f32(&hfi->deadtime, out->duty.c, in->currents.c, hfi->guard);

    if (clear_hfi_hist != 0u)
    {
        /* 极性辨识直流脉冲结束后清空高频差分历史，防止残余直流衰减电流干扰 RUN 首拍解调。 */
        hfi->prev_i_ab.alpha  = 0.0f;
        hfi->prev_i_ab.beta   = 0.0f;
        hfi->prev_di_ab.alpha = 0.0f;
        hfi->prev_di_ab.beta  = 0.0f;
        hfi->inj_sign         = 1.0f;
        hfi->prev_sign        = 1.0f;
        hfi->has_prev         = 0u;
    }
    else
    {
        if (hfi->has_prev != 0u)
        {
            hfi->prev_di_ab.alpha = di_a;
            hfi->prev_di_ab.beta  = di_b;
        }
        hfi->prev_i_ab = i_ab;
        hfi->prev_sign = hfi->inj_sign;
        hfi->inj_sign  = -hfi->inj_sign;
        if (hfi->has_prev < 2u)
        {
            ++hfi->has_prev;
        }
    }

    if (!dpc_isfinite_f32(out->duty.a) || !dpc_isfinite_f32(out->duty.b) || !dpc_isfinite_f32(out->duty.c) ||
        !dpc_isfinite_f32(theta_e) || !dpc_isfinite_f32(omega_e))
    {
        dpc_fault_set(&hfi->fault, DPC_FAULT_NUMERIC);
        *out        = off;
        out->faults = hfi->fault.active;
        return;
    }

    out->voltage_fund.d   = vd_fund;
    out->voltage_fund.q   = vq_fund;
    out->v_inj_d          = v_inj_d;
    out->theta_e          = theta_e;
    out->omega_e          = omega_e;
    out->blend_weight     = hfi->blend_w;
    out->polarity_flipped = hfi->pol_flipped;
    out->state            = hfi->state;
    out->pwm_enable       = 1u;
    out->faults           = 0u;
}

/**
 * @brief 清除 HFI 无感 FOC 故障锁存并复位注入历史、ATO 与 SMO。
 * @details 安全联锁：要求快环已观测到 enable == 0（armed == 0）后方可清故障。
 * @param[in,out] hfi HFI 无感控制实例指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 指针为空；DPC_ERR_STATE 未就绪或仍在使能态。
 */
dpc_status_t dpc_mc_hfi_clear_f32(dpc_mc_hfi_f32_t *hfi)
{
    if (hfi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((hfi->ready == 0u) || (hfi->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_hfi_reset(hfi);
    dpc_fault_clear(&hfi->fault, UINT32_MAX);
    return DPC_OK;
}
