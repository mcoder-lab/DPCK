/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_boost_pfc_f32.c
 *  @brief 单相桥式 Boost PFC 控制器实现（母线外环 + 整流电感电流内环 + 占空比前馈）。
 *  @details
 *    控制框图：
 *      - 慢环（每 voltage_div 拍）：vbus_ref(预充母线软启) - vbus -> 电压 PI -> current_peak；
 *      - 快环：i_ref = current_peak * clamp(|vac|/ac_peak, 0, 1)，
 *        duty = clamp((1 - |vac|/vbus) + PI_i(i_ref - il), 0, duty_max)，含外环抗饱和；
 *      - 同步与计量：每拍更新 SOGI-PLL 与单相有功/视在功率估算。
 */
#include "L3/app/power/pfc/dpc_boost_pfc_f32.h"
#include "L1/math/dpc_basic_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 内部辅助：校验单相 Boost PFC 交流幅值、母线窗口、过流与分频配置范围。 */
static uint16_t dpc_priv_pfc_config(const dpc_boost_pfc_cfg_f32_t *cfg)
{
    return (uint16_t)(dpc_isfinite_f32(cfg->ts) && (cfg->ts >= 1.0e-6f) && (cfg->ts <= 1.0e-3f) &&
                      dpc_isfinite_f32(cfg->ac_peak) && (cfg->ac_peak >= 1.0f) && (cfg->ac_peak <= 1500.0f) &&
                      dpc_isfinite_f32(cfg->ac_limit) && (cfg->ac_limit > cfg->ac_peak) && (cfg->ac_limit <= 2000.0f) &&
                      dpc_isfinite_f32(cfg->bus_min) && (cfg->bus_min >= 1.0f) && dpc_isfinite_f32(cfg->bus_trip) &&
                      (cfg->bus_trip > cfg->bus_min) && (cfg->bus_trip <= 3000.0f) &&
                      dpc_isfinite_f32(cfg->current_trip) && (cfg->current_trip > 0.0f) &&
                      (cfg->current_trip <= 1000.0f) && dpc_isfinite_f32(cfg->duty_max) && (cfg->duty_max > 0.0f) &&
                      (cfg->duty_max <= 0.97f) && dpc_isfinite_f32(cfg->zero_band) && (cfg->zero_band >= 0.0f) &&
                      (cfg->zero_band <= 0.1f * cfg->ac_peak) && (cfg->voltage_div >= 1u) &&
                      (cfg->voltage_div <= 1000u));
}

/** @brief 初始化单相桥式 Boost PFC（SOGI-PLL + 慢速母线外环 + 快速电感电流内环）。
 *  @details 校验电压外环分频周期一致、双环 PI 限幅与保护门限，并初始化软启动与功率计量；失败清零。
 *  @param[out] pfc Boost PFC 实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（支持高压/大功率参数上限 ac_peak<=1500V, bus_trip<=3000V）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_RANGE 参数越界或子模块初始化失败。
 *  @note 初始化阶段调用；电压外环带宽建议 10~15 Hz 以抑制 100 Hz 母线纹波耦合。
 */
dpc_status_t dpc_boost_pfc_init_f32(dpc_boost_pfc_f32_t *pfc, const dpc_boost_pfc_cfg_f32_t *cfg)
{
    if (pfc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_boost_pfc_f32_t empty = {0};
    *pfc                                   = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_priv_pfc_config(cfg))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t voltage_ts = cfg->ts * (dpc_f32_t)cfg->voltage_div;
    if ((cfg->grid.srf.ts < cfg->ts) || (cfg->grid.srf.ts > cfg->ts) || (cfg->current.ts < cfg->ts) ||
        (cfg->current.ts > cfg->ts) || (cfg->voltage.ts < voltage_ts * 0.99999f) ||
        (cfg->voltage.ts > voltage_ts * 1.00001f) || (cfg->voltage.out_min < 0.0f) || (cfg->voltage.out_min > 0.0f) ||
        (cfg->voltage.out_max > cfg->current_trip) || (cfg->current.out_min > 0.0f) || (cfg->current.out_max < 0.0f) ||
        (cfg->current.out_min < -0.95f) || (cfg->current.out_max > 0.95f) || (cfg->voltage.kp > 1.0e6f) ||
        (cfg->voltage.ki > 1.0e6f) || (cfg->current.kp > 1.0e6f) || (cfg->current.ki > 1.0e6f) ||
        (dpc_sogi_pll_init_f32(&pfc->grid, &cfg->grid) != DPC_OK) ||
        (dpc_pi_init_f32(&pfc->voltage, &cfg->voltage) != DPC_OK) ||
        (dpc_pi_init_f32(&pfc->current, &cfg->current) != DPC_OK) ||
        (dpc_softstart_init_f32(&pfc->start, cfg->slew, cfg->ts) != DPC_OK) ||
        (dpc_power_init_f32(&pfc->power, cfg->ts, 0.1f) != DPC_OK))
    {
        *pfc = empty;
        return DPC_ERR_RANGE;
    }
    pfc->inv_ac_peak  = 1.0f / cfg->ac_peak;
    pfc->ac_limit     = cfg->ac_limit;
    pfc->bus_min      = cfg->bus_min;
    pfc->bus_trip     = cfg->bus_trip;
    pfc->current_trip = cfg->current_trip;
    pfc->duty_max     = cfg->duty_max;
    pfc->zero_band    = cfg->zero_band;
    pfc->voltage_div  = cfg->voltage_div;
    pfc->ready        = 1u;
    return DPC_OK;
}

static void dpc_priv_pfc_reset(dpc_boost_pfc_f32_t *pfc)
{
    (void)dpc_softstart_run_f32(&pfc->start, 0.0f, 0u);
    dpc_pi_reset_f32(&pfc->current, 0.0f);
    dpc_pi_reset_f32(&pfc->voltage, 0.0f);
    pfc->grid.previous         = 0.0f;
    pfc->grid.quadrature.alpha = 0.0f;
    pfc->grid.quadrature.beta  = 0.0f;
    pfc->grid.pll.theta        = 0.0f;
    pfc->grid.pll.omega        = pfc->grid.pll.omega_nom;
    dpc_pi_reset_f32(&pfc->grid.pll.loop, 0.0f);
    pfc->current_peak = 0.0f;
    pfc->counter      = 0u;
}

static uint32_t dpc_priv_pfc_sample(const dpc_boost_pfc_f32_t *pfc, const dpc_boost_pfc_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->grid_valid != 1u) || !dpc_isfinite_f32(in->vac) ||
        !dpc_isfinite_f32(in->vbus) || !dpc_isfinite_f32(in->il) || !dpc_isfinite_f32(in->vbus_ref))
    {
        return DPC_FAULT_INPUT;
    }
    const dpc_f32_t magnitude = (in->vac < 0.0f) ? -in->vac : in->vac;
    if ((magnitude > pfc->ac_limit) || (in->vbus < pfc->bus_min))
    {
        return DPC_FAULT_BUS;
    }
    if ((in->vbus >= pfc->bus_trip) || (in->vbus_ref >= pfc->bus_trip))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->il < 0.0f) || (in->il >= pfc->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->vbus_ref <= pfc->bus_min) || (in->vbus <= magnitude + 5.0f))
    {
        return DPC_FAULT_BUS;
    }
    return 0u;
}

/** @brief 单相 Boost PFC 快环单拍执行（分频电压外环 + SOGI-PLL + 前馈电流内环与抗饱和）。
 *  @details
 *    阶段 1：安全封波初始化、采样/电网/母线欠过压（含 vbus > |vac|+5V 升压约束）与过流保护；
 *    阶段 2：首拍以实测预充母线 vbus 起坡软启，每 voltage_div 拍更新母线外环电流幅值 current_peak；
 *    阶段 3：更新 SOGI-PLL 与功率估算（含 PLL 有限性保护），避开过零死区 zero_band；
 *    阶段 4：按 |vac|/ac_peak 合成正弦电流指令，叠加前馈 (1 - |vac|/vbus) 与外环方向抗饱和。
 *  @param[in,out] pfc 已初始化的 Boost PFC 实例（单写者）。
 *  @param[in]     in  本拍交流输入电压、直流母线电压、整流电感电流、母线给定与使能信号。
 *  @param[out]    out 完全覆写的占空比、电流参考、锁相角、PWM 许可与故障位。
 *  @note 快环 ISR 调用；逐周期硬件峰值限流与防浪涌预充继电器须由外部保障。
 */
void dpc_boost_pfc_fast_step_f32(dpc_boost_pfc_f32_t *pfc, const dpc_boost_pfc_in_f32_t *in,
                                 dpc_boost_pfc_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_boost_pfc_out_f32_t off = {0};
    *out                                     = off;
    if ((pfc == NULL) || (pfc->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        /* 输入缺失或使能非法时，必须在明确观察到停机后才能清故障。 */
        pfc->armed = 1u;
        dpc_fault_set(&pfc->fault, DPC_FAULT_INPUT);
    }
    else if (in->enable == 0u)
    {
        dpc_priv_pfc_reset(pfc);
        pfc->armed = 0u;
    }
    else
    {
        pfc->armed = 1u;
        dpc_fault_set(&pfc->fault, dpc_priv_pfc_sample(pfc, in));
        if (pfc->fault.active == 0u)
        {
            if (pfc->counter == 0u)
            {
                /* 预充电母线为软启动起点，不允许从零参考引入母线塌陷。 */
                if (pfc->start.ramp.value <= 0.0f)
                {
                    pfc->start.ramp.value = in->vbus;
                }
            }
            out->ramp_ref = dpc_softstart_run_f32(&pfc->start, in->vbus_ref, 1u);
            if (pfc->counter == 0u)
            {
                pfc->current_peak = dpc_pi_run_f32(&pfc->voltage, out->ramp_ref - in->vbus);
            }
            ++pfc->counter;
            if (pfc->counter >= pfc->voltage_div)
            {
                pfc->counter = 0u;
            }
            const dpc_f32_t magnitude = (in->vac < 0.0f) ? -in->vac : in->vac;
            const dpc_f32_t pll_theta = dpc_sogi_pll_run_f32(&pfc->grid, in->vac);
            if (!dpc_isfinite_f32(pll_theta) || !dpc_isfinite_f32(pfc->grid.pll.omega))
            {
                *out = off;
                dpc_fault_set(&pfc->fault, DPC_FAULT_NUMERIC);
                out->faults = pfc->fault.active;
                return;
            }
            const dpc_f32_t grid_i = (in->vac < 0.0f) ? -in->il : in->il;
            dpc_power_update_f32(&pfc->power, in->vac, grid_i);
            out->theta = pll_theta;
            if (magnitude > pfc->zero_band)
            {
                const dpc_f32_t vac_norm = dpc_clamp_f32(magnitude * pfc->inv_ac_peak, 0.0f, 1.0f);
                out->current_ref         = pfc->current_peak * vac_norm;
                const dpc_f32_t err_i       = out->current_ref - in->il;
                const dpc_f32_t old_i_integ = pfc->current.integ;
                const dpc_f32_t feedback    = dpc_pi_run_f32(&pfc->current, err_i);
                /* 升压占空比前馈 d_ff = 1 - |vac| / vbus；
                 * 前馈+PI 外环钳位时按误差方向回退积分，消除过零后电流尖峰。
                 */
                const dpc_f32_t feedforward = 1.0f - magnitude / in->vbus;
                const dpc_f32_t raw_duty    = feedforward + feedback;
                out->duty                   = dpc_clamp_f32(raw_duty, 0.0f, pfc->duty_max);
                if (((raw_duty > pfc->duty_max) && (err_i > 0.0f)) || ((raw_duty < 0.0f) && (err_i < 0.0f)))
                {
                    pfc->current.integ = old_i_integ;
                }
                if (dpc_isfinite_f32(out->duty))
                {
                    out->pwm_enable = 1u;
                }
                else
                {
                    *out = off;
                    dpc_fault_set(&pfc->fault, DPC_FAULT_NUMERIC);
                }
            }
            else
            {
                dpc_pi_reset_f32(&pfc->current, 0.0f);
            }
        }
    }
    out->faults = pfc->fault.active;
}

/** @brief 停机确认（armed==0）后清除 Boost PFC 故障锁存并复位 PLL 与双环状态。
 *  @param[in,out] pfc 已初始化的 Boost PFC 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 后再显式调用。
 */
dpc_status_t dpc_boost_pfc_clear_f32(dpc_boost_pfc_f32_t *pfc)
{
    if (pfc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((pfc->ready == 0u) || (pfc->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_pfc_reset(pfc);
    dpc_fault_clear(&pfc->fault, UINT32_MAX);
    return DPC_OK;
}
