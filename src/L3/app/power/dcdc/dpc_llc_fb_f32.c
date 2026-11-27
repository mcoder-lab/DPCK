/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_llc_fb_f32.c
 *  @brief 全桥 LLC 谐振变换器：高频移相软启、PFM+PSM 混合调制、全/半桥切模与 SR 门控实现。
 *  @details
 *    控制架构：
 *      1. 软启动阶段（SOFTSTART）：锁定最高开关频率 f_max，同时移相度由 psm_min 线性展开至 1.0，
 *         电压给定从实测 vout 预偏置斜坡上升，全程关闭同步整流（SR）防止倒灌；
 *      2. 稳态混合调制：归一化电压 PI 输出 u ∈ [0, 1]，
 *         - u < psm_split 时停留在 f_max 并线性缩减全桥移相度（PSM 降压区）；
 *         - u >= psm_split 时保持满移相 1.0 并从 f_max 向 f_min 降频抬升增益（PFM 区）；
 *      3. 可选全/半桥滞回切模：宽输入降压工况移相过深时切入半桥（0.5x 增益）防轻载损耗剧增；
 *      4. 轻载 Burst 与 SR 滞回门控：进入 Burst 或负载低于 sr_disable_load 时立即封锁 SR。
 */
#include "L3/app/power/dcdc/dpc_llc_fb_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static dpc_f32_t dpc_priv_llcfb_clamp(dpc_f32_t x, dpc_f32_t lo, dpc_f32_t hi)
{
    if (x < lo)
    {
        return lo;
    }
    if (x > hi)
    {
        return hi;
    }
    return x;
}

static uint32_t dpc_priv_llcfb_cfg_finite(const dpc_llc_fb_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->slew) && dpc_isfinite_f32(cfg->v_in_min) &&
                      dpc_isfinite_f32(cfg->v_in_max) && dpc_isfinite_f32(cfg->v_out_min) &&
                      dpc_isfinite_f32(cfg->v_out_trip) && dpc_isfinite_f32(cfg->current_trip) &&
                      dpc_isfinite_f32(cfg->inductive_floor) && dpc_isfinite_f32(cfg->psm_split) &&
                      dpc_isfinite_f32(cfg->psm_min) && dpc_isfinite_f32(cfg->ss_phase_slew) &&
                      dpc_isfinite_f32(cfg->sr_enable_load) && dpc_isfinite_f32(cfg->sr_disable_load) &&
                      dpc_isfinite_f32(cfg->hb_enter_psm) && dpc_isfinite_f32(cfg->hb_exit_freq));
}

static void dpc_priv_llcfb_reset(dpc_llc_fb_f32_t *llc)
{
    (void)dpc_softstart_run_f32(&llc->start, 0.0f, 0u);
    dpc_pi_reset_f32(&llc->voltage, 0.0f);
    (void)dpc_burst_run_f32(&llc->burst, 0.0f, 0u);
    llc->frequency.frequency = llc->frequency.freq_max;
    llc->ss_phase            = llc->psm_min;
    llc->ss_done             = 0u;
    llc->sr_active           = 0u;
    llc->hb_counter          = 0u;
    llc->bridge_mode         = DPC_LLC_FB_BRIDGE_FULL;
}

/** @brief 初始化全桥 LLC 谐振变换器（PFM/PSM 边界、感性区下限、软启移相与 SR/切模参数）。
 *  @details 校验频率范围满足 freq_min >= inductive_floor、initial == freq_max、电压 PI 输出限定在
 *           [0, 1] 归一化区间，并检验 PSM/SR/全半桥滞回门限合法性；任何参数越界时清零实例。
 *  @param[out] llc 全桥 LLC 实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（含 PI、PFM、Burst、PSM 交界点、SR 滞回与保护门限）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数或感性区边界越界。
 *  @note 初始化阶段调用，失败自动清零实例。
 */
dpc_status_t dpc_llc_fb_init_f32(dpc_llc_fb_f32_t *llc, const dpc_llc_fb_cfg_f32_t *cfg)
{
    static const dpc_llc_fb_f32_t empty = {0};
    if (llc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *llc = empty;
    if ((cfg == NULL) || !dpc_priv_llcfb_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->slew <= 0.0f) || (cfg->slew > 1.0e6f) || (cfg->v_in_min < 1.0e-3f) ||
        (cfg->v_in_max <= cfg->v_in_min) || (cfg->v_in_max > 1.0e6f) || (cfg->v_out_min < 0.0f) ||
        (cfg->v_out_trip <= cfg->v_out_min) || (cfg->v_out_trip > 1.0e6f) || (cfg->current_trip <= 0.0f) ||
        (cfg->current_trip > 1.0e6f) || (cfg->inductive_floor < 100.0f) ||
        (cfg->frequency.freq_min < cfg->inductive_floor) ||
        (cfg->frequency.initial < cfg->frequency.freq_max) ||
        (cfg->frequency.initial > cfg->frequency.freq_max) ||
        (cfg->voltage.ts < cfg->frequency.ts) || (cfg->voltage.ts > cfg->frequency.ts) ||
        (cfg->voltage.out_min < 0.0f) || (cfg->voltage.out_min > 0.0f) || (cfg->voltage.out_max < 1.0f) ||
        (cfg->voltage.out_max > 1.0f) || (cfg->voltage.kp > 1.0e6f) || (cfg->voltage.ki > 1.0e6f) ||
        (cfg->psm_split < 0.0f) || (cfg->psm_split > 0.5f) || (cfg->psm_min < 0.05f) || (cfg->psm_min > 1.0f) ||
        (cfg->ss_phase_slew <= 0.0f) || (cfg->ss_phase_slew > 1.0e4f) || (cfg->sr_enable_load < 0.0f) ||
        (cfg->sr_enable_load > 1.0f) || (cfg->sr_disable_load < 0.0f) ||
        (cfg->sr_disable_load > cfg->sr_enable_load) || (cfg->enable_hb_switch > 1u))
    {
        *llc = empty;
        return DPC_ERR_RANGE;
    }
    if (cfg->enable_hb_switch == 1u)
    {
        if ((cfg->psm_split <= 0.0f) || (cfg->hb_enter_psm < cfg->psm_min) || (cfg->hb_enter_psm > 0.8f) ||
            (cfg->hb_exit_freq <= cfg->frequency.freq_min) || (cfg->hb_exit_freq >= cfg->frequency.freq_max) ||
            (cfg->hb_debounce_ticks < 1u) || (cfg->hb_debounce_ticks > 100000u))
        {
            *llc = empty;
            return DPC_ERR_RANGE;
        }
    }
    if ((dpc_pfm_init_f32(&llc->frequency, &cfg->frequency) != DPC_OK) ||
        (dpc_burst_init_f32(&llc->burst, &cfg->burst) != DPC_OK) ||
        (dpc_pi_init_f32(&llc->voltage, &cfg->voltage) != DPC_OK) ||
        (dpc_softstart_init_f32(&llc->start, cfg->slew, cfg->frequency.ts) != DPC_OK))
    {
        *llc = empty;
        return DPC_ERR_RANGE;
    }

    llc->v_in_min          = cfg->v_in_min;
    llc->v_in_max          = cfg->v_in_max;
    llc->v_out_min         = cfg->v_out_min;
    llc->v_out_trip        = cfg->v_out_trip;
    llc->current_trip      = cfg->current_trip;
    llc->psm_split         = cfg->psm_split;
    llc->psm_min           = cfg->psm_min;
    llc->ss_phase_step     = cfg->ss_phase_slew * cfg->frequency.ts;
    llc->sr_enable_load    = cfg->sr_enable_load;
    llc->sr_disable_load   = cfg->sr_disable_load;
    llc->enable_hb_switch  = cfg->enable_hb_switch;
    llc->hb_enter_psm      = cfg->hb_enter_psm;
    llc->hb_exit_freq      = cfg->hb_exit_freq;
    llc->hb_debounce_ticks = cfg->hb_debounce_ticks;
    dpc_priv_llcfb_reset(llc);
    llc->ready = 1u;
    return DPC_OK;
}

static uint32_t dpc_priv_llcfb_sample(const dpc_llc_fb_f32_t *llc, const dpc_llc_fb_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || !dpc_isfinite_f32(in->vin) ||
        !dpc_isfinite_f32(in->vout) || !dpc_isfinite_f32(in->resonant_i) || !dpc_isfinite_f32(in->reference) ||
        !dpc_isfinite_f32(in->load_norm) || (in->load_norm < 0.0f) || (in->load_norm > 1.0f))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vin < llc->v_in_min) || (in->vin > llc->v_in_max) || (in->vout < llc->v_out_min))
    {
        return DPC_FAULT_BUS;
    }
    if ((in->vout >= llc->v_out_trip) || (in->reference >= llc->v_out_trip))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->resonant_i >= llc->current_trip) || (in->resonant_i <= -llc->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->reference < llc->v_out_min) || (in->reference < 0.0f))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

static void dpc_priv_llcfb_update_sr(dpc_llc_fb_f32_t *llc, dpc_f32_t load_norm, uint32_t allow_sr)
{
    if (allow_sr == 0u)
    {
        llc->sr_active = 0u;
        return;
    }
    if (llc->sr_active == 0u)
    {
        if (load_norm >= llc->sr_enable_load)
        {
            llc->sr_active = 1u;
        }
    }
    else if (load_norm <= llc->sr_disable_load)
    {
        llc->sr_active = 0u;
    }
}

static void dpc_priv_llcfb_step_active(dpc_llc_fb_f32_t *llc, const dpc_llc_fb_in_f32_t *in,
                                       dpc_llc_fb_out_f32_t *out)
{
    if ((llc->ss_done == 0u) && (llc->start.ramp.value <= 0.0f))
    {
        llc->start.ramp.value = in->vout;
    }
    out->ramp_ref = dpc_softstart_run_f32(&llc->start, in->reference, 1u);

    /* 阶段 1：高频移相软启动（锁定 f_max，逐步放开移相度抑制原边浪涌，全程禁止 SR）。 */
    if (llc->ss_done == 0u)
    {
        llc->ss_phase += llc->ss_phase_step;
        if (llc->ss_phase >= 1.0f)
        {
            llc->ss_phase = 1.0f;
            llc->ss_done  = 1u;
            /* 衔接稳态：PI 积分器预置在 PSM/PFM 交界点，实现无扰切换。 */
            dpc_pi_reset_f32(&llc->voltage, llc->psm_split);
        }
        out->frequency   = dpc_pfm_run_f32(&llc->frequency, llc->frequency.freq_max);
        out->phase_shift = dpc_priv_llcfb_clamp(llc->ss_phase, llc->psm_min, 1.0f);
        out->mode        = DPC_LLC_FB_MODE_SOFTSTART;
        out->bridge_mode = DPC_LLC_FB_BRIDGE_FULL;
        out->burst_on    = 1u;
        dpc_priv_llcfb_update_sr(llc, in->load_norm, 0u);
        out->sr_enable   = 0u;
        return;
    }

    /* 阶段 2：稳态 Burst 轻载门控。休眠期间复位 PI、频率回 f_max 并立即封锁 SR。 */
    out->burst_on = dpc_burst_run_f32(&llc->burst, in->load_norm, 1u);
    if (out->burst_on == 0u)
    {
        dpc_pi_reset_f32(&llc->voltage, llc->psm_split);
        llc->frequency.frequency = llc->frequency.freq_max;
        llc->hb_counter          = 0u;
        dpc_priv_llcfb_update_sr(llc, in->load_norm, 0u);
        out->mode        = DPC_LLC_FB_MODE_BURST;
        out->bridge_mode = llc->bridge_mode;
        out->sr_enable   = 0u;
        return;
    }

    /* 阶段 3：归一化电压环 PI 输出 u ∈ [0, 1] 连续映射至 PSM / PFM 区间。 */
    const dpc_f32_t u = dpc_priv_llcfb_clamp(dpc_pi_run_f32(&llc->voltage, out->ramp_ref - in->vout), 0.0f, 1.0f);
    dpc_f32_t       freq_req;
    dpc_f32_t       phase_cmd;
    uint32_t        mode;

    if ((llc->psm_split > 0.0f) && (u < llc->psm_split) && (llc->bridge_mode == DPC_LLC_FB_BRIDGE_FULL))
    {
        const dpc_f32_t ratio = u / llc->psm_split;
        freq_req              = llc->frequency.freq_max;
        phase_cmd             = llc->psm_min + ratio * (1.0f - llc->psm_min);
        mode                  = DPC_LLC_FB_MODE_PSM;
    }
    else
    {
        const dpc_f32_t span  = (llc->bridge_mode == DPC_LLC_FB_BRIDGE_FULL) ? (1.0f - llc->psm_split) : 1.0f;
        const dpc_f32_t u_eff = (llc->bridge_mode == DPC_LLC_FB_BRIDGE_FULL) ? (u - llc->psm_split) : u;
        const dpc_f32_t ratio = (span > 0.0f) ? dpc_priv_llcfb_clamp(u_eff / span, 0.0f, 1.0f) : 0.0f;
        freq_req              = llc->frequency.freq_max - ratio * (llc->frequency.freq_max - llc->frequency.freq_min);
        phase_cmd             = 1.0f;
        mode                  = (llc->bridge_mode == DPC_LLC_FB_BRIDGE_HALF) ? DPC_LLC_FB_MODE_HALF_BRIDGE
                                                                             : DPC_LLC_FB_MODE_PFM;
    }

    out->frequency   = dpc_pfm_run_f32(&llc->frequency, freq_req);
    out->phase_shift = dpc_priv_llcfb_clamp(phase_cmd, llc->psm_min, 1.0f);

    /* 阶段 4：可选全/半桥滞回切模（宽降压进入半桥；重载频率下探退出半桥）。 */
    if (llc->enable_hb_switch == 1u)
    {
        if (llc->bridge_mode == DPC_LLC_FB_BRIDGE_FULL)
        {
            if ((mode == DPC_LLC_FB_MODE_PSM) && (out->phase_shift <= llc->hb_enter_psm))
            {
                if (++llc->hb_counter >= llc->hb_debounce_ticks)
                {
                    llc->bridge_mode = DPC_LLC_FB_BRIDGE_HALF;
                    llc->hb_counter  = 0u;
                    dpc_pi_reset_f32(&llc->voltage, 0.35f);
                    out->phase_shift = 1.0f;
                    mode             = DPC_LLC_FB_MODE_HALF_BRIDGE;
                }
            }
            else
            {
                llc->hb_counter = 0u;
            }
        }
        else
        {
            if (out->frequency <= llc->hb_exit_freq)
            {
                if (++llc->hb_counter >= llc->hb_debounce_ticks)
                {
                    llc->bridge_mode = DPC_LLC_FB_BRIDGE_FULL;
                    llc->hb_counter  = 0u;
                    dpc_pi_reset_f32(&llc->voltage, llc->psm_split);
                    llc->frequency.frequency = llc->frequency.freq_max;
                    mode                     = DPC_LLC_FB_MODE_PFM;
                }
            }
            else
            {
                llc->hb_counter = 0u;
            }
        }
    }

    dpc_priv_llcfb_update_sr(llc, in->load_norm, 1u);
    out->mode        = mode;
    out->bridge_mode = llc->bridge_mode;
    out->sr_enable   = llc->sr_active;
}

/** @brief 全桥 LLC 快环单拍执行（安全门控 + 高频移相软启 + PFM/PSM 混合调制 + SR 门控）。
 *  @details
 *    阶段 1：默认安全封波输出，检查句柄、使能合法性与 armed 联锁；
 *    阶段 2：采样/联锁/母线窗/副边过压/谐振腔过流保护检测；
 *    阶段 3：执行移相软启、Burst 轻载休眠、PFM+PSM 连续控制、可选全半桥切模与 SR 滞回使能；
 *    阶段 4：对输出频率与移相度进行有限性校验，确保仅在数值完全有限时置位 pwm_enable。
 *  @param[in,out] llc 已初始化的全桥 LLC 实例（单写者）。
 *  @param[in]     in  本拍输入母线、副边电压、谐振电流、给定、负载归一化值与联锁使能。
 *  @param[out]    out 完全覆写的开关频率、移相度、桥模式、SR 使能、PWM 许可与故障位。
 *  @note 快环 ISR 调用；上下管死区、移相寄存器装载与硬件 TZ 过流封波须由 BSP 实施。
 */
void dpc_llc_fb_fast_step_f32(dpc_llc_fb_f32_t *llc, const dpc_llc_fb_in_f32_t *in, dpc_llc_fb_out_f32_t *out)
{
    static const dpc_llc_fb_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((llc == NULL) || (llc->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        llc->armed = 1u;
        dpc_fault_set(&llc->fault, DPC_FAULT_INPUT);
        out->faults = llc->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_llcfb_reset(llc);
        llc->armed  = 0u;
        out->faults = llc->fault.active;
        return;
    }

    llc->armed = 1u;
    dpc_fault_set(&llc->fault, dpc_priv_llcfb_sample(llc, in));
    if (llc->fault.active == 0u)
    {
        dpc_priv_llcfb_step_active(llc, in, out);
        if (out->mode != DPC_LLC_FB_MODE_BURST)
        {
            if (dpc_isfinite_f32(out->frequency) && dpc_isfinite_f32(out->phase_shift) &&
                dpc_isfinite_f32(out->ramp_ref))
            {
                out->duty       = 0.5f;
                out->pwm_enable = 1u;
            }
            else
            {
                *out = off;
                dpc_fault_set(&llc->fault, DPC_FAULT_NUMERIC);
            }
        }
    }
    out->faults = llc->fault.active;
}

/** @brief 停机确认（armed==0）后清除全桥 LLC 故障锁存并复位至高频全桥起动状态。
 *  @param[in,out] llc 已初始化的全桥 LLC 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_llc_fb_clear_f32(dpc_llc_fb_f32_t *llc)
{
    if (llc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((llc->ready == 0u) || (llc->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_llcfb_reset(llc);
    dpc_fault_clear(&llc->fault, UINT32_MAX);
    return DPC_OK;
}
