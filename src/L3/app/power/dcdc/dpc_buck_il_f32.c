/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_buck_il_f32.c
 *  @brief 多相交错并联 Buck 公共电压环、独立均流与动态切相实现。
 *  @details
 *    控制框图：v_ref(预偏置软启动) - vout -> 公共电压 PI -> i_total_ref / N ->
 *    各相独立电流 PI(i_phase_ref - i_k) -> duty[k]，叠加 360°/N 交错相位偏移。
 *    切相逻辑：软启动完成后，按单相均流低于切相阈值滞回减相、高于切回阈值无扰加相。
 */
#include "L3/app/power/dcdc/dpc_buck_il_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 内部辅助：校验交错 Buck 配置中的浮点参数均为有限值。 */
static uint32_t dpc_priv_il_finite(const dpc_buck_il_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->slew) && dpc_isfinite_f32(cfg->v_in_min) &&
                      dpc_isfinite_f32(cfg->v_in_max) && dpc_isfinite_f32(cfg->v_out_trip) &&
                      dpc_isfinite_f32(cfg->phase_current_trip) && dpc_isfinite_f32(cfg->shed_down_per_phase) &&
                      dpc_isfinite_f32(cfg->shed_up_per_phase));
}

static void dpc_priv_il_reset(dpc_buck_il_f32_t *b)
{
    dpc_pi_reset_f32(&b->outer, 0.0f);
    for (uint32_t k = 0u; k < b->phase_count; ++k)
    {
        dpc_pi_reset_f32(&b->inner[k], 0.0f);
    }
    dpc_softstart_reset_f32(&b->start, 0.0f);
    b->active_phases = b->phase_count;
    b->dwell_cnt     = 0u;
    (void)dpc_interleave_set_count_f32(&b->interleave, b->phase_count);
}

/** @brief 初始化多相交错并联 Buck 控制器（支持 2~4 相均流与动态切相）。
 *  @details 初始化公共电压外环、各相独立电流内环、软启动及交错相位发生器；失败自动清零实例。
 *  @param[out] il_buck 交错 Buck 实例指针（不可为 NULL）。
 *  @param[in]  cfg     配置结构体（含相数、最小相数、切相滞回门限、驻留拍数与双环 PI）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；各相共享同一内环参数配置，但独立维持各自积分状态以消除 DCR 偏差。
 */
dpc_status_t dpc_buck_il_init_f32(dpc_buck_il_f32_t *il_buck, const dpc_buck_il_cfg_f32_t *cfg)
{
    if (il_buck == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_buck_il_f32_t empty = {0};
    *il_buck                             = empty;
    if ((cfg == NULL) || (dpc_priv_il_finite(cfg) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->phase_count < 2u) || (cfg->phase_count > DPC_BUCK_IL_MAX_PHASES) || (cfg->min_phases < 1u) ||
        (cfg->min_phases > cfg->phase_count) || (cfg->shed_dwell_ticks < 1u) ||
        (cfg->shed_dwell_ticks > 1000000u) || (cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->slew <= 0.0f) ||
        (cfg->slew > 1.0e6f) || (cfg->v_in_min < 1.0e-3f) || (cfg->v_in_max <= cfg->v_in_min) ||
        (cfg->v_in_max > 1.0e6f) || (cfg->v_out_trip <= 0.0f) || (cfg->v_out_trip > 1.0e6f) ||
        (cfg->phase_current_trip <= 0.0f) || (cfg->phase_current_trip > 1.0e6f) || (cfg->shed_down_per_phase < 0.0f) ||
        (cfg->shed_up_per_phase <= cfg->shed_down_per_phase) || (cfg->shed_up_per_phase >= cfg->phase_current_trip) ||
        (cfg->outer.ts < cfg->ts) || (cfg->outer.ts > cfg->ts) || (cfg->inner.ts < cfg->ts) ||
        (cfg->inner.ts > cfg->ts) || (cfg->outer.kp > 1.0e6f) || (cfg->outer.ki > 1.0e6f) ||
        (cfg->inner.kp > 1.0e6f) || (cfg->inner.ki > 1.0e6f) || (cfg->outer.out_min > 0.0f) ||
        (cfg->outer.out_max < 0.0f) || (cfg->inner.out_min < 0.0f) || (cfg->inner.out_max > 1.0f) ||
        (dpc_pi_init_f32(&il_buck->outer, &cfg->outer) != DPC_OK) ||
        (dpc_softstart_init_f32(&il_buck->start, cfg->slew, cfg->ts) != DPC_OK) ||
        (dpc_interleave_init_f32(&il_buck->interleave, cfg->phase_count) != DPC_OK))
    {
        *il_buck = empty;
        return DPC_ERR_RANGE;
    }
    for (uint32_t k = 0u; k < cfg->phase_count; ++k)
    {
        if (dpc_pi_init_f32(&il_buck->inner[k], &cfg->inner) != DPC_OK)
        {
            *il_buck = empty;
            return DPC_ERR_RANGE;
        }
    }

    il_buck->v_in_min      = cfg->v_in_min;
    il_buck->v_in_max      = cfg->v_in_max;
    il_buck->v_out_trip    = cfg->v_out_trip;
    il_buck->i_trip        = cfg->phase_current_trip;
    il_buck->shed_down     = cfg->shed_down_per_phase;
    il_buck->shed_up       = cfg->shed_up_per_phase;
    il_buck->phase_count   = cfg->phase_count;
    il_buck->min_phases    = cfg->min_phases;
    il_buck->active_phases = cfg->phase_count;
    il_buck->shed_dwell    = cfg->shed_dwell_ticks;
    il_buck->ready         = 1u;
    return DPC_OK;
}

static uint32_t dpc_priv_il_check(const dpc_buck_il_f32_t *b, const dpc_buck_il_in_f32_t *in)
{
    uint32_t mask = 0u;
    if ((in->sample_valid != 1u) || (in->enable > 1u) || (dpc_isfinite_f32(in->vin) == 0u) ||
        (dpc_isfinite_f32(in->vout) == 0u) || (dpc_isfinite_f32(in->reference) == 0u) || (in->reference < 0.0f) ||
        (in->reference >= b->v_out_trip))
    {
        return DPC_FAULT_INPUT;
    }
    for (uint32_t k = 0u; k < b->phase_count; ++k)
    {
        if (dpc_isfinite_f32(in->i_phase[k]) == 0u)
        {
            return DPC_FAULT_INPUT;
        }
        if ((in->i_phase[k] >= b->i_trip) || (in->i_phase[k] <= -b->i_trip))
        {
            mask |= DPC_FAULT_OVERCURRENT;
        }
    }
    if ((in->vin < b->v_in_min) || (in->vin > b->v_in_max))
    {
        mask |= DPC_FAULT_BUS;
    }
    if ((in->vout >= b->v_out_trip) || (in->vout < -0.5f))
    {
        mask |= DPC_FAULT_OVERVOLTAGE;
    }
    return mask;
}

static void dpc_priv_il_update_shed(dpc_buck_il_f32_t *b, dpc_f32_t i_per_phase, dpc_f32_t seed_duty)
{
    /* 重载突加须立即加相以防单相过流；轻载减相须满足最小驻留拍数防抖。 */
    if ((b->active_phases < b->phase_count) && (i_per_phase > b->shed_up))
    {
        /* 加相时用当前已运行相占空比预置新相积分器，减小切入电流冲击。 */
        dpc_pi_reset_f32(&b->inner[b->active_phases], seed_duty);
        ++b->active_phases;
        (void)dpc_interleave_set_count_f32(&b->interleave, b->active_phases);
        b->dwell_cnt = 0u;
        return;
    }
    if (b->dwell_cnt < b->shed_dwell)
    {
        ++b->dwell_cnt;
        return;
    }
    if ((b->active_phases > b->min_phases) && (i_per_phase < b->shed_down))
    {
        --b->active_phases;
        dpc_pi_reset_f32(&b->inner[b->active_phases], 0.0f);
        (void)dpc_interleave_set_count_f32(&b->interleave, b->active_phases);
        b->dwell_cnt = 0u;
    }
}

/** @brief 多相交错 Buck 快环单拍执行（含预偏置软启、公共外环、动态切相与各相独立均流）。
 *  @details
 *    阶段 1：安全封波初始化并校验输入/母线/各相过流故障，异常保持 armed=1 锁存；
 *    阶段 2：使能上升沿以 clamp(vout, 0, reference) 预置软启起点，避免预充电容倒灌；
 *    阶段 3：电压外环输出总电流指令；软启完成后按单相均流执行防抖减相或零延迟无扰加相；
 *    阶段 4：将总电流均分给 active_phases 个激活相，分别运行独立电流 PI 与 360°/N 相移。
 *  @param[in,out] il_buck 已初始化的交错 Buck 实例（单写者）。
 *  @param[in]     in      本拍输入/输出电压、各相电感电流、给定电压及使能信号。
 *  @param[out]    out     完全覆写的各相占空比、相移、相使能掩码、PWM 许可与故障位。
 *  @note 快环 ISR 调用；非激活相占空比与 phase_enable 严格归零。
 */
void dpc_buck_il_fast_step_f32(dpc_buck_il_f32_t *il_buck, const dpc_buck_il_in_f32_t *in,
                               dpc_buck_il_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_buck_il_out_f32_t zero_out = {0};
    *out                                        = zero_out;
    if ((il_buck == NULL) || (il_buck->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        il_buck->armed = 1u;
        dpc_fault_set(&il_buck->fault, DPC_FAULT_INPUT);
        dpc_priv_il_reset(il_buck);
        out->faults = il_buck->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_il_reset(il_buck);
        il_buck->armed = 0u;
        out->faults    = il_buck->fault.active;
        return;
    }

    const uint32_t was_armed    = il_buck->armed;
    il_buck->armed              = 1u;
    const uint32_t sample_fault = dpc_priv_il_check(il_buck, in);
    if (sample_fault != 0u)
    {
        dpc_fault_set(&il_buck->fault, sample_fault);
    }

    if (il_buck->fault.active != 0u)
    {
        dpc_priv_il_reset(il_buck);
        out->faults = il_buck->fault.active;
        return;
    }

    if (was_armed == 0u)
    {
        /* 预偏置软启动：以实测输出电压钳位至 [0, reference] 起坡，防止多相倒灌。 */
        dpc_f32_t seed = (in->vout > 0.0f) ? in->vout : 0.0f;
        if (seed > in->reference)
        {
            seed = in->reference;
        }
        dpc_softstart_reset_f32(&il_buck->start, seed);
    }
    const dpc_f32_t v_ref       = dpc_softstart_run_f32(&il_buck->start, in->reference, 1u);
    const dpc_f32_t i_total_ref = dpc_pi_run_f32(&il_buck->outer, v_ref - in->vout);

    /* 软启动完成后才允许动态切相，避免启动初期误减相。 */
    if ((il_buck->min_phases < il_buck->phase_count) && (v_ref >= in->reference))
    {
        const dpc_f32_t i_check = i_total_ref / (dpc_f32_t)il_buck->active_phases;
        dpc_priv_il_update_shed(il_buck, i_check, il_buck->inner[0].out);
    }

    const dpc_f32_t i_phase_ref = i_total_ref / (dpc_f32_t)il_buck->active_phases;
    uint32_t        finite_ok   = (uint32_t)(dpc_isfinite_f32(v_ref) && dpc_isfinite_f32(i_total_ref) &&
                                             dpc_isfinite_f32(i_phase_ref));
    for (uint32_t k = 0u; k < il_buck->active_phases; ++k)
    {
        out->duty[k]         = dpc_pi_run_f32(&il_buck->inner[k], i_phase_ref - in->i_phase[k]);
        out->phase_offset[k] = dpc_interleave_phase_f32(&il_buck->interleave, k, 0.0f);
        out->phase_enable[k] = 1u;
        if (!dpc_isfinite_f32(out->duty[k]) || !dpc_isfinite_f32(out->phase_offset[k]))
        {
            finite_ok = 0u;
        }
    }
    if (finite_ok == 0u)
    {
        dpc_fault_set(&il_buck->fault, DPC_FAULT_NUMERIC);
        dpc_priv_il_reset(il_buck);
        *out        = zero_out;
        out->faults = il_buck->fault.active;
        return;
    }

    out->ramp_ref          = v_ref;
    out->total_current_ref = i_total_ref;
    out->phase_current_ref = i_phase_ref;
    out->active_phases     = il_buck->active_phases;
    out->pwm_enable        = 1u;
    out->faults            = 0u;
}

/** @brief 停机确认（armed==0）后清除多相交错 Buck 故障锁存并恢复全相初始状态。
 *  @param[in,out] il_buck 已初始化的交错 Buck 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须在外部观测到 enable==0 后显式调用。
 */
dpc_status_t dpc_buck_il_clear_f32(dpc_buck_il_f32_t *il_buck)
{
    if (il_buck == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((il_buck->ready == 0u) || (il_buck->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_fault_clear(&il_buck->fault, il_buck->fault.active);
    dpc_priv_il_reset(il_buck);
    return DPC_OK;
}
