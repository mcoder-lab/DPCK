/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mppt_f32.c
 *  @brief 光伏 MPPT 控制实现：扰动观察（P&O）、变步长电导增量（INC）、全局扫描与限功率回退。
 *  @details
 *    状态流转：OFF -> TRACK(P&O 或变步长 INC 寻优) <-> SCAN(定期/手动全压扫描跳出局部遮挡峰)
 *             <-> CURTAIL(功率超限主动抬升 V_pv 向开路侧退功) -> FAULT。
 *    外环输出：经一阶滤波测算光伏功率，输出限速电压参考 v_ref 供下游 Boost/FSBB 端口电压环跟踪。
 */
#include "L3/app/power/energy/dpc_mppt_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 内部辅助：浮点区间钳位 [lo, hi]。 */
static dpc_f32_t dpc_priv_mppt_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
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

static dpc_f32_t dpc_priv_mppt_abs(dpc_f32_t x)
{
    return (x < 0.0f) ? -x : x;
}

static uint32_t dpc_priv_mppt_cfg_finite(const dpc_mppt_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->v_min) && dpc_isfinite_f32(cfg->v_max) &&
                      dpc_isfinite_f32(cfg->v_init) && dpc_isfinite_f32(cfg->step_min) &&
                      dpc_isfinite_f32(cfg->step_max) && dpc_isfinite_f32(cfg->inc_gain) &&
                      dpc_isfinite_f32(cfg->power_deadband) && dpc_isfinite_f32(cfg->dv_eps) &&
                      dpc_isfinite_f32(cfg->scan_step_v) && dpc_isfinite_f32(cfg->curtail_gain) &&
                      dpc_isfinite_f32(cfg->v_slew) && dpc_isfinite_f32(cfg->filter_tau) &&
                      dpc_isfinite_f32(cfg->v_trip) && dpc_isfinite_f32(cfg->i_trip));
}

static void dpc_priv_mppt_reset(dpc_mppt_f32_t *mppt)
{
    dpc_lpf1_reset_f32(&mppt->v_lpf, mppt->v_init);
    dpc_lpf1_reset_f32(&mppt->i_lpf, 0.0f);
    dpc_ramp_reset_f32(&mppt->v_ramp, mppt->v_init);
    mppt->v_target     = mppt->v_init;
    mppt->v_prev       = mppt->v_init;
    mppt->i_prev       = 0.0f;
    mppt->p_prev       = 0.0f;
    mppt->dir          = 1.0f;
    mppt->best_scan_v  = mppt->v_init;
    mppt->best_scan_p  = 0.0f;
    mppt->div_cnt      = 0u;
    mppt->scan_timer   = 0u;
    mppt->scanning     = 0u;
    mppt->scan_started = 0u;
    mppt->has_prev     = 0u;
    mppt->state        = DPC_MPPT_STATE_OFF;
}

/** @brief 初始化光伏 MPPT 控制器（含电压/电流低通滤波、参考斜坡与寻优/扫描参数）。
 *  @details 校验 PV 工作电压窗、步长边界、全局扫描步进、限功增益与过压过流阈值；失败清零实例。
 *  @param[out] mppt MPPT 实例指针（不可为 NULL）。
 *  @param[in]  cfg  配置结构体（支持 P&O 与变步长 INC 两种算法）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；update_div 控制 MPPT 扰动节拍与快环采样节拍的分频比。
 */
dpc_status_t dpc_mppt_init_f32(dpc_mppt_f32_t *mppt, const dpc_mppt_cfg_f32_t *cfg)
{
    static const dpc_mppt_f32_t empty = {0};
    if (mppt == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *mppt = empty;
    if ((cfg == NULL) || !dpc_priv_mppt_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-5f) || (cfg->ts > 0.1f) || (cfg->update_div < 1u) || (cfg->update_div > 10000u) ||
        (cfg->algo > DPC_MPPT_ALGO_INC) || (cfg->v_min <= 0.0f) || (cfg->v_max <= cfg->v_min) ||
        (cfg->v_max > 2000.0f) || (cfg->v_init < cfg->v_min) || (cfg->v_init > cfg->v_max) ||
        (cfg->step_min <= 0.0f) || (cfg->step_max < cfg->step_min) || (cfg->step_max > (cfg->v_max - cfg->v_min)) ||
        (cfg->inc_gain < 0.0f) || (cfg->inc_gain > 1.0e4f) || (cfg->power_deadband < 0.0f) ||
        (cfg->power_deadband > 1.0e5f) || (cfg->dv_eps <= 0.0f) || (cfg->dv_eps > 10.0f) ||
        (cfg->scan_step_v <= 0.0f) || (cfg->scan_step_v > (cfg->v_max - cfg->v_min)) || (cfg->curtail_gain <= 0.0f) ||
        (cfg->curtail_gain > 100.0f) || (cfg->v_slew <= 0.0f) || (cfg->v_slew > 1.0e6f) ||
        (cfg->filter_tau <= 0.0f) || (cfg->filter_tau > 10.0f) || (cfg->v_trip <= cfg->v_max) ||
        (cfg->v_trip > 3000.0f) || (cfg->i_trip <= 0.0f) || (cfg->i_trip > 1.0e4f) ||
        (dpc_lpf1_init_f32(&mppt->v_lpf, cfg->ts, cfg->filter_tau) != DPC_OK) ||
        (dpc_lpf1_init_f32(&mppt->i_lpf, cfg->ts, cfg->filter_tau) != DPC_OK) ||
        (dpc_ramp_init_f32(&mppt->v_ramp, cfg->v_slew, cfg->v_slew, cfg->ts) != DPC_OK))
    {
        *mppt = empty;
        return DPC_ERR_RANGE;
    }

    mppt->v_min        = cfg->v_min;
    mppt->v_max        = cfg->v_max;
    mppt->v_init       = cfg->v_init;
    mppt->step_min     = cfg->step_min;
    mppt->step_max     = cfg->step_max;
    mppt->inc_gain     = cfg->inc_gain;
    mppt->p_deadband   = cfg->power_deadband;
    mppt->dv_eps       = cfg->dv_eps;
    mppt->scan_step_v  = cfg->scan_step_v;
    mppt->curtail_gain = cfg->curtail_gain;
    mppt->v_trip       = cfg->v_trip;
    mppt->i_trip       = cfg->i_trip;
    mppt->update_div   = cfg->update_div;
    mppt->algo         = cfg->algo;
    mppt->scan_period  = cfg->scan_period_steps;
    dpc_priv_mppt_reset(mppt);
    mppt->ready = 1u;
    return DPC_OK;
}

/* 内部辅助：校验采样有效、互锁、光伏端口过压与过流保护。 */
static uint32_t dpc_priv_mppt_check_sample(const dpc_mppt_f32_t *mppt, const dpc_mppt_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->trigger_scan > 1u) ||
        !dpc_isfinite_f32(in->v_pv) || !dpc_isfinite_f32(in->i_pv) || !dpc_isfinite_f32(in->p_limit))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->v_pv < -5.0f) || (in->v_pv >= mppt->v_trip))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->i_pv >= mppt->i_trip) || (in->i_pv <= -mppt->i_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    return 0u;
}

static void dpc_priv_mppt_update_po(dpc_mppt_f32_t *mppt, dpc_f32_t v_f, dpc_f32_t p_f)
{
    const dpc_f32_t dp = p_f - mppt->p_prev;
    const dpc_f32_t dv = v_f - mppt->v_prev;
    if (dpc_priv_mppt_abs(dp) > mppt->p_deadband)
    {
        if (dp > 0.0f)
        {
            mppt->dir = (dv >= 0.0f) ? 1.0f : -1.0f;
        }
        else
        {
            mppt->dir = (dv >= 0.0f) ? -1.0f : 1.0f;
        }
    }
    mppt->v_target = dpc_priv_mppt_clamp(mppt->v_target + mppt->dir * mppt->step_min, mppt->v_min, mppt->v_max);
}

static void dpc_priv_mppt_update_inc(dpc_mppt_f32_t *mppt, dpc_f32_t v_f, dpc_f32_t i_f)
{
    const dpc_f32_t dv = v_f - mppt->v_prev;
    const dpc_f32_t di = i_f - mppt->i_prev;
    if (dpc_priv_mppt_abs(dv) < mppt->dv_eps)
    {
        if (dpc_priv_mppt_abs(di) > 1.0e-4f)
        {
            const dpc_f32_t sign = (di > 0.0f) ? 1.0f : -1.0f;
            mppt->v_target = dpc_priv_mppt_clamp(mppt->v_target + sign * mppt->step_min, mppt->v_min, mppt->v_max);
        }
        return;
    }

    const dpc_f32_t v_safe = (v_f > mppt->v_min) ? v_f : mppt->v_min;
    const dpc_f32_t cond   = (di / dv) + (i_f / v_safe);
    const dpc_f32_t mag    = dpc_priv_mppt_abs(cond);
    dpc_f32_t       step   = mppt->step_min;
    if (mppt->inc_gain > 0.0f)
    {
        step = dpc_priv_mppt_clamp(mppt->inc_gain * mag, mppt->step_min, mppt->step_max);
    }
    if (mag > 1.0e-5f)
    {
        const dpc_f32_t sign = (cond > 0.0f) ? 1.0f : -1.0f;
        mppt->v_target       = dpc_priv_mppt_clamp(mppt->v_target + sign * step, mppt->v_min, mppt->v_max);
    }
}

static uint32_t dpc_priv_mppt_decide(dpc_mppt_f32_t *mppt, dpc_f32_t v_f, dpc_f32_t i_f, dpc_f32_t p_f,
                                     dpc_f32_t p_limit, uint32_t trigger_scan)
{
    /* 1. 限功率回退优先：功率超过上限时平滑右移（向 Voc），死区内保持，已限功略低时平滑回调。 */
    if (p_limit > 0.0f)
    {
        if (p_f > (p_limit + mppt->p_deadband))
        {
            const dpc_f32_t step = dpc_priv_mppt_clamp(mppt->curtail_gain * (p_f - p_limit), 0.0f, mppt->step_max);
            mppt->scanning       = 0u;
            mppt->scan_started   = 0u;
            mppt->v_target       = dpc_priv_mppt_clamp(mppt->v_target + step, mppt->v_min, mppt->v_max);
            return DPC_MPPT_STATE_CURTAIL;
        }
        if (p_f >= (p_limit - mppt->p_deadband))
        {
            mppt->scanning     = 0u;
            mppt->scan_started = 0u;
            return DPC_MPPT_STATE_CURTAIL;
        }
        if ((mppt->state == DPC_MPPT_STATE_CURTAIL) && (mppt->v_target > mppt->v_min))
        {
            const dpc_f32_t step = dpc_priv_mppt_clamp(mppt->curtail_gain * (p_limit - p_f), 0.0f, mppt->step_max);
            if (p_f >= (mppt->p_prev - mppt->p_deadband))
            {
                mppt->v_target = dpc_priv_mppt_clamp(mppt->v_target - step, mppt->v_min, mppt->v_max);
                return DPC_MPPT_STATE_CURTAIL;
            }
        }
    }

    /* 2. 触发或执行局部遮挡全局电压扫描。 */
    if ((mppt->scanning == 0u) &&
        ((trigger_scan == 1u) || ((mppt->scan_period > 0u) && (mppt->scan_timer >= mppt->scan_period))))
    {
        mppt->scanning     = 1u;
        mppt->scan_started = 0u;
        mppt->scan_timer   = 0u;
        mppt->best_scan_p  = -1.0f;
        mppt->best_scan_v  = mppt->v_min;
        mppt->v_target     = mppt->v_min;
        return DPC_MPPT_STATE_SCAN;
    }

    if (mppt->scanning != 0u)
    {
        /* 等待输出斜坡到位后再评估功率与推进下一步，避免在电压回落过渡期锁存虚假峰值。 */
        if (dpc_priv_mppt_abs(mppt->v_ramp.value - mppt->v_target) > 1.0e-3f)
        {
            return DPC_MPPT_STATE_SCAN;
        }
        if (mppt->scan_started != 0u)
        {
            if (p_f > mppt->best_scan_p)
            {
                mppt->best_scan_p = p_f;
                mppt->best_scan_v = v_f;
            }
            if (mppt->v_target >= mppt->v_max)
            {
                mppt->scanning     = 0u;
                mppt->scan_started = 0u;
                mppt->v_target     = dpc_priv_mppt_clamp(mppt->best_scan_v, mppt->v_min, mppt->v_max);
                mppt->has_prev     = 0u;
                return DPC_MPPT_STATE_TRACK;
            }
            mppt->v_target = dpc_priv_mppt_clamp(mppt->v_target + mppt->scan_step_v, mppt->v_min, mppt->v_max);
        }
        else
        {
            mppt->scan_started = 1u;
        }
        return DPC_MPPT_STATE_SCAN;
    }

    /* 3. 常规 MPPT 追踪（P&O 或变步长 INC）。 */
    if (mppt->scan_period > 0u)
    {
        ++mppt->scan_timer;
    }
    if (mppt->has_prev == 0u)
    {
        mppt->has_prev = 1u;
        mppt->v_target = dpc_priv_mppt_clamp(mppt->v_target + mppt->dir * mppt->step_min, mppt->v_min, mppt->v_max);
        return DPC_MPPT_STATE_TRACK;
    }

    if (mppt->algo == DPC_MPPT_ALGO_INC)
    {
        dpc_priv_mppt_update_inc(mppt, v_f, i_f);
    }
    else
    {
        dpc_priv_mppt_update_po(mppt, v_f, p_f);
    }
    return DPC_MPPT_STATE_TRACK;
}

/** @brief 光伏 MPPT 单拍步进（滤波测功 + 分频扰动决策 + 斜坡平滑输出 v_ref）。
 *  @details
 *    阶段 1：安全清零输出、检查采样/互锁/过压/过流并维护 armed 停机联锁；
 *    阶段 2：对 V_pv/I_pv 做一阶低通滤波计算平滑功率 p_f；
 *    阶段 3：满 update_div 拍触发一次寻优决策（优先级：限功 CURTAIL > 全局扫描 SCAN > P&O/INC）；
 *    阶段 4：经 v_ramp 限速输出光伏端口电压参考 v_ref 并校验数值有限性。
 *  @param[in,out] mppt 已初始化的 MPPT 实例（单写者）。
 *  @param[in]     in   本拍光伏电压/电流、限功率上限（<=0 不限）、扫描触发与使能信号。
 *  @param[out]    out  完全覆写的限速参考电压 v_ref、滤波功率、当前状态、有效标志与故障位。
 *  @note 可直接运行在功率级外环或慢环 ISR，输出的 v_ref 送下游 Boost/FSBB 控制。
 */
void dpc_mppt_fast_step_f32(dpc_mppt_f32_t *mppt, const dpc_mppt_in_f32_t *in, dpc_mppt_out_f32_t *out)
{
    static const dpc_mppt_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((mppt == NULL) || (mppt->ready == 0u))
    {
        out->state  = DPC_MPPT_STATE_FAULT;
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        mppt->armed = 1u;
        dpc_fault_set(&mppt->fault, DPC_FAULT_INPUT);
        out->state  = DPC_MPPT_STATE_FAULT;
        out->faults = mppt->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_mppt_reset(mppt);
        mppt->armed = 0u;
        out->state  = (mppt->fault.active != 0u) ? DPC_MPPT_STATE_FAULT : DPC_MPPT_STATE_OFF;
        out->faults = mppt->fault.active;
        return;
    }

    mppt->armed = 1u;
    dpc_fault_set(&mppt->fault, dpc_priv_mppt_check_sample(mppt, in));
    if (mppt->fault.active != 0u)
    {
        out->state  = DPC_MPPT_STATE_FAULT;
        out->faults = mppt->fault.active;
        return;
    }

    const dpc_f32_t v_f = dpc_lpf1_run_f32(&mppt->v_lpf, in->v_pv);
    const dpc_f32_t i_f = dpc_lpf1_run_f32(&mppt->i_lpf, in->i_pv);
    const dpc_f32_t p_f = v_f * i_f;

    if (mppt->state == DPC_MPPT_STATE_OFF)
    {
        mppt->state = DPC_MPPT_STATE_TRACK;
    }
    ++mppt->div_cnt;
    if (mppt->div_cnt >= mppt->update_div)
    {
        mppt->div_cnt     = 0u;
        out->mppt_updated = 1u;
        mppt->state       = dpc_priv_mppt_decide(mppt, v_f, i_f, p_f, in->p_limit, in->trigger_scan);
        mppt->v_prev      = v_f;
        mppt->i_prev      = i_f;
        mppt->p_prev      = p_f;
    }

    const dpc_f32_t v_ref = dpc_ramp_run_f32(&mppt->v_ramp, mppt->v_target);
    if (!dpc_isfinite_f32(v_ref) || !dpc_isfinite_f32(p_f))
    {
        dpc_fault_set(&mppt->fault, DPC_FAULT_NUMERIC);
        mppt->state = DPC_MPPT_STATE_FAULT;
        *out        = off;
        out->state  = DPC_MPPT_STATE_FAULT;
        out->faults = mppt->fault.active;
        return;
    }

    out->v_ref       = v_ref;
    out->v_target    = mppt->v_target;
    out->p_filt      = p_f;
    out->best_scan_v = mppt->best_scan_v;
    out->best_scan_p = mppt->best_scan_p;
    out->state       = mppt->state;
    out->ref_valid   = 1u;
    out->faults      = 0u;
}

/** @brief 停机确认（armed==0）后清除 MPPT 故障锁存并复位滤波器与扫描状态。
 *  @param[in,out] mppt 已初始化的 MPPT 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 后再显式调用。
 */
dpc_status_t dpc_mppt_clear_f32(dpc_mppt_f32_t *mppt)
{
    if (mppt == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((mppt->ready == 0u) || (mppt->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_mppt_reset(mppt);
    dpc_fault_clear(&mppt->fault, UINT32_MAX);
    return DPC_OK;
}
