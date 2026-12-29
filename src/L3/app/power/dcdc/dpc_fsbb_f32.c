/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fsbb_f32.c
 *  @brief 四开关升降压变换器（FSBB）三区平滑切换、双环控制与故障锁存实现。
 *  @details
 *    控制框图：v_ref(预偏置软启动) - vout -> 电压外环 PI -> i_ref -> 电流内环 PI -> u；
 *    统一控制量 u 经 [d_buck_max - band, d_buck_max + band] 过渡带 C0 连续映射为
 *    Buck 区（d_boost=0）、Buck-Boost 过渡区与 Boost 区（d_buck=d_buck_max）。
 */
#include "L3/app/power/dcdc/dpc_fsbb_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 内部辅助：校验 FSBB 全部配置浮点字段有限性。 */
static uint32_t dpc_priv_fsbb_finite(const dpc_fsbb_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->slew) && dpc_isfinite_f32(cfg->v_in_min) &&
                      dpc_isfinite_f32(cfg->v_in_max) && dpc_isfinite_f32(cfg->v_out_trip) &&
                      dpc_isfinite_f32(cfg->current_trip) && dpc_isfinite_f32(cfg->duty_min) &&
                      dpc_isfinite_f32(cfg->duty_buck_max) && dpc_isfinite_f32(cfg->duty_boost_max) &&
                      dpc_isfinite_f32(cfg->blend_band));
}

static void dpc_priv_fsbb_reset(dpc_fsbb_f32_t *fsbb)
{
    dpc_pi_reset_f32(&fsbb->outer, 0.0f);
    dpc_pi_reset_f32(&fsbb->inner, 0.0f);
    dpc_softstart_reset_f32(&fsbb->start, 0.0f);
}

/** @brief 初始化四开关升降压变换器（FSBB）双环控制器与三区过渡边界参数。
 *  @details 预计算 inv_2band = 1/(2*blend_band)，保证快环三区映射零除法；失败自动清零实例。
 *  @param[out] fsbb FSBB 实例指针（不可为 NULL）。
 *  @param[in]  cfg  配置结构体（含三区占空比上限、过渡半宽 blend_band、保护阈值与双环 PI）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数或边界越界。
 *  @note 初始化阶段调用；须满足 duty_buck_max - blend_band > duty_min。
 */
dpc_status_t dpc_fsbb_init_f32(dpc_fsbb_f32_t *fsbb, const dpc_fsbb_cfg_f32_t *cfg)
{
    if (fsbb == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_fsbb_f32_t empty = {0};
    *fsbb                             = empty;
    if ((cfg == NULL) || (dpc_priv_fsbb_finite(cfg) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t u_cap = cfg->duty_buck_max + cfg->duty_boost_max;
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->slew <= 0.0f) || (cfg->slew > 1.0e6f) ||
        (cfg->v_in_min < 1.0e-3f) || (cfg->v_in_max <= cfg->v_in_min) || (cfg->v_in_max > 1.0e6f) ||
        (cfg->v_out_trip <= 0.0f) || (cfg->v_out_trip > 1.0e6f) || (cfg->current_trip <= 0.0f) ||
        (cfg->current_trip > 1.0e6f) || (cfg->duty_min < 0.0f) || (cfg->duty_min > 0.2f) ||
        (cfg->duty_buck_max < 0.8f) || (cfg->duty_buck_max > 1.0f) || (cfg->duty_boost_max < 0.1f) ||
        (cfg->duty_boost_max > 0.85f) || (cfg->blend_band < 0.02f) || (cfg->blend_band > 0.25f) ||
        ((cfg->duty_buck_max - cfg->blend_band) <= cfg->duty_min) || (cfg->blend_band > cfg->duty_boost_max) ||
        (cfg->outer.ts < cfg->ts) || (cfg->outer.ts > cfg->ts) || (cfg->inner.ts < cfg->ts) ||
        (cfg->inner.ts > cfg->ts) || (cfg->outer.kp > 1.0e6f) || (cfg->outer.ki > 1.0e6f) ||
        (cfg->inner.kp > 1.0e6f) || (cfg->inner.ki > 1.0e6f) ||
        (cfg->outer.out_min > 0.0f) || (cfg->outer.out_max < 0.0f) ||
        (cfg->inner.out_min < 0.0f) || (cfg->inner.out_max > (1.0f + cfg->duty_boost_max)) ||
        (u_cap <= 0.0f) ||
        (dpc_pi_init_f32(&fsbb->outer, &cfg->outer) != DPC_OK) ||
        (dpc_pi_init_f32(&fsbb->inner, &cfg->inner) != DPC_OK) ||
        (dpc_softstart_init_f32(&fsbb->start, cfg->slew, cfg->ts) != DPC_OK))
    {
        *fsbb = empty;
        return DPC_ERR_RANGE;
    }

    fsbb->v_in_min    = cfg->v_in_min;
    fsbb->v_in_max    = cfg->v_in_max;
    fsbb->v_out_trip  = cfg->v_out_trip;
    fsbb->i_trip      = cfg->current_trip;
    fsbb->d_min       = cfg->duty_min;
    fsbb->d_buck_max  = cfg->duty_buck_max;
    fsbb->d_boost_max = cfg->duty_boost_max;
    fsbb->band        = cfg->blend_band;
    fsbb->inv_2band   = 0.5f / cfg->blend_band;
    fsbb->ready       = 1u;
    return DPC_OK;
}

static uint32_t dpc_priv_fsbb_check(const dpc_fsbb_f32_t *fsbb, const dpc_fsbb_in_f32_t *in)
{
    uint32_t mask = 0u;
    if ((in->sample_valid != 1u) || (in->enable > 1u) || (dpc_isfinite_f32(in->vin) == 0u) ||
        (dpc_isfinite_f32(in->vout) == 0u) || (dpc_isfinite_f32(in->il) == 0u) ||
        (dpc_isfinite_f32(in->reference) == 0u) || (in->reference < 0.0f) || (in->reference >= fsbb->v_out_trip))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vin < fsbb->v_in_min) || (in->vin > fsbb->v_in_max))
    {
        mask |= DPC_FAULT_BUS;
    }
    if ((in->vout >= fsbb->v_out_trip) || (in->vout < -0.5f))
    {
        mask |= DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->il >= fsbb->i_trip) || (in->il <= -fsbb->i_trip))
    {
        mask |= DPC_FAULT_OVERCURRENT;
    }
    return mask;
}

/** @brief FSBB 快环单拍执行（含预偏置软启、双环控制与 Buck/BB/Boost 三区 C0 平滑映射）。
 *  @details
 *    阶段 1：安全封波初始化、输入/母线/过压/过流故障检测与 armed 停机联锁；
 *    阶段 2：首次使能上升沿以实测 vout 播种软启起点，双环 PI 产出单一连续控制量 u；
 *    阶段 3：将 u 经 [d_buck_max - band, d_buck_max + band] 映射为两桥臂占空比：
 *           u <= u_lo 为纯 Buck（d_bs=0）；中间为两桥臂协同 Buck-Boost；u >= u_hi 为 Boost；
 *    阶段 4：校验输出有限性，合法时置 pwm_enable=1，否则锁存 DPC_FAULT_NUMERIC 并封波。
 *  @param[in,out] fsbb 已初始化的 FSBB 实例（单写者）。
 *  @param[in]     in   本拍 Vin/Vout/IL、电压给定、采样有效与使能信号。
 *  @param[out]    out  完全覆写的 Buck/Boost 占空比、当前工作区编号、PWM 许可与故障位。
 *  @note 快环 ISR 调用；自举电容刷新与死区保护须由硬件驱动保障。
 */
void dpc_fsbb_fast_step_f32(dpc_fsbb_f32_t *fsbb, const dpc_fsbb_in_f32_t *in, dpc_fsbb_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_fsbb_out_f32_t zero_out = {0};
    *out                                     = zero_out;
    if ((fsbb == NULL) || (fsbb->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        fsbb->armed = 1u;
        dpc_fault_set(&fsbb->fault, DPC_FAULT_INPUT);
        dpc_priv_fsbb_reset(fsbb);
        out->faults = fsbb->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_fsbb_reset(fsbb);
        fsbb->armed = 0u;
        out->faults = fsbb->fault.active;
        return;
    }

    const uint32_t was_armed    = fsbb->armed;
    fsbb->armed                 = 1u;
    const uint32_t sample_fault = dpc_priv_fsbb_check(fsbb, in);
    if (sample_fault != 0u)
    {
        dpc_fault_set(&fsbb->fault, sample_fault);
    }

    if (fsbb->fault.active != 0u)
    {
        dpc_priv_fsbb_reset(fsbb);
        out->faults = fsbb->fault.active;
        return;
    }

    if (was_armed == 0u)
    {
        /* 预偏置软启动：以实测输出电压钳位至 [0, reference] 起坡，防止同步整流电感反向拉流。 */
        dpc_f32_t seed = (in->vout > 0.0f) ? in->vout : 0.0f;
        if (seed > in->reference)
        {
            seed = in->reference;
        }
        dpc_softstart_reset_f32(&fsbb->start, seed);
    }
    const dpc_f32_t v_ref = dpc_softstart_run_f32(&fsbb->start, in->reference, 1u);
    const dpc_f32_t i_ref = dpc_pi_run_f32(&fsbb->outer, v_ref - in->vout);
    const dpc_f32_t u     = dpc_pi_run_f32(&fsbb->inner, i_ref - in->il);

    /* 将过渡带锚定在 duty_buck_max 附近，保证全工作区 duty_buck 严格 ≤ duty_buck_max 且两端 C0 连续。 */
    const dpc_f32_t u_lo = fsbb->d_buck_max - fsbb->band;
    const dpc_f32_t u_hi = fsbb->d_buck_max + fsbb->band;
    dpc_f32_t       d_bk;
    dpc_f32_t       d_bs;
    uint32_t        region;

    if (u <= u_lo)
    {
        region = DPC_FSBB_REGION_BUCK;
        d_bk   = (u < fsbb->d_min) ? fsbb->d_min : u;
        if (d_bk > fsbb->d_buck_max)
        {
            d_bk = fsbb->d_buck_max;
        }
        d_bs = 0.0f;
    }
    else if (u < u_hi)
    {
        const dpc_f32_t t = (u - u_lo) * fsbb->inv_2band;
        region            = DPC_FSBB_REGION_BUCK_BOOST;
        d_bk              = u_lo + t * fsbb->band;
        d_bs              = t * fsbb->band;
    }
    else
    {
        const dpc_f32_t raw_bs = u - fsbb->d_buck_max;
        region                 = DPC_FSBB_REGION_BOOST;
        d_bk                   = fsbb->d_buck_max;
        d_bs                   = (raw_bs > fsbb->d_boost_max) ? fsbb->d_boost_max : raw_bs;
    }

    if (!dpc_isfinite_f32(d_bk) || !dpc_isfinite_f32(d_bs) || !dpc_isfinite_f32(u) || !dpc_isfinite_f32(v_ref) ||
        !dpc_isfinite_f32(i_ref))
    {
        dpc_fault_set(&fsbb->fault, DPC_FAULT_NUMERIC);
        dpc_priv_fsbb_reset(fsbb);
        *out        = zero_out;
        out->faults = fsbb->fault.active;
        return;
    }

    out->duty_buck   = d_bk;
    out->duty_boost  = d_bs;
    out->control_u   = u;
    out->ramp_ref    = v_ref;
    out->current_ref = i_ref;
    out->region      = region;
    out->pwm_enable  = 1u;
    out->faults      = 0u;
}

/** @brief 停机确认（armed==0）后清除 FSBB 故障锁存并复位双环与软启状态。
 *  @param[in,out] fsbb 已初始化的 FSBB 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须在外部观测到 enable==0 后显式调用。
 */
dpc_status_t dpc_fsbb_clear_f32(dpc_fsbb_f32_t *fsbb)
{
    if (fsbb == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((fsbb->ready == 0u) || (fsbb->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_fault_clear(&fsbb->fault, fsbb->fault.active);
    dpc_priv_fsbb_reset(fsbb);
    return DPC_OK;
}
