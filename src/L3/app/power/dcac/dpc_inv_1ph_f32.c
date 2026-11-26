/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_inv_1ph_f32.c
 *  @brief 单相全桥逆变器控制实现（支持离网 PR 电压/电流双环与并网 SOGI-PLL 电流环）。
 *  @details
 *    两种运行模式：
 *      - 离网（OFFGRID）：内部正弦发生器经软启产生 v_ref，准 PR 电压外环输出电感电流参考
 *        i_ref，再经比例/PI 电流内环叠加电网前馈生成 SPWM 调制波；
 *      - 并网（GRID_TIED）：SOGI-PLL 锁定电网相位（连续 lock_samples 拍锁定后允许发波），
 *        按有功/无功幅值合成正弦电流参考 i_ref = ip*sin(θ) + iq*cos(θ) 送准 PR 电流环。
 */
#include "L3/app/power/dcac/dpc_inv_1ph_f32.h"
#include "L0/core/dpc_finite.h"

/* ============================================================================
 * 1. 参数校验、复位与初始化
 * ============================================================================ */
#include "L1/math/dpc_trig_f32.h"
#include <stddef.h>

static uint32_t dpc_priv_inv1_finite(const dpc_inv_1ph_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->freq_hz) && dpc_isfinite_f32(cfg->v_slew) &&
                      dpc_isfinite_f32(cfg->bus_min) && dpc_isfinite_f32(cfg->bus_trip) &&
                      dpc_isfinite_f32(cfg->vac_trip) && dpc_isfinite_f32(cfg->current_trip) &&
                      dpc_isfinite_f32(cfg->current_limit) && dpc_isfinite_f32(cfg->duty_guard) &&
                      dpc_isfinite_f32(cfg->lock_tol));
}

static void dpc_priv_inv1_reset(dpc_inv_1ph_f32_t *inv)
{
    inv->v_pr.core.state[0] = 0.0f;
    inv->v_pr.core.state[1] = 0.0f;
    inv->i_pr.core.state[0] = 0.0f;
    inv->i_pr.core.state[1] = 0.0f;
    dpc_softstart_reset_f32(&inv->v_start, 0.0f);
    (void)dpc_sinegen_reset_f32(&inv->sinegen, 0.0f);
    if (inv->mode == DPC_INV_1PH_GRID_TIE)
    {
        dpc_sogi_pll_reset_f32(&inv->pll);
    }
    inv->lock_cnt = 0u;
}

dpc_status_t dpc_inv_1ph_init_f32(dpc_inv_1ph_f32_t *inv, const dpc_inv_1ph_cfg_f32_t *cfg)
{
    if (inv == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_inv_1ph_f32_t empty = {0};
    *inv                                 = empty;
    if ((cfg == NULL) || (dpc_priv_inv1_finite(cfg) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->mode > DPC_INV_1PH_GRID_TIE) || (cfg->spwm_mode > DPC_SPWM_UNIPOLAR) || (cfg->ts < 1.0e-6f) ||
        (cfg->ts > 1.0e-3f) || (cfg->freq_hz < 40.0f) || (cfg->freq_hz > 400.0f) || (cfg->v_slew <= 0.0f) ||
        (cfg->v_slew > 1.0e6f) || (cfg->bus_min < 10.0f) || (cfg->bus_trip <= cfg->bus_min) ||
        (cfg->bus_trip > 1.0e6f) || (cfg->vac_trip <= 0.0f) || (cfg->vac_trip > 1.0e6f) ||
        (cfg->current_limit <= 0.0f) || (cfg->current_trip <= cfg->current_limit) || (cfg->current_trip > 1.0e6f) ||
        (cfg->duty_guard < 0.0f) || (cfg->duty_guard > 0.1f) || (cfg->lock_tol < 0.005f) || (cfg->lock_tol > 0.25f) ||
        (cfg->lock_samples < 10u) || (cfg->lock_samples > 20000u) || (cfg->i_pr.ts < cfg->ts) ||
        (cfg->i_pr.ts > cfg->ts) || (dpc_pr_init_f32(&inv->i_pr, &cfg->i_pr) != DPC_OK) ||
        (dpc_sinegen_init_f32(&inv->sinegen, cfg->freq_hz, cfg->ts, 1.0f, 0.0f) != DPC_OK) ||
        (dpc_softstart_init_f32(&inv->v_start, cfg->v_slew, cfg->ts) != DPC_OK))
    {
        *inv = empty;
        return DPC_ERR_RANGE;
    }
    if (cfg->mode == DPC_INV_1PH_OFFGRID)
    {
        if ((cfg->v_pr.ts < cfg->ts) || (cfg->v_pr.ts > cfg->ts) || (dpc_pr_init_f32(&inv->v_pr, &cfg->v_pr) != DPC_OK))
        {
            *inv = empty;
            return DPC_ERR_RANGE;
        }
    }
    else
    {
        if ((cfg->pll.srf.ts < cfg->ts) || (cfg->pll.srf.ts > cfg->ts) ||
            (dpc_sogi_pll_init_f32(&inv->pll, &cfg->pll) != DPC_OK))
        {
            *inv = empty;
            return DPC_ERR_RANGE;
        }
    }

    inv->bus_min      = cfg->bus_min;
    inv->bus_trip     = cfg->bus_trip;
    inv->vac_trip     = cfg->vac_trip;
    inv->i_trip       = cfg->current_trip;
    inv->i_limit      = cfg->current_limit;
    inv->guard        = cfg->duty_guard;
    inv->lock_tol     = cfg->lock_tol;
    inv->mode         = cfg->mode;
    inv->lock_samples = cfg->lock_samples;
    inv->spwm_mode    = cfg->spwm_mode;
    inv->ready        = 1u;
    return DPC_OK;
}

static uint32_t dpc_priv_inv1_check(const dpc_inv_1ph_f32_t *inv, const dpc_inv_1ph_in_f32_t *in)
{
    uint32_t mask = 0u;
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->enable > 1u) ||
        (dpc_isfinite_f32(in->vbus) == 0u) || (dpc_isfinite_f32(in->vac) == 0u) || (dpc_isfinite_f32(in->il) == 0u) ||
        (dpc_isfinite_f32(in->v_amp_ref) == 0u) || (dpc_isfinite_f32(in->ip_ref) == 0u) ||
        (dpc_isfinite_f32(in->iq_ref) == 0u))
    {
        return DPC_FAULT_INPUT;
    }
    if ((inv->mode == DPC_INV_1PH_OFFGRID) && ((in->v_amp_ref < 0.0f) || (in->v_amp_ref >= inv->vac_trip)))
    {
        return DPC_FAULT_INPUT;
    }
    if ((inv->mode == DPC_INV_1PH_GRID_TIE) && (in->grid_valid != 1u))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vbus < inv->bus_min) || (in->vbus > inv->bus_trip))
    {
        mask |= DPC_FAULT_BUS;
    }
    if ((in->vac >= inv->vac_trip) || (in->vac <= -inv->vac_trip))
    {
        mask |= DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->il >= inv->i_trip) || (in->il <= -inv->i_trip))
    {
        mask |= DPC_FAULT_OVERCURRENT;
    }
    return mask;
}

void dpc_inv_1ph_fast_step_f32(dpc_inv_1ph_f32_t *inv, const dpc_inv_1ph_in_f32_t *in, dpc_inv_1ph_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_inv_1ph_out_f32_t zero_out = {0};
    *out                                        = zero_out;
    if ((inv == NULL) || (inv->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        inv->armed = 1u;
        dpc_fault_set(&inv->fault, DPC_FAULT_INPUT);
        dpc_priv_inv1_reset(inv);
        out->faults = inv->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_inv1_reset(inv);
        inv->armed  = 0u;
        out->faults = inv->fault.active;
        return;
    }

    inv->armed                  = 1u;
    const uint32_t sample_fault = dpc_priv_inv1_check(inv, in);
    if (sample_fault != 0u)
    {
        dpc_fault_set(&inv->fault, sample_fault);
    }

    if (inv->fault.active != 0u)
    {
        dpc_priv_inv1_reset(inv);
        out->faults = inv->fault.active;
        return;
    }

    dpc_f32_t i_ref = 0.0f;
    dpc_f32_t v_ref = 0.0f;
    dpc_f32_t theta = 0.0f;

    if (inv->mode == DPC_INV_1PH_OFFGRID)
    {
        const dpc_f32_t amp = dpc_softstart_run_f32(&inv->v_start, in->v_amp_ref, 1u);
        theta               = inv->sinegen.phase;
        v_ref               = amp * dpc_sinegen_run_f32(&inv->sinegen);
        i_ref               = dpc_clamp_f32(dpc_pr_run_f32(&inv->v_pr, v_ref - in->vac), -inv->i_limit, inv->i_limit);
        out->locked         = 1u;
    }
    else
    {
        dpc_f32_t theta_pll = 0.0f;
        if (dpc_sogi_pll_run_checked_f32(&inv->pll, in->vac, &theta_pll) != DPC_OK)
        {
            dpc_fault_set(&inv->fault, DPC_FAULT_ESTIMATOR);
            dpc_priv_inv1_reset(inv);
            out->faults = inv->fault.active;
            return;
        }
        theta = theta_pll;
        const dpc_f32_t q_err = inv->pll.pll.q_error;
        if ((inv->pll.pll.d_axis > 0.3f) && (q_err > -inv->lock_tol) && (q_err < inv->lock_tol))
        {
            if (inv->lock_cnt < inv->lock_samples)
            {
                ++inv->lock_cnt;
            }
        }
        else
        {
            inv->lock_cnt = 0u;
        }
        out->theta = theta;
        if (inv->lock_cnt < inv->lock_samples)
        {
            /* 锁定未完成期间保持电流内环复位且不使能 PWM。 */
            inv->i_pr.core.state[0] = 0.0f;
            inv->i_pr.core.state[1] = 0.0f;
            out->locked             = 0u;
            out->pwm_enable         = 0u;
            return;
        }
        out->locked = 1u;

        dpc_sincos_f32_t sc;
        dpc_trig_sincos_f32(theta, &sc);
        const dpc_f32_t ip = dpc_clamp_f32(in->ip_ref, -inv->i_limit, inv->i_limit);
        const dpc_f32_t iq = dpc_clamp_f32(in->iq_ref, -inv->i_limit, inv->i_limit);
        /* SOGI-PLL 锁定时 cos(theta) 与电网电压同相，sin(theta) 滞后 90°。 */
        i_ref = dpc_clamp_f32(ip * sc.cos + iq * sc.sin, -inv->i_limit, inv->i_limit);
    }

    const dpc_f32_t v_ctrl = dpc_pr_run_f32(&inv->i_pr, i_ref - in->il) + in->vac;
    if (!dpc_isfinite_f32(v_ctrl) || !dpc_isfinite_f32(i_ref) || !dpc_isfinite_f32(v_ref) || !dpc_isfinite_f32(theta))
    {
        dpc_fault_set(&inv->fault, DPC_FAULT_NUMERIC);
        dpc_priv_inv1_reset(inv);
        *out        = zero_out;
        out->faults = inv->fault.active;
        return;
    }
    const dpc_f32_t mod = dpc_clamp_f32(v_ctrl / in->vbus, -1.0f, 1.0f);
    if (!dpc_isfinite_f32(mod) || (dpc_spwm_1ph_run_f32(mod, inv->guard, inv->spwm_mode, &out->spwm) != DPC_OK))
    {
        dpc_fault_set(&inv->fault, DPC_FAULT_NUMERIC);
        dpc_priv_inv1_reset(inv);
        *out        = zero_out;
        out->faults = inv->fault.active;
        return;
    }

    out->mod        = mod;
    out->v_ref      = v_ref;
    out->i_ref      = i_ref;
    out->theta      = theta;
    out->pwm_enable = 1u;
    out->faults     = 0u;
}

dpc_status_t dpc_inv_1ph_clear_f32(dpc_inv_1ph_f32_t *inv)
{
    if (inv == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((inv->ready == 0u) || (inv->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_fault_clear(&inv->fault, inv->fault.active);
    dpc_priv_inv1_reset(inv);
    return DPC_OK;
}
