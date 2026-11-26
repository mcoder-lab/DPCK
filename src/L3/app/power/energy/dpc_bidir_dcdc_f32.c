/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_bidir_dcdc_f32.c
 *  @brief 双向同步半桥 Buck/Boost DC-DC 控制实现：单连续占空比过零无扰切换与三模式管理。
 *  @details
 *    物理统一模型：上管占空比 d ∈ [d_min, d_max] 对应稳态 V_low = d * V_high，
 *    电感电流正向（HV->LV 降压充电）与负向（LV->HV 升压放电）采用同一套连续占空比
 *    d = v_low / v_high + PI(i_ref - i_l) 无缝穿越零电流点，消除 Buck/Boost 切态冲击。
 *    支持三模式：恒流（CURRENT）、低压稳压（LV_VOLT）与高压稳压（HV_VOLT）无扰切换。
 */
#include "L3/app/power/energy/dpc_bidir_dcdc_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 内部辅助：浮点区间隔断限幅 [lo, hi]。 */
static dpc_f32_t dpc_priv_bd_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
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

static uint32_t dpc_priv_bd_cfg_finite(const dpc_bidir_dcdc_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->hv_min) && dpc_isfinite_f32(cfg->hv_trip) &&
                      dpc_isfinite_f32(cfg->lv_min) && dpc_isfinite_f32(cfg->lv_trip) &&
                      dpc_isfinite_f32(cfg->i_charge_max) && dpc_isfinite_f32(cfg->i_discharge_max) &&
                      dpc_isfinite_f32(cfg->i_trip) && dpc_isfinite_f32(cfg->p_charge_max) &&
                      dpc_isfinite_f32(cfg->p_discharge_max) && dpc_isfinite_f32(cfg->i_slew) &&
                      dpc_isfinite_f32(cfg->duty_min) && dpc_isfinite_f32(cfg->duty_max));
}

static void dpc_priv_bd_reset(dpc_bidir_dcdc_f32_t *dc)
{
    dpc_pi_reset_f32(&dc->i_pi, 0.0f);
    dpc_pi_reset_f32(&dc->v_hv_pi, 0.0f);
    dpc_pi_reset_f32(&dc->v_lv_pi, 0.0f);
    dpc_ramp_reset_f32(&dc->i_ramp, 0.0f);
    dc->last_i_ref = 0.0f;
    dc->last_mode  = DPC_BIDIR_MODE_CURRENT;
}

/** @brief 初始化双向同步半桥 DC-DC 控制器（恒流/高压稳压/低压稳压三模式 + 功率限幅）。
 *  @details 校验高低压保护窗、充放电电流与功率上限、占空比边界及三套 PI 与电流斜坡参数；失败清零实例。
 *  @param[out] dc  双向 DC-DC 实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（须满足 lv_min < hv_min 且 i_trip > max(i_chg_max, i_dis_max)）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；高低压端滤波电容与防反接保护由硬件级负责。
 */
dpc_status_t dpc_bidir_dcdc_init_f32(dpc_bidir_dcdc_f32_t *dc, const dpc_bidir_dcdc_cfg_f32_t *cfg)
{
    static const dpc_bidir_dcdc_f32_t empty = {0};
    if (dc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *dc = empty;
    if ((cfg == NULL) || !dpc_priv_bd_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t i_max_both =
        (cfg->i_charge_max > cfg->i_discharge_max) ? cfg->i_charge_max : cfg->i_discharge_max;
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->hv_min <= 0.0f) || (cfg->hv_trip <= cfg->hv_min) ||
        (cfg->hv_trip > 3000.0f) || (cfg->lv_min <= 0.0f) || (cfg->lv_min >= cfg->hv_min) ||
        (cfg->lv_trip <= cfg->lv_min) || (cfg->lv_trip > cfg->hv_trip) || (cfg->i_charge_max <= 0.0f) ||
        (cfg->i_discharge_max <= 0.0f) || (cfg->i_trip <= i_max_both) || (cfg->i_trip > 1.0e4f) ||
        (cfg->p_charge_max <= 0.0f) || (cfg->p_charge_max > 1.0e7f) || (cfg->p_discharge_max <= 0.0f) ||
        (cfg->p_discharge_max > 1.0e7f) || (cfg->i_slew <= 0.0f) || (cfg->i_slew > 1.0e6f) ||
        (cfg->duty_min < 0.0f) || (cfg->duty_min > 0.2f) || (cfg->duty_max < 0.5f) || (cfg->duty_max > 0.98f) ||
        (cfg->i_pi.ts < cfg->ts) || (cfg->i_pi.ts > cfg->ts) || (cfg->v_hv_pi.ts < cfg->ts) ||
        (cfg->v_hv_pi.ts > cfg->ts) || (cfg->v_lv_pi.ts < cfg->ts) || (cfg->v_lv_pi.ts > cfg->ts) ||
        (cfg->i_pi.kp > 1.0e6f) || (cfg->i_pi.ki > 1.0e6f) || (cfg->v_hv_pi.kp > 1.0e6f) ||
        (cfg->v_hv_pi.ki > 1.0e6f) || (cfg->v_lv_pi.kp > 1.0e6f) || (cfg->v_lv_pi.ki > 1.0e6f) ||
        (dpc_pi_init_f32(&dc->i_pi, &cfg->i_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&dc->v_hv_pi, &cfg->v_hv_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&dc->v_lv_pi, &cfg->v_lv_pi) != DPC_OK) ||
        (dpc_ramp_init_f32(&dc->i_ramp, cfg->i_slew, cfg->i_slew, cfg->ts) != DPC_OK))
    {
        *dc = empty;
        return DPC_ERR_RANGE;
    }

    dc->hv_min    = cfg->hv_min;
    dc->hv_trip   = cfg->hv_trip;
    dc->lv_min    = cfg->lv_min;
    dc->lv_trip   = cfg->lv_trip;
    dc->i_chg_max = cfg->i_charge_max;
    dc->i_dis_max = cfg->i_discharge_max;
    dc->i_trip    = cfg->i_trip;
    dc->p_chg_max = cfg->p_charge_max;
    dc->p_dis_max = cfg->p_discharge_max;
    dc->duty_min  = cfg->duty_min;
    dc->duty_max  = cfg->duty_max;
    dpc_priv_bd_reset(dc);
    dc->ready = 1u;
    return DPC_OK;
}

/* 内部辅助：校验采样/互锁/模式枚举以及高低压欠过压与电感双向过流保护。 */
static uint32_t dpc_priv_bd_check(const dpc_bidir_dcdc_f32_t *dc, const dpc_bidir_dcdc_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->mode > DPC_BIDIR_MODE_LV_REG) ||
        !dpc_isfinite_f32(in->v_hv) || !dpc_isfinite_f32(in->v_lv) || !dpc_isfinite_f32(in->i_l) ||
        !dpc_isfinite_f32(in->i_ref) || !dpc_isfinite_f32(in->v_hv_ref) || !dpc_isfinite_f32(in->v_lv_ref))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->v_hv >= dc->hv_trip) || (in->v_lv >= dc->lv_trip))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->v_hv < dc->hv_min) || (in->v_lv < dc->lv_min))
    {
        return DPC_FAULT_BUS;
    }
    if ((in->i_l >= dc->i_trip) || (in->i_l <= -dc->i_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->mode == DPC_BIDIR_MODE_HV_REG) && ((in->v_hv_ref < dc->hv_min) || (in->v_hv_ref >= dc->hv_trip)))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->mode == DPC_BIDIR_MODE_LV_REG) && ((in->v_lv_ref < dc->lv_min) || (in->v_lv_ref >= dc->lv_trip)))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

/** @brief 双向同步半桥 DC-DC 快环单拍执行（动态功率限流 + 三模式无扰切换 + 单占空比过零）。
 *  @details
 *    阶段 1：安全封波初始化、采样/互锁/高低压与双向过流检测，故障锁存且保持 armed=1；
 *    阶段 2：按瞬时低压电压计算动态电流限幅 [i_lo, i_hi] = [-min(I_dis, P_dis/V_lv), min(I_chg, P_chg/V_lv)]；
 *    阶段 3：首次启动或切模时反算外环 PI 积分初值抵消比例跳变，执行 HV_REG / LV_REG / CURRENT 环；
 *    阶段 4：单连续占空比内环 d_high = (v_lv + PI(i_cmd - i_l)) / v_hv 配合方向抗饱和无缝穿越零电流。
 *  @param[in,out] dc  已初始化的双向 DC-DC 实例（单写者）。
 *  @param[in]     in  本拍高低压、电感电流（正为 HV->LV 充电，负为放电）、三模式给定与使能。
 *  @param[out]    out 完全覆写的上下管互补占空比、生效电流参考、潮流方向、PWM 许可与故障位。
 *  @note 快环 ISR 调用；上下管互补死区由硬件 PWM 模块保障。
 */
void dpc_bidir_dcdc_fast_step_f32(dpc_bidir_dcdc_f32_t *dc, const dpc_bidir_dcdc_in_f32_t *in,
                                  dpc_bidir_dcdc_out_f32_t *out)
{
    static const dpc_bidir_dcdc_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((dc == NULL) || (dc->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        dc->armed = 1u;
        dpc_fault_set(&dc->fault, DPC_FAULT_INPUT);
        out->faults = dc->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_bd_reset(dc);
        dc->armed   = 0u;
        out->faults = dc->fault.active;
        return;
    }

    const uint32_t was_armed = dc->armed;
    dc->armed                = 1u;
    dpc_fault_set(&dc->fault, dpc_priv_bd_check(dc, in));
    if (dc->fault.active != 0u)
    {
        out->faults = dc->fault.active;
        return;
    }

    /* 先结合瞬时低压端电压计算动态充/放电电流上下界，确保上电首拍与斜坡全程均不越功率限幅。 */
    const dpc_f32_t inv_lv  = 1.0f / in->v_lv;
    const dpc_f32_t i_p_chg = dc->p_chg_max * inv_lv;
    const dpc_f32_t i_p_dis = dc->p_dis_max * inv_lv;
    const dpc_f32_t i_hi    = (i_p_chg < dc->i_chg_max) ? i_p_chg : dc->i_chg_max;
    const dpc_f32_t i_lo    = -((i_p_dis < dc->i_dis_max) ? i_p_dis : dc->i_dis_max);

    /* 首次启动或运行模式切换时，抵消目标外环比例项并同步斜坡，实现真正无扰切换。 */
    if (was_armed == 0u)
    {
        dc->last_i_ref = dpc_priv_bd_clamp(in->i_l, i_lo, i_hi);
        dpc_ramp_reset_f32(&dc->i_ramp, dc->last_i_ref);
        const dpc_f32_t err_hv0 = in->v_hv_ref - in->v_hv;
        const dpc_f32_t err_lv0 = in->v_lv_ref - in->v_lv;
        dpc_pi_reset_f32(&dc->v_hv_pi, -dc->last_i_ref - (dc->v_hv_pi.kp * err_hv0));
        dpc_pi_reset_f32(&dc->v_lv_pi, dc->last_i_ref - (dc->v_lv_pi.kp * err_lv0));
        dpc_pi_reset_f32(&dc->i_pi, 0.0f);
        dc->last_mode = in->mode;
    }
    else if (in->mode != dc->last_mode)
    {
        dc->last_i_ref = dpc_priv_bd_clamp(dc->last_i_ref, i_lo, i_hi);
        if (in->mode == DPC_BIDIR_MODE_HV_REG)
        {
            const dpc_f32_t err_hv0 = in->v_hv_ref - in->v_hv;
            dpc_pi_reset_f32(&dc->v_hv_pi, -dc->last_i_ref - (dc->v_hv_pi.kp * err_hv0));
        }
        else if (in->mode == DPC_BIDIR_MODE_LV_REG)
        {
            const dpc_f32_t err_lv0 = in->v_lv_ref - in->v_lv;
            dpc_pi_reset_f32(&dc->v_lv_pi, dc->last_i_ref - (dc->v_lv_pi.kp * err_lv0));
        }
        dpc_ramp_reset_f32(&dc->i_ramp, dc->last_i_ref);
        dc->last_mode = in->mode;
    }

    dpc_f32_t i_cmd = 0.0f;
    if (in->mode == DPC_BIDIR_MODE_HV_REG)
    {
        /* 高压母线偏低（err > 0）→ 需低压放电（负电流）抬升母线；母线偏高 → 充电吸收。 */
        const dpc_f32_t err_hv = in->v_hv_ref - in->v_hv;
        const dpc_f32_t old_i  = dc->v_hv_pi.integ;
        const dpc_f32_t u_hv   = dpc_pi_run_f32(&dc->v_hv_pi, err_hv);
        i_cmd                  = -u_hv;
        if ((i_cmd > i_hi) && (err_hv < 0.0f))
        {
            dc->v_hv_pi.integ = old_i;
            i_cmd             = i_hi;
        }
        else if ((i_cmd < i_lo) && (err_hv > 0.0f))
        {
            dc->v_hv_pi.integ = old_i;
            i_cmd             = i_lo;
        }
        else
        {
            i_cmd = dpc_priv_bd_clamp(i_cmd, i_lo, i_hi);
        }
        dc->i_ramp.value = i_cmd;
        dc->last_i_ref   = i_cmd;
    }
    else if (in->mode == DPC_BIDIR_MODE_LV_REG)
    {
        /* 低压母线偏低（err > 0）→ 正向充电；偏高 → 反向放电。 */
        const dpc_f32_t err_lv = in->v_lv_ref - in->v_lv;
        const dpc_f32_t old_i  = dc->v_lv_pi.integ;
        const dpc_f32_t u_lv   = dpc_pi_run_f32(&dc->v_lv_pi, err_lv);
        i_cmd                  = u_lv;
        if ((i_cmd > i_hi) && (err_lv > 0.0f))
        {
            dc->v_lv_pi.integ = old_i;
            i_cmd             = i_hi;
        }
        else if ((i_cmd < i_lo) && (err_lv < 0.0f))
        {
            dc->v_lv_pi.integ = old_i;
            i_cmd             = i_lo;
        }
        else
        {
            i_cmd = dpc_priv_bd_clamp(i_cmd, i_lo, i_hi);
        }
        dc->i_ramp.value = i_cmd;
        dc->last_i_ref   = i_cmd;
    }
    else
    {
        const dpc_f32_t i_clamped = dpc_priv_bd_clamp(in->i_ref, i_lo, i_hi);
        const dpc_f32_t i_ramped  = dpc_ramp_run_f32(&dc->i_ramp, i_clamped);
        /* 对斜坡输出二次钳位至动态功率边界，防止电压突升或回落期间瞬时超功率。 */
        i_cmd            = dpc_priv_bd_clamp(i_ramped, i_lo, i_hi);
        dc->i_ramp.value = i_cmd;
        dc->last_i_ref   = i_cmd;
    }

    /* 单一连续同步半桥电流内环：v_sw = v_lv + PI(i_cmd - i_l), d_high = v_sw / v_hv。 */
    const dpc_f32_t err_i = i_cmd - in->i_l;
    const dpc_f32_t old_u = dc->i_pi.integ;
    const dpc_f32_t v_cor = dpc_pi_run_f32(&dc->i_pi, err_i);
    const dpc_f32_t d_raw = (in->v_lv + v_cor) / in->v_hv;
    dpc_f32_t       d_hi  = d_raw;
    if (d_raw > dc->duty_max)
    {
        d_hi = dc->duty_max;
        if (err_i > 0.0f)
        {
            dc->i_pi.integ = old_u;
        }
    }
    else if (d_raw < dc->duty_min)
    {
        d_hi = dc->duty_min;
        if (err_i < 0.0f)
        {
            dc->i_pi.integ = old_u;
        }
    }

    const dpc_f32_t d_lo  = 1.0f - d_hi;
    const dpc_f32_t p_lv  = in->v_lv * in->i_l;
    if (!dpc_isfinite_f32(d_hi) || !dpc_isfinite_f32(d_lo) || !dpc_isfinite_f32(p_lv))
    {
        dpc_fault_set(&dc->fault, DPC_FAULT_NUMERIC);
        *out        = off;
        out->faults = dc->fault.active;
        return;
    }

    out->duty_high    = d_hi;
    out->duty_low     = d_lo;
    out->i_ref_active = i_cmd;
    out->power_lv     = p_lv;
    if (in->i_l > 0.05f)
    {
        out->flow_dir = DPC_BIDIR_FLOW_CHARGE;
    }
    else if (in->i_l < -0.05f)
    {
        out->flow_dir = DPC_BIDIR_FLOW_DISCHARGE;
    }
    else
    {
        out->flow_dir = DPC_BIDIR_FLOW_IDLE;
    }
    out->pwm_enable = 1u;
    out->faults     = 0u;
}

/** @brief 停机确认（armed==0）后清除双向 DC-DC 故障锁存并复位全部三环与斜坡状态。
 *  @param[in,out] dc 已初始化的双向 DC-DC 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_bidir_dcdc_clear_f32(dpc_bidir_dcdc_f32_t *dc)
{
    if (dc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dc->ready == 0u) || (dc->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_bd_reset(dc);
    dpc_fault_clear(&dc->fault, UINT32_MAX);
    return DPC_OK;
}
