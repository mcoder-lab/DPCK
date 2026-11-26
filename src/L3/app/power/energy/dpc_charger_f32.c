/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_charger_f32.c
 *  @brief 多段电池充电器状态机、温度电压补偿、热降额及 Wh/Ah 累计实现。
 *  @details
 *    充电阶段机：IDLE -> PRECHARGE(低倍率涓流唤醒深度放电电芯) -> CC(恒流快充) ->
 *    CV(恒压吸收，电流降至截止阈值后转浮充或充满) -> FLOAT(浮充维持) / DONE。
 *    热管理与双环：根据电芯温度做 NTC 电压温补与功率热降额，电压环与电流环取最小值竞争输出。
 */
#include "L3/app/power/energy/dpc_charger_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 内部辅助：浮点区间钳位 [lo, hi]。 */
static dpc_f32_t dpc_priv_chg_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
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

static uint32_t dpc_priv_chg_cfg_finite(const dpc_charger_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->v_min_detect) &&
                      dpc_isfinite_f32(cfg->v_precharge) && dpc_isfinite_f32(cfg->v_cv) &&
                      dpc_isfinite_f32(cfg->v_float) && dpc_isfinite_f32(cfg->v_recharge) &&
                      dpc_isfinite_f32(cfg->v_cv_enter_tol) && dpc_isfinite_f32(cfg->v_trip) &&
                      dpc_isfinite_f32(cfg->i_trickle) && dpc_isfinite_f32(cfg->i_cc) &&
                      dpc_isfinite_f32(cfg->i_term) && dpc_isfinite_f32(cfg->i_float) &&
                      dpc_isfinite_f32(cfg->i_trip) && dpc_isfinite_f32(cfg->temp_ref_c) &&
                      dpc_isfinite_f32(cfg->temp_comp_v_c) && dpc_isfinite_f32(cfg->temp_min_c) &&
                      dpc_isfinite_f32(cfg->temp_max_c) && dpc_isfinite_f32(cfg->derate_start_c) &&
                      dpc_isfinite_f32(cfg->derate_end_c) && dpc_isfinite_f32(cfg->derate_min) &&
                      dpc_isfinite_f32(cfg->max_trickle_s) && dpc_isfinite_f32(cfg->max_charge_s));
}

static uint64_t dpc_priv_chg_sec_to_ticks(dpc_f32_t seconds, dpc_f32_t ts)
{
    if (seconds <= 0.0f)
    {
        return 0u;
    }
    const dpc_f32_t ratio = seconds / ts;
    if (!dpc_isfinite_f32(ratio) || (ratio <= 0.0f))
    {
        return 0u;
    }
    const uint64_t floor_ticks = (uint64_t)ratio;
    if (((dpc_f32_t)floor_ticks * ts) + (0.5f * ts) < seconds)
    {
        return floor_ticks + 1u;
    }
    return (floor_ticks > 0u) ? floor_ticks : 1u;
}

static void dpc_priv_chg_reset(dpc_charger_f32_t *chg)
{
    dpc_energy_reset_f32(&chg->energy);
    chg->ah_sum        = 0.0f;
    chg->ah_comp       = 0.0f;
    chg->trk_s         = 0.0f;
    chg->elapsed_s     = 0.0f;
    chg->trk_ticks     = 0u;
    chg->elapsed_ticks = 0u;
    chg->term_cnt      = 0u;
    chg->stage         = DPC_CHG_STAGE_IDLE;
    chg->alarms        = 0u;
}

/** @brief 初始化多段电池充电器管理状态机、温补曲线、热降额与 64 位节拍超时门限。
 *  @details 将秒级超时换算为 uint64_t 拍数消除高频浮点累积停滞，并初始化能量计与降额器；失败清零。
 *  @param[out] chg 充电器实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（电压单调序 v_min < v_pre < v_cv < v_trip，温度与超时参数）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数或阈值顺序不合法。
 *  @note 初始化阶段调用；本模块输出目标 (v_ref, i_ref) 供下游功率级闭环跟踪。
 */
dpc_status_t dpc_charger_init_f32(dpc_charger_f32_t *chg, const dpc_charger_cfg_f32_t *cfg)
{
    static const dpc_charger_f32_t empty = {0};
    if (chg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *chg = empty;
    if ((cfg == NULL) || !dpc_priv_chg_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 0.1f) || (cfg->v_min_detect < 0.0f) ||
        (cfg->v_precharge <= cfg->v_min_detect) || (cfg->v_cv <= cfg->v_precharge) || (cfg->v_cv > 2000.0f) ||
        (cfg->v_float < 0.0f) || (cfg->v_float > cfg->v_cv) || (cfg->v_recharge <= cfg->v_precharge) ||
        (cfg->v_recharge >= cfg->v_cv) || (cfg->v_cv_enter_tol < 0.0f) ||
        (cfg->v_cv_enter_tol >= (cfg->v_cv - cfg->v_precharge)) || (cfg->v_trip <= cfg->v_cv) ||
        (cfg->v_trip > 3000.0f) || (cfg->i_trickle <= 0.0f) || (cfg->i_cc < cfg->i_trickle) ||
        (cfg->i_term <= 0.0f) || (cfg->i_term >= cfg->i_cc) || (cfg->i_float < 0.0f) ||
        ((cfg->v_float > 0.0f) && ((cfg->i_float <= 0.0f) || (cfg->i_float > cfg->i_cc))) ||
        (cfg->i_trip <= cfg->i_cc) || (cfg->i_trip > 1.0e4f) || (cfg->temp_comp_v_c < -5.0f) ||
        (cfg->temp_comp_v_c > 5.0f) || (cfg->temp_min_c < -50.0f) || (cfg->derate_start_c <= cfg->temp_min_c) ||
        (cfg->derate_end_c <= cfg->derate_start_c) || (cfg->temp_max_c <= cfg->derate_end_c) ||
        (cfg->temp_max_c > 200.0f) || (cfg->max_trickle_s < 0.0f) || (cfg->max_trickle_s > 1.0e7f) ||
        (cfg->max_charge_s < 0.0f) || (cfg->max_charge_s > 1.0e7f) ||
        (cfg->term_confirm < 1u) || (cfg->term_confirm > 100000u) ||
        (dpc_energy_init_f32(&chg->energy, cfg->ts) != DPC_OK) ||
        (dpc_derate_init_f32(&chg->derate, cfg->derate_start_c, cfg->derate_end_c, cfg->derate_min) != DPC_OK))
    {
        *chg = empty;
        return DPC_ERR_RANGE;
    }

    chg->ts        = cfg->ts;
    chg->v_min     = cfg->v_min_detect;
    chg->v_pre     = cfg->v_precharge;
    chg->v_cv      = cfg->v_cv;
    chg->v_float   = cfg->v_float;
    chg->v_rechg   = cfg->v_recharge;
    chg->v_cv_tol  = cfg->v_cv_enter_tol;
    chg->v_trip    = cfg->v_trip;
    chg->i_trickle = cfg->i_trickle;
    chg->i_cc      = cfg->i_cc;
    chg->i_term    = cfg->i_term;
    chg->i_float   = cfg->i_float;
    chg->i_trip    = cfg->i_trip;
    chg->t_ref_c   = cfg->temp_ref_c;
    chg->t_comp    = cfg->temp_comp_v_c;
    chg->t_min_c   = cfg->temp_min_c;
    chg->t_max_c   = cfg->temp_max_c;
    chg->max_trk_s     = cfg->max_trickle_s;
    chg->max_chg_s     = cfg->max_charge_s;
    chg->max_trk_ticks = dpc_priv_chg_sec_to_ticks(cfg->max_trickle_s, cfg->ts);
    chg->max_chg_ticks = dpc_priv_chg_sec_to_ticks(cfg->max_charge_s, cfg->ts);
    chg->term_req      = cfg->term_confirm;
    dpc_priv_chg_reset(chg);
    chg->ready = 1u;
    return DPC_OK;
}

/* 内部辅助：校验采样/BMS 互锁、电池过压/欠压、过流及高低温保护门限。 */
static uint32_t dpc_priv_chg_check(dpc_charger_f32_t *chg, const dpc_charger_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || !dpc_isfinite_f32(in->v_bat) ||
        !dpc_isfinite_f32(in->i_bat) || !dpc_isfinite_f32(in->temp_c))
    {
        return DPC_FAULT_INPUT;
    }
    if (in->v_bat >= chg->v_trip)
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if (in->v_bat < chg->v_min)
    {
        return DPC_FAULT_BUS;
    }
    if ((in->i_bat >= chg->i_trip) || (in->i_bat <= -chg->i_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if (in->temp_c < chg->t_min_c)
    {
        chg->alarms |= DPC_CHG_ALARM_UNDERTEMP;
        return DPC_FAULT_BUS;
    }
    if (in->temp_c > chg->t_max_c)
    {
        chg->alarms |= DPC_CHG_ALARM_OVERTEMP;
        return DPC_FAULT_BUS;
    }
    return 0u;
}

static dpc_f32_t dpc_priv_chg_comp_v(const dpc_charger_f32_t *chg, dpc_f32_t v_nom, dpc_f32_t temp_c)
{
    const dpc_f32_t v_comp = v_nom + chg->t_comp * (temp_c - chg->t_ref_c);
    return dpc_priv_chg_clamp(v_comp, chg->v_pre, 0.98f * chg->v_trip);
}

static void dpc_priv_chg_accumulate(dpc_charger_f32_t *chg, dpc_f32_t v_bat, dpc_f32_t i_bat, uint32_t count_time)
{
    const dpc_f32_t i_pos   = (i_bat > 0.0f) ? i_bat : 0.0f;
    const dpc_f32_t p_raw   = v_bat * i_pos;
    if (!dpc_isfinite_f32(p_raw) || (p_raw > 1.0e6f))
    {
        chg->alarms |= DPC_CHG_ALARM_ENERGY_SAT;
    }
    const dpc_f32_t power = dpc_priv_chg_clamp(dpc_isfinite_f32(p_raw) ? p_raw : 1.0e6f, 0.0f, 1.0e6f);
    if (dpc_energy_run_f32(&chg->energy, power) != DPC_OK)
    {
        chg->alarms |= DPC_CHG_ALARM_ENERGY_SAT;
    }

    /* Kahan 补偿安时累加，避免高频长时充电下小增量被浮点舍入吞没。 */
    const dpc_f32_t y = (i_pos * chg->ts) - chg->ah_comp;
    const dpc_f32_t t = chg->ah_sum + y;
    if (dpc_isfinite_f32(t))
    {
        chg->ah_comp = (t - chg->ah_sum) - y;
        chg->ah_sum  = t;
    }
    else
    {
        chg->alarms |= DPC_CHG_ALARM_ENERGY_SAT;
    }
    if (count_time != 0u)
    {
        if (chg->elapsed_ticks < UINT64_MAX)
        {
            ++chg->elapsed_ticks;
        }
        chg->elapsed_s = (dpc_f32_t)chg->elapsed_ticks * chg->ts;
    }
}

/** @brief 多段电池充电器单拍步进（温补 + 热降额 + 阶段迁移 + Kahan Wh/Ah 计量 + 64 位超时）。
 *  @details
 *    阶段 1：安全清零输出、检查输入/互锁/电芯过压过流与高低温保护并锁存故障；
 *    阶段 2：按实测温度计算热降额系数 df 及温补后的 v_cv_t / v_fl_t / v_rechg_t（防高温振荡）；
 *    阶段 3：推进 IDLE -> TRICKLE -> CC -> CV -> FLOAT/COMPLETE 状态机（CV 尾电流要求 i_bat>=0）；
 *    阶段 4：累计充入 Wh/Ah 并检核总充电超时，输出下游功率级电压/电流指令及告警掩码。
 *  @param[in,out] chg 已初始化的充电器实例（单写者）。
 *  @param[in]     in  本拍电池端电压、充电电流、电芯温度、采样有效与 BMS 互锁使能。
 *  @param[out]    out 完全覆写的目标电压/电流、当前充电阶段、能量电量累计、告警与故障位。
 *  @note 推荐在 100 Hz ~ 10 kHz 管理节拍调用，配合下游 DC-DC 功率级闭环执行。
 */
void dpc_charger_fast_step_f32(dpc_charger_f32_t *chg, const dpc_charger_in_f32_t *in, dpc_charger_out_f32_t *out)
{
    static const dpc_charger_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((chg == NULL) || (chg->ready == 0u))
    {
        out->stage  = DPC_CHG_STAGE_FAULT;
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        chg->armed = 1u;
        dpc_fault_set(&chg->fault, DPC_FAULT_INPUT);
        chg->stage  = DPC_CHG_STAGE_FAULT;
        out->stage  = DPC_CHG_STAGE_FAULT;
        out->faults = chg->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_chg_reset(chg);
        chg->armed = 0u;
        out->stage = (chg->fault.active != 0u) ? DPC_CHG_STAGE_FAULT : DPC_CHG_STAGE_IDLE;
        out->faults = chg->fault.active;
        return;
    }

    chg->armed = 1u;
    dpc_fault_set(&chg->fault, dpc_priv_chg_check(chg, in));
    if (chg->fault.active != 0u)
    {
        chg->stage       = DPC_CHG_STAGE_FAULT;
        out->stage       = DPC_CHG_STAGE_FAULT;
        out->alarm_flags = chg->alarms;
        out->faults      = chg->fault.active;
        return;
    }

    const dpc_f32_t df     = dpc_derate_run_f32(&chg->derate, in->temp_c);
    const dpc_f32_t v_cv_t = dpc_priv_chg_comp_v(chg, chg->v_cv, in->temp_c);
    dpc_f32_t       v_fl_t = (chg->v_float > 0.0f) ? dpc_priv_chg_comp_v(chg, chg->v_float, in->temp_c) : 0.0f;
    if ((chg->v_float > 0.0f) && (v_fl_t > v_cv_t))
    {
        v_fl_t = v_cv_t;
    }
    /* 复充门限随温补后的恒压目标同向平移并严格低于 v_cv_t，防止高温下 CC->CV->COMPLETE->CC 振荡。 */
    const dpc_f32_t rechg_margin = chg->v_cv - chg->v_rechg;
    const dpc_f32_t v_rechg_max  = v_cv_t - chg->v_cv_tol - 1.0e-3f;
    dpc_f32_t       v_rechg_t    = v_cv_t - rechg_margin;
    if (v_rechg_t > v_rechg_max)
    {
        v_rechg_t = v_rechg_max;
    }
    if (v_rechg_t < chg->v_min)
    {
        v_rechg_t = chg->v_min;
    }

    if (chg->stage == DPC_CHG_STAGE_IDLE)
    {
        chg->term_cnt  = 0u;
        chg->trk_ticks = 0u;
        chg->trk_s     = 0.0f;
        chg->stage     = (in->v_bat < chg->v_pre) ? DPC_CHG_STAGE_TRICKLE : DPC_CHG_STAGE_CC;
    }
    else if (chg->stage == DPC_CHG_STAGE_TRICKLE)
    {
        if (chg->trk_ticks < UINT64_MAX)
        {
            ++chg->trk_ticks;
        }
        chg->trk_s = (dpc_f32_t)chg->trk_ticks * chg->ts;
        if (in->v_bat >= chg->v_pre)
        {
            chg->stage = DPC_CHG_STAGE_CC;
        }
        else if ((chg->max_trk_ticks > 0u) && (chg->trk_ticks >= chg->max_trk_ticks))
        {
            chg->alarms |= DPC_CHG_ALARM_TIMEOUT;
            dpc_fault_set(&chg->fault, DPC_FAULT_BUS);
        }
    }
    else if (chg->stage == DPC_CHG_STAGE_CC)
    {
        if (in->v_bat >= (v_cv_t - chg->v_cv_tol))
        {
            chg->stage    = DPC_CHG_STAGE_CV;
            chg->term_cnt = 0u;
        }
    }
    else if (chg->stage == DPC_CHG_STAGE_CV)
    {
        /* 仅当充电电流为非负且低于尾电流且端电压已达恒压容差带内时，才计入截止确认，防止负电流倒灌误判充满。 */
        if ((in->i_bat >= 0.0f) && (in->i_bat <= chg->i_term) && (in->v_bat >= (v_cv_t - chg->v_cv_tol)))
        {
            if (chg->term_cnt < chg->term_req)
            {
                ++chg->term_cnt;
            }
            if (chg->term_cnt >= chg->term_req)
            {
                chg->stage = (chg->v_float > 0.0f) ? DPC_CHG_STAGE_FLOAT : DPC_CHG_STAGE_COMPLETE;
            }
        }
        else
        {
            chg->term_cnt = 0u;
        }
    }
    else if ((chg->stage == DPC_CHG_STAGE_FLOAT) || (chg->stage == DPC_CHG_STAGE_COMPLETE))
    {
        if (in->v_bat <= v_rechg_t)
        {
            chg->term_cnt  = 0u;
            chg->trk_ticks = 0u;
            chg->trk_s     = 0.0f;
            chg->stage     = (in->v_bat < chg->v_pre) ? DPC_CHG_STAGE_TRICKLE : DPC_CHG_STAGE_CC;
        }
    }

    if ((chg->fault.active == 0u) &&
        ((chg->stage == DPC_CHG_STAGE_TRICKLE) || (chg->stage == DPC_CHG_STAGE_CC) ||
         (chg->stage == DPC_CHG_STAGE_CV) || (chg->stage == DPC_CHG_STAGE_FLOAT)))
    {
        const uint32_t count_chg_time = (chg->stage != DPC_CHG_STAGE_FLOAT) ? 1u : 0u;
        dpc_priv_chg_accumulate(chg, in->v_bat, in->i_bat, count_chg_time);
        if ((count_chg_time != 0u) && (chg->max_chg_ticks > 0u) && (chg->elapsed_ticks >= chg->max_chg_ticks))
        {
            chg->alarms |= DPC_CHG_ALARM_TIMEOUT;
            dpc_fault_set(&chg->fault, DPC_FAULT_BUS);
        }
    }

    uint32_t alarms = chg->alarms;
    if (df < 0.9999f)
    {
        alarms |= DPC_CHG_ALARM_DERATING;
    }

    if (chg->fault.active != 0u)
    {
        chg->stage       = DPC_CHG_STAGE_FAULT;
        out->stage       = DPC_CHG_STAGE_FAULT;
        out->alarm_flags = chg->alarms;
        out->faults      = chg->fault.active;
        return;
    }

    dpc_f32_t v_ref   = 0.0f;
    dpc_f32_t i_ref   = 0.0f;
    uint32_t  pwr_en  = 0u;
    if (chg->stage == DPC_CHG_STAGE_TRICKLE)
    {
        v_ref  = v_cv_t;
        i_ref  = chg->i_trickle * df;
        pwr_en = 1u;
    }
    else if ((chg->stage == DPC_CHG_STAGE_CC) || (chg->stage == DPC_CHG_STAGE_CV))
    {
        v_ref  = v_cv_t;
        i_ref  = chg->i_cc * df;
        pwr_en = 1u;
    }
    else if (chg->stage == DPC_CHG_STAGE_FLOAT)
    {
        v_ref  = v_fl_t;
        i_ref  = chg->i_float * df;
        pwr_en = 1u;
    }

    const dpc_f32_t wh = dpc_energy_wh_f32(&chg->energy);
    const dpc_f32_t ah = chg->ah_sum / 3600.0f;
    if (!dpc_isfinite_f32(v_ref) || !dpc_isfinite_f32(i_ref) || !dpc_isfinite_f32(wh) || !dpc_isfinite_f32(ah))
    {
        dpc_fault_set(&chg->fault, DPC_FAULT_NUMERIC);
        chg->stage  = DPC_CHG_STAGE_FAULT;
        *out        = off;
        out->stage  = DPC_CHG_STAGE_FAULT;
        out->faults = chg->fault.active;
        return;
    }

    out->v_ref         = v_ref;
    out->i_ref         = i_ref;
    out->derate_factor = df;
    out->energy_wh     = wh;
    out->charge_ah     = ah;
    out->elapsed_s     = chg->elapsed_s;
    out->stage         = chg->stage;
    out->power_enable  = pwr_en;
    out->alarm_flags   = alarms;
    out->faults        = 0u;
}

/** @brief 停机确认（armed==0）后清除充电器故障锁存并复位计量与阶段状态。
 *  @param[in,out] chg 已初始化的充电器实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 后再显式调用。
 */
dpc_status_t dpc_charger_clear_f32(dpc_charger_f32_t *chg)
{
    if (chg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((chg->ready == 0u) || (chg->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_chg_reset(chg);
    dpc_fault_clear(&chg->fault, UINT32_MAX);
    return DPC_OK;
}
