/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_psfb_f32.c
 *  @brief 移相全桥（PSFB）双环控制、轻载 Burst 门控与故障保护实现。
 *  @details
 *    控制框图：v_ref(预偏置软启动) - vout -> 电压外环 PI -> i_ref -> 原边电流内环 PI ->
 *    滞后桥臂移相角 phi（归一化 [0, phi_max]）；轻载且软启结束后可启用滞回 Burst 节能。
 */
#include "L3/app/power/dcdc/dpc_psfb_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 内部辅助：校验 PSFB 配置中所有浮点参数的有限性。 */
static uint32_t dpc_priv_psfb_finite(const dpc_psfb_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->slew) && dpc_isfinite_f32(cfg->v_in_min) &&
                      dpc_isfinite_f32(cfg->v_in_max) && dpc_isfinite_f32(cfg->v_out_trip) &&
                      dpc_isfinite_f32(cfg->i_pri_trip) && dpc_isfinite_f32(cfg->i_out_trip) &&
                      dpc_isfinite_f32(cfg->duty_eff_max) && dpc_isfinite_f32(cfg->burst_ref_max));
}

static void dpc_priv_psfb_reset(dpc_psfb_f32_t *p)
{
    dpc_pi_reset_f32(&p->outer, 0.0f);
    dpc_pi_reset_f32(&p->inner, 0.0f);
    dpc_softstart_reset_f32(&p->start, 0.0f);
    if (p->burst_enable != 0u)
    {
        dpc_burst_reset_f32(&p->burst);
    }
}

/** @brief 初始化移相全桥（PSFB）电压/电流双环、软启动与可选轻载 Burst 门控。
 *  @details 预计算 inv_burst_max = 1 / burst_ref_max 消除快环除法；失败自动清零实例。
 *  @param[out] psfb PSFB 实例指针（不可为 NULL）。
 *  @param[in]  cfg  配置结构体（含原/副边过流门限、最大有效占空比、Burst 与双环 PI）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；duty_eff_max 上限 0.90 以预留谐振换流死区余量。
 */
dpc_status_t dpc_psfb_init_f32(dpc_psfb_f32_t *psfb, const dpc_psfb_cfg_f32_t *cfg)
{
    if (psfb == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_psfb_f32_t empty = {0};
    *psfb                             = empty;
    if ((cfg == NULL) || (dpc_priv_psfb_finite(cfg) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->slew <= 0.0f) || (cfg->slew > 1.0e6f) ||
        (cfg->v_in_min < 1.0e-3f) || (cfg->v_in_max <= cfg->v_in_min) || (cfg->v_in_max > 1.0e6f) ||
        (cfg->v_out_trip <= 0.0f) || (cfg->v_out_trip > 1.0e6f) || (cfg->i_pri_trip <= 0.0f) ||
        (cfg->i_pri_trip > 1.0e6f) || (cfg->i_out_trip <= 0.0f) || (cfg->i_out_trip > 1.0e6f) ||
        (cfg->duty_eff_max <= 0.1f) || (cfg->duty_eff_max > 0.90f) || (cfg->burst_ref_max <= 0.0f) ||
        (cfg->burst_ref_max > 1.0e6f) || (cfg->burst_enable > 1u) || (cfg->outer.ts < cfg->ts) ||
        (cfg->outer.ts > cfg->ts) || (cfg->inner.ts < cfg->ts) || (cfg->inner.ts > cfg->ts) ||
        (cfg->outer.kp > 1.0e6f) || (cfg->outer.ki > 1.0e6f) || (cfg->inner.kp > 1.0e6f) ||
        (cfg->inner.ki > 1.0e6f) || (cfg->outer.out_min > 0.0f) || (cfg->outer.out_max < 0.0f) ||
        (cfg->inner.out_min < 0.0f) || (cfg->inner.out_max > cfg->duty_eff_max) ||
        (dpc_pi_init_f32(&psfb->outer, &cfg->outer) != DPC_OK) ||
        (dpc_pi_init_f32(&psfb->inner, &cfg->inner) != DPC_OK) ||
        (dpc_softstart_init_f32(&psfb->start, cfg->slew, cfg->ts) != DPC_OK))
    {
        *psfb = empty;
        return DPC_ERR_RANGE;
    }
    if ((cfg->burst_enable == 1u) && (dpc_burst_init_f32(&psfb->burst, &cfg->burst) != DPC_OK))
    {
        *psfb = empty;
        return DPC_ERR_RANGE;
    }

    psfb->v_in_min      = cfg->v_in_min;
    psfb->v_in_max      = cfg->v_in_max;
    psfb->v_out_trip    = cfg->v_out_trip;
    psfb->i_pri_trip    = cfg->i_pri_trip;
    psfb->i_out_trip    = cfg->i_out_trip;
    psfb->d_eff_max     = cfg->duty_eff_max;
    psfb->inv_burst_max = 1.0f / cfg->burst_ref_max;
    psfb->burst_enable  = cfg->burst_enable;
    psfb->ready         = 1u;
    return DPC_OK;
}

static uint32_t dpc_priv_psfb_check(const dpc_psfb_f32_t *p, const dpc_psfb_in_f32_t *in)
{
    uint32_t mask = 0u;
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->enable > 1u) ||
        (dpc_isfinite_f32(in->vin) == 0u) || (dpc_isfinite_f32(in->vout) == 0u) ||
        (dpc_isfinite_f32(in->i_pri) == 0u) || (dpc_isfinite_f32(in->i_out) == 0u) ||
        (dpc_isfinite_f32(in->reference) == 0u) || (in->reference < 0.0f) || (in->reference >= p->v_out_trip))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vin < p->v_in_min) || (in->vin > p->v_in_max))
    {
        mask |= DPC_FAULT_BUS;
    }
    if ((in->vout >= p->v_out_trip) || (in->vout < -0.5f))
    {
        mask |= DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->i_pri >= p->i_pri_trip) || (in->i_pri <= -p->i_pri_trip) || (in->i_out >= p->i_out_trip) ||
        (in->i_out <= -p->i_out_trip))
    {
        mask |= DPC_FAULT_OVERCURRENT;
    }
    return mask;
}

/** @brief 移相全桥（PSFB）快环单拍执行（预偏置软启 + 双环移相 + 轻载 Burst 门控）。
 *  @details
 *    阶段 1：安全封波初始化、采样/互锁/原副边双过流校验与 armed 停机联锁；
 *    阶段 2：使能上升沿以实测 vout 播种软启起点，外环 PI 输出副边电流参考 i_ref；
 *    阶段 3：软启完成后按归一化负载 i_ref/burst_ref_max 执行滞回 Burst 休眠（休眠清内环）；
 *    阶段 4：内环 PI 输出有效占空比 d_eff，超前臂相位 0、滞后臂相对移相 0.5*d_eff（0..162°）。
 *  @param[in,out] psfb 已初始化的 PSFB 实例（单写者）。
 *  @param[in]     in   本拍原边母线、输出电压、原/副边电流、给定电压与硬件互锁状态。
 *  @param[out]    out  完全覆写的有效占空比、超前/滞后相位、Burst 门控、PWM 许可与故障位。
 *  @note 快环 ISR 调用；磁偏隔直与 ZVS 自适应死区须由硬件独立保证。
 */
void dpc_psfb_fast_step_f32(dpc_psfb_f32_t *psfb, const dpc_psfb_in_f32_t *in, dpc_psfb_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_psfb_out_f32_t zero_out = {0};
    *out                                     = zero_out;
    if ((psfb == NULL) || (psfb->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        psfb->armed = 1u;
        dpc_fault_set(&psfb->fault, DPC_FAULT_INPUT);
        dpc_priv_psfb_reset(psfb);
        out->faults = psfb->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_psfb_reset(psfb);
        psfb->armed = 0u;
        out->faults = psfb->fault.active;
        return;
    }

    const uint32_t was_armed    = psfb->armed;
    psfb->armed                 = 1u;
    const uint32_t sample_fault = dpc_priv_psfb_check(psfb, in);
    if (sample_fault != 0u)
    {
        dpc_fault_set(&psfb->fault, sample_fault);
    }

    if (psfb->fault.active != 0u)
    {
        dpc_priv_psfb_reset(psfb);
        out->faults = psfb->fault.active;
        return;
    }

    if (was_armed == 0u)
    {
        /* 预偏置软启动：以实测输出电压钳位至 [0, reference] 起坡，避免副边预充电容冲击。 */
        dpc_f32_t seed = (in->vout > 0.0f) ? in->vout : 0.0f;
        if (seed > in->reference)
        {
            seed = in->reference;
        }
        dpc_softstart_reset_f32(&psfb->start, seed);
    }
    const dpc_f32_t v_ref = dpc_softstart_run_f32(&psfb->start, in->reference, 1u);
    const dpc_f32_t i_ref = dpc_pi_run_f32(&psfb->outer, v_ref - in->vout);
    if (!dpc_isfinite_f32(v_ref) || !dpc_isfinite_f32(i_ref))
    {
        dpc_fault_set(&psfb->fault, DPC_FAULT_NUMERIC);
        dpc_priv_psfb_reset(psfb);
        *out        = zero_out;
        out->faults = psfb->fault.active;
        return;
    }

    uint32_t gate = 1u;
    if ((psfb->burst_enable == 1u) && (v_ref >= in->reference))
    {
        dpc_f32_t norm_load = i_ref * psfb->inv_burst_max;
        if (norm_load < 0.0f)
        {
            norm_load = 0.0f;
        }
        else if (norm_load > 1.0f)
        {
            norm_load = 1.0f;
        }
        gate = dpc_burst_run_f32(&psfb->burst, norm_load, 1u);
    }

    out->ramp_ref    = v_ref;
    out->current_ref = i_ref;
    out->burst_gate  = gate;
    if (gate == 0u)
    {
        dpc_pi_reset_f32(&psfb->inner, 0.0f);
        out->pwm_enable = 0u;
        return;
    }

    dpc_f32_t d_eff = dpc_pi_run_f32(&psfb->inner, i_ref - in->i_out);
    if (!dpc_isfinite_f32(d_eff))
    {
        dpc_fault_set(&psfb->fault, DPC_FAULT_NUMERIC);
        dpc_priv_psfb_reset(psfb);
        *out        = zero_out;
        out->faults = psfb->fault.active;
        return;
    }
    if (d_eff < 0.0f)
    {
        d_eff = 0.0f;
    }
    else if (d_eff > psfb->d_eff_max)
    {
        d_eff = psfb->d_eff_max;
    }

    out->effective_duty = d_eff;
    out->leading_phase  = 0.0f;
    out->lagging_phase  = 0.5f * d_eff;
    out->leg_duty       = 0.5f;
    out->pwm_enable     = 1u;
    out->faults         = 0u;
}

/** @brief 停机确认（armed==0）后清除 PSFB 故障锁存并复位双环与 Burst 状态。
 *  @param[in,out] psfb 已初始化的 PSFB 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须在外部观测到 enable==0 后显式调用。
 */
dpc_status_t dpc_psfb_clear_f32(dpc_psfb_f32_t *psfb)
{
    if (psfb == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((psfb->ready == 0u) || (psfb->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_fault_clear(&psfb->fault, psfb->fault.active);
    dpc_priv_psfb_reset(psfb);
    return DPC_OK;
}
