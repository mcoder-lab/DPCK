/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_boost_f32.c
 *  @brief 同步升压 DC-DC 变换器（Boost）双环、前馈、预偏置软启动与保护实现。
 *  @details
 *    控制架构：
 *      1. 预偏置软启动：首拍从 max(vout, vin) 起坡，严防 Boost 升压拓扑试图拉低母线导致倒灌过流；
 *      2. 电压外环 PI 输出电感电流参考 i_ref，电感电流内环 PI 输出占空比微调量 u_i；
 *      3. 可选稳态占空比前馈 d_ff = clamp(1 - vin / max(vout, vin), 0, duty_max)，与 u_i 叠加后
 *         限幅在 [duty_min, duty_max]（duty_max ≤ 0.92 抑制 RHPZ 失稳），饱和时方向冻结内环积分。
 */
#include "L3/app/power/dcdc/dpc_boost_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static dpc_f32_t dpc_priv_boost_clamp(dpc_f32_t x, dpc_f32_t lo, dpc_f32_t hi)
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

static void dpc_priv_boost_reset(dpc_boost_f32_t *boost)
{
    (void)dpc_softstart_run_f32(&boost->start, 0.0f, 0u);
    dpc_pi_reset_f32(&boost->outer, 0.0f);
    dpc_pi_reset_f32(&boost->inner, 0.0f);
    boost->ss_init = 0u;
}

/** @brief 初始化同步 Boost 变换器双 PI、软启动斜率、RHPZ 占空比上限与保护门限。
 *  @details 强制约束 duty_max <= 0.92 以避免右半平面零点失稳与二极管反向恢复冲击，并校验双环 ts
 *           一致与增益上限；任何参数异常时自动清零实例。
 *  @param[out] boost Boost 实例指针（不可为 NULL）。
 *  @param[in]  cfg   配置结构体（含周期、斜坡、输入输出/过流保护、占空比界限与双 PI）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用，失败自动清零实例。
 */
dpc_status_t dpc_boost_init_f32(dpc_boost_f32_t *boost, const dpc_boost_cfg_f32_t *cfg)
{
    static const dpc_boost_f32_t empty = {0};
    if (boost == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *boost = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->slew) ||
        !dpc_isfinite_f32(cfg->v_in_min) || !dpc_isfinite_f32(cfg->v_in_max) ||
        !dpc_isfinite_f32(cfg->v_out_trip) || !dpc_isfinite_f32(cfg->current_trip) ||
        !dpc_isfinite_f32(cfg->duty_min) || !dpc_isfinite_f32(cfg->duty_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-2f) || (cfg->slew <= 0.0f) || (cfg->slew > 1.0e6f) ||
        (cfg->v_in_min < 1.0e-3f) || (cfg->v_in_max <= cfg->v_in_min) || (cfg->v_in_max > 1.0e6f) ||
        (cfg->v_out_trip <= cfg->v_in_min) || (cfg->v_out_trip > 1.0e6f) || (cfg->current_trip <= 0.0f) ||
        (cfg->current_trip > 1.0e6f) || (cfg->duty_min < 0.0f) || (cfg->duty_min > 0.2f) ||
        (cfg->duty_max <= cfg->duty_min) || (cfg->duty_max > 0.92f) || (cfg->ff_enable > 1u) ||
        (cfg->outer.ts < cfg->ts) || (cfg->outer.ts > cfg->ts) || (cfg->inner.ts < cfg->ts) ||
        (cfg->inner.ts > cfg->ts) || (cfg->outer.kp > 1.0e6f) || (cfg->outer.ki > 1.0e6f) ||
        (cfg->inner.kp > 1.0e6f) || (cfg->inner.ki > 1.0e6f) ||
        (dpc_pi_init_f32(&boost->outer, &cfg->outer) != DPC_OK) ||
        (dpc_pi_init_f32(&boost->inner, &cfg->inner) != DPC_OK) ||
        (dpc_softstart_init_f32(&boost->start, cfg->slew, cfg->ts) != DPC_OK))
    {
        *boost = empty;
        return DPC_ERR_RANGE;
    }

    boost->v_in_min     = cfg->v_in_min;
    boost->v_in_max     = cfg->v_in_max;
    boost->v_out_trip   = cfg->v_out_trip;
    boost->current_trip = cfg->current_trip;
    boost->duty_min     = cfg->duty_min;
    boost->duty_max     = cfg->duty_max;
    boost->ff_enable    = cfg->ff_enable;
    dpc_priv_boost_reset(boost);
    boost->ready = 1u;
    return DPC_OK;
}

static uint32_t dpc_priv_boost_sample(const dpc_boost_f32_t *boost, const dpc_boost_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || !dpc_isfinite_f32(in->vin) ||
        !dpc_isfinite_f32(in->vout) || !dpc_isfinite_f32(in->il) || !dpc_isfinite_f32(in->reference))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vin < boost->v_in_min) || (in->vin > boost->v_in_max) || (in->vout < 0.0f))
    {
        return DPC_FAULT_BUS;
    }
    if ((in->vout >= boost->v_out_trip) || (in->reference >= boost->v_out_trip))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->il >= boost->current_trip) || (in->il <= -boost->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if (in->reference < 0.0f)
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

/** @brief 同步 Boost 快环单拍执行（故障检测 + 预偏置软启动 + 双环 + 占空比前馈）。
 *  @details
 *    阶段 1：安全封波初始化并执行 armed 联锁、采样/联锁/输入窗/输出过压/电感过流保护；
 *    阶段 2：首拍以 max(vout, vin) 预置软启动初值，将目标参考钳位不低于 vin 后斜坡跟踪；
 *    阶段 3：电压外环 PI 计算电感电流参考，电流内环叠加稳态前馈 1 - vin/vout 生成下管占空比，
 *           触及占空比上下限时按误差方向冻结内环积分，防止饱和过冲。
 *  @param[in,out] boost 已初始化的 Boost 实例（单写者）。
 *  @param[in]     in    本拍输入/输出电压、电感电流、电压给定与联锁使能。
 *  @param[out]    out   完全覆写的主管占空比、前馈量、软启参考、电流参考、PWM 许可与故障位。
 *  @note 快环 ISR 调用；上下管互补死区与硬件过流快断由 BSP/硬件保障。
 */
void dpc_boost_fast_step_f32(dpc_boost_f32_t *boost, const dpc_boost_in_f32_t *in, dpc_boost_out_f32_t *out)
{
    static const dpc_boost_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((boost == NULL) || (boost->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        boost->armed = 1u;
        dpc_fault_set(&boost->fault, DPC_FAULT_INPUT);
        out->faults = boost->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_boost_reset(boost);
        boost->armed = 0u;
        out->faults  = boost->fault.active;
        return;
    }

    boost->armed = 1u;
    dpc_fault_set(&boost->fault, dpc_priv_boost_sample(boost, in));
    if (boost->fault.active == 0u)
    {
        if (boost->ss_init == 0u)
        {
            boost->start.ramp.value = (in->vout > in->vin) ? in->vout : in->vin;
            boost->ss_init          = 1u;
        }
        const dpc_f32_t v_target = (in->reference > in->vin) ? in->reference : in->vin;
        out->ramp_ref            = dpc_softstart_run_f32(&boost->start, v_target, 1u);

        /* 电压外环 PI 输出电感电流参考；内环 PI 叠加解析占空比前馈并做方向抗饱和。 */
        const dpc_f32_t err_v = out->ramp_ref - in->vout;
        out->current_ref      = dpc_pi_run_f32(&boost->outer, err_v);

        const dpc_f32_t err_i    = out->current_ref - in->il;
        const dpc_f32_t old_i_it = boost->inner.integ;
        const dpc_f32_t u_i      = dpc_pi_run_f32(&boost->inner, err_i);

        dpc_f32_t d_ff = 0.0f;
        if (boost->ff_enable == 1u)
        {
            const dpc_f32_t v_den = (in->vout > in->vin) ? in->vout : in->vin;
            d_ff                  = dpc_priv_boost_clamp(1.0f - (in->vin / v_den), 0.0f, boost->duty_max);
        }
        out->duty_ff = d_ff;

        dpc_f32_t duty = d_ff + u_i;
        if (duty > boost->duty_max)
        {
            duty = boost->duty_max;
            if (err_i > 0.0f)
            {
                boost->inner.integ = old_i_it;
            }
        }
        else if (duty < boost->duty_min)
        {
            duty = boost->duty_min;
            if (err_i < 0.0f)
            {
                boost->inner.integ = old_i_it;
            }
        }
        out->duty = duty;

        if (dpc_isfinite_f32(out->duty) && dpc_isfinite_f32(out->current_ref) && dpc_isfinite_f32(out->ramp_ref))
        {
            out->pwm_enable = 1u;
        }
        else
        {
            *out = off;
            dpc_fault_set(&boost->fault, DPC_FAULT_NUMERIC);
        }
    }
    out->faults = boost->fault.active;
}

/** @brief 停机确认（armed==0）后清除 Boost 故障锁存并复位双环积分器。
 *  @param[in,out] boost 已初始化的 Boost 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_boost_clear_f32(dpc_boost_f32_t *boost)
{
    if (boost == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((boost->ready == 0u) || (boost->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_boost_reset(boost);
    dpc_fault_clear(&boost->fault, UINT32_MAX);
    return DPC_OK;
}
