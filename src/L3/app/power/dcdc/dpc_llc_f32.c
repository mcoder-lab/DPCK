/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_llc_f32.c
 *  @brief LLC 谐振变换器变频调频（PFM）、轻载 Burst 与预偏置软启动实现。
 *  @details
 *    工作在感性区（f_sw >= f_min），开关频率越高直流增益越低：
 *    控制量 u = PI(v_ref - vout) 增大时线性降低开关频率（抬高增益）；起动从高频上限
 *    f_max 下滑，轻载输出落入 Burst 滞回窗时停发脉冲以抑制空载电压上飘。
 */
#include "L3/app/power/dcdc/dpc_llc_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/** @brief 初始化半桥 LLC 谐振变换器 PFM 调频环、感性区下限、软启动与 Burst 门控。
 *  @details 强制约束 freq_min >= inductive_floor 且启动初频 initial == freq_max，严防容性直通。
 *  @param[out] llc LLC 实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（含电压 PI、PFM 频段/速率、Burst 滞回窗与保护阈值）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数或感性区边界越界。
 *  @note 初始化阶段调用，失败自动清零实例。
 */
dpc_status_t dpc_llc_init_f32(dpc_llc_f32_t *llc, const dpc_llc_cfg_f32_t *cfg)
{
    if (llc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_llc_f32_t empty = {0};
    *llc                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->slew) || !dpc_isfinite_f32(cfg->v_in_min) ||
        !dpc_isfinite_f32(cfg->v_in_max) || !dpc_isfinite_f32(cfg->v_out_min) || !dpc_isfinite_f32(cfg->v_out_trip) ||
        !dpc_isfinite_f32(cfg->current_trip) || !dpc_isfinite_f32(cfg->inductive_floor))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->slew <= 0.0f) || (cfg->slew > 1.0e6f) || (cfg->v_in_min < 1.0e-3f) || (cfg->v_in_max <= cfg->v_in_min) ||
        (cfg->v_in_max > 1.0e6f) || (cfg->v_out_min < 1.0e-3f) || (cfg->v_out_trip <= cfg->v_out_min) ||
        (cfg->v_out_trip > 1.0e6f) || (cfg->current_trip <= 0.0f) || (cfg->current_trip > 1.0e6f) ||
        (cfg->inductive_floor < 100.0f) || (cfg->frequency.freq_min < cfg->inductive_floor) ||
        (cfg->frequency.initial < cfg->frequency.freq_max) || (cfg->frequency.initial > cfg->frequency.freq_max) ||
        (cfg->voltage.ts < cfg->frequency.ts) || (cfg->voltage.ts > cfg->frequency.ts) ||
        (cfg->voltage.out_min < 0.0f) || (cfg->voltage.out_min > 0.0f) ||
        (cfg->voltage.out_max > cfg->frequency.freq_max - cfg->frequency.freq_min) ||
        (cfg->voltage.kp > 1.0e6f) || (cfg->voltage.ki > 1.0e6f) ||
        (dpc_pfm_init_f32(&llc->frequency, &cfg->frequency) != DPC_OK) ||
        (dpc_burst_init_f32(&llc->burst, &cfg->burst) != DPC_OK) ||
        (dpc_pi_init_f32(&llc->voltage, &cfg->voltage) != DPC_OK) ||
        (dpc_softstart_init_f32(&llc->start, cfg->slew, cfg->frequency.ts) != DPC_OK))
    {
        *llc = empty;
        return DPC_ERR_RANGE;
    }
    llc->v_in_min     = cfg->v_in_min;
    llc->v_in_max     = cfg->v_in_max;
    llc->v_out_min    = cfg->v_out_min;
    llc->v_out_trip   = cfg->v_out_trip;
    llc->current_trip = cfg->current_trip;
    llc->ready        = 1u;
    return DPC_OK;
}

static void dpc_priv_llc_reset(dpc_llc_f32_t *llc)
{
    (void)dpc_softstart_run_f32(&llc->start, 0.0f, 0u);
    dpc_pi_reset_f32(&llc->voltage, 0.0f);
    (void)dpc_burst_run_f32(&llc->burst, 0.0f, 0u);
    llc->frequency.frequency = llc->frequency.freq_max;
}

static uint32_t dpc_priv_llc_sample(const dpc_llc_f32_t *llc, const dpc_llc_in_f32_t *in)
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

/** @brief LLC 谐振变换器快环单拍执行（安全门控 + 预偏置软启 + Burst + 感性区 PFM 调频）。
 *  @details
 *    阶段 1：安全封波初始化，执行采样/互锁/输入母线/输出过压/谐振过流检测与 armed 联锁；
 *    阶段 2：首拍以实测 vout 起步软启，同时由 load_norm 驱动滞回 Burst 门控；
 *    阶段 3：Burst 导通期运行电压 PI 输出频率下调量 correction，经 request = freq_max - correction
 *           反方向降频抬升增益并由 PFM 限速输出；Burst 休眠期清零 PI 并将频率复位至 freq_max。
 *  @param[in,out] llc 已初始化的 LLC 实例（单写者）。
 *  @param[in]     in  本拍母线/输出电压、谐振电流、给定电压、归一化负载与互锁使能。
 *  @param[out]    out 完全覆写的开关频率 [Hz]、50% 占空比、Burst 状态、PWM 许可与故障位。
 *  @note 快环 ISR 调用；上下管互补死区与硬件过流快断须由驱动芯片/BSP 保障。
 */
void dpc_llc_fast_step_f32(dpc_llc_f32_t *llc, const dpc_llc_in_f32_t *in, dpc_llc_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_llc_out_f32_t off = {0};
    *out                               = off;
    if ((llc == NULL) || (llc->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        /* 输入缺失或使能非法时，必须在明确观察到停机后才能清故障。 */
        llc->armed = 1u;
        dpc_fault_set(&llc->fault, DPC_FAULT_INPUT);
    }
    else if (in->enable == 0u)
    {
        dpc_priv_llc_reset(llc);
        llc->armed = 0u;
    }
    else
    {
        llc->armed = 1u;
        dpc_fault_set(&llc->fault, dpc_priv_llc_sample(llc, in));
        if (llc->fault.active == 0u)
        {
            if (llc->start.ramp.value <= 0.0f)
            {
                llc->start.ramp.value = in->vout;
            }
            out->ramp_ref = dpc_softstart_run_f32(&llc->start, in->reference, 1u);
            out->burst_on = dpc_burst_run_f32(&llc->burst, in->load_norm, 1u);
            if (out->burst_on != 0u)
            {
                const dpc_f32_t correction = dpc_pi_run_f32(&llc->voltage, out->ramp_ref - in->vout);
                const dpc_f32_t request    = llc->frequency.freq_max - correction;
                out->frequency             = dpc_pfm_run_f32(&llc->frequency, request);
                if (dpc_isfinite_f32(out->frequency))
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
            else
            {
                /* 休眠期间不允许内环积分且频率回到高频安全启动点。 */
                dpc_pi_reset_f32(&llc->voltage, 0.0f);
                llc->frequency.frequency = llc->frequency.freq_max;
            }
        }
    }
    out->faults = llc->fault.active;
}

/** @brief 停机确认（armed==0）后清除 LLC 故障锁存并将频率复位回最高安全频率 freq_max。
 *  @param[in,out] llc 已初始化的 LLC 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_llc_clear_f32(dpc_llc_f32_t *llc)
{
    if (llc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((llc->ready == 0u) || (llc->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_llc_reset(llc);
    dpc_fault_clear(&llc->fault, UINT32_MAX);
    return DPC_OK;
}
