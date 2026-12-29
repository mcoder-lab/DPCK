/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_dab_sps_f32.c
 *  @brief 双有源桥（DAB）单移相（SPS）电压闭环、预偏置软启动与保护停机实现。
 *  @details
 *    控制律：传输功率 P = n*V1*V2*phi*(1 - 2|phi|) / (2*fs*Lk)，外环 PI 由 (v_ref - v_sec)
 *    直接输出有符号移相角 phi ∈ [-phase_limit, +phase_limit]，支持正反向能量流。
 */
#include "L3/app/power/dcdc/dpc_dab_sps_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/** @brief 初始化双有源桥单移相（DAB SPS）双向电压 PI、软启动与保护阈值。
 *  @details 校验原/副边电压窗、漏感过流、移相上限（<=0.25 周期以保证单调功率区）；失败清零实例。
 *  @param[out] dab DAB SPS 实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（含双向电压 PI、斜坡速率与原副边保护边界）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；phase_limit <= 0.25 对应 ±90° 最大单调功率点。
 */
dpc_status_t dpc_dab_sps_init_f32(dpc_dab_sps_f32_t *dab, const dpc_dab_sps_cfg_f32_t *cfg)
{
    if (dab == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_dab_sps_f32_t empty = {0};
    *dab                                 = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->slew) ||
        !dpc_isfinite_f32(cfg->primary_min) || !dpc_isfinite_f32(cfg->primary_max) ||
        !dpc_isfinite_f32(cfg->secondary_min) || !dpc_isfinite_f32(cfg->secondary_trip) ||
        !dpc_isfinite_f32(cfg->current_trip) || !dpc_isfinite_f32(cfg->phase_limit))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 0.01f) || (cfg->slew <= 0.0f) || (cfg->slew > 1.0e6f) ||
        (cfg->primary_min < 1.0e-3f) || (cfg->primary_max <= cfg->primary_min) || (cfg->primary_max > 1.0e6f) ||
        (cfg->secondary_min < 1.0e-3f) || (cfg->secondary_trip <= cfg->secondary_min) ||
        (cfg->secondary_trip > 1.0e6f) || (cfg->current_trip <= 0.0f) || (cfg->current_trip > 1.0e6f) ||
        (cfg->phase_limit <= 0.0f) || (cfg->phase_limit > 0.25f) || (cfg->voltage.ts < cfg->ts) ||
        (cfg->voltage.ts > cfg->ts) || (cfg->voltage.out_min >= 0.0f) || (cfg->voltage.out_min < -cfg->phase_limit) ||
        (cfg->voltage.out_max <= 0.0f) || (cfg->voltage.out_max > cfg->phase_limit) ||
        (cfg->voltage.kp > 1.0e6f) || (cfg->voltage.ki > 1.0e6f) ||
        (dpc_pi_init_f32(&dab->voltage, &cfg->voltage) != DPC_OK) ||
        (dpc_softstart_init_f32(&dab->start, cfg->slew, cfg->ts) != DPC_OK))
    {
        *dab = empty;
        return DPC_ERR_RANGE;
    }
    dab->primary_min    = cfg->primary_min;
    dab->primary_max    = cfg->primary_max;
    dab->secondary_min  = cfg->secondary_min;
    dab->secondary_trip = cfg->secondary_trip;
    dab->current_trip   = cfg->current_trip;
    dab->phase_limit    = cfg->phase_limit;
    dab->ready          = 1u;
    return DPC_OK;
}

static void dpc_priv_dab_reset(dpc_dab_sps_f32_t *dab)
{
    dpc_pi_reset_f32(&dab->voltage, 0.0f);
    (void)dpc_softstart_run_f32(&dab->start, 0.0f, 0u);
}

static uint32_t dpc_priv_dab_sample(const dpc_dab_sps_f32_t *dab, const dpc_dab_sps_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || !dpc_isfinite_f32(in->primary) ||
        !dpc_isfinite_f32(in->secondary) || !dpc_isfinite_f32(in->current) || !dpc_isfinite_f32(in->reference))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->primary < dab->primary_min) || (in->primary > dab->primary_max) || (in->secondary < dab->secondary_min))
    {
        return DPC_FAULT_BUS;
    }
    if ((in->secondary >= dab->secondary_trip) || (in->reference >= dab->secondary_trip))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->current >= dab->current_trip) || (in->current <= -dab->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->reference < dab->secondary_min) || (in->reference < 0.0f))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

/** @brief DAB SPS 快环单拍执行（含安全保护、预偏置斜坡与双向单移相计算）。
 *  @details
 *    阶段 1：安全封波初始化并检测输入空指针/非法使能/硬件互锁/过压/过流；
 *    阶段 2：启动首拍从实测副边电压 in->secondary 起步斜坡，避免反向大电流泄放；
 *    阶段 3：电压 PI 输出有符号移相 phi（正为原->副正向传能，负为反向回馈），生成 50% 双桥相位。
 *  @param[in,out] dab 已初始化的 DAB SPS 实例（单写者）。
 *  @param[in]     in  本拍原/副边电压、漏感电流、给定电压、采样与硬件互锁状态。
 *  @param[out]    out 完全覆写的原/副边桥相位、软启参考、PWM 许可与故障位。
 *  @note 快环 ISR 调用；变压器防磁偏与四桥臂死区互补驱动由硬件/BSP 保障。
 */
void dpc_dab_sps_fast_step_f32(dpc_dab_sps_f32_t *dab, const dpc_dab_sps_in_f32_t *in, dpc_dab_sps_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_dab_sps_out_f32_t off = {0};
    *out                                   = off;
    if ((dab == NULL) || (dab->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        /* 输入缺失或使能非法时，必须在明确观察到停机后才能清故障。 */
        dab->armed = 1u;
        dpc_fault_set(&dab->fault, DPC_FAULT_INPUT);
    }
    else if (in->enable == 0u)
    {
        dpc_priv_dab_reset(dab);
        dab->armed = 0u;
    }
    else
    {
        dab->armed = 1u;
        dpc_fault_set(&dab->fault, dpc_priv_dab_sample(dab, in));
        if (dab->fault.active == 0u)
        {
            if (dab->start.ramp.value <= 0.0f)
            {
                /* 软启动先从实际二次侧电压起步，不会因参考从零爬升而误放电。 */
                dab->start.ramp.value = in->secondary;
            }
            out->ramp_ref         = dpc_softstart_run_f32(&dab->start, in->reference, 1u);
            const dpc_f32_t phase = dpc_pi_run_f32(&dab->voltage, out->ramp_ref - in->secondary);
            if (dpc_isfinite_f32(phase) && (phase <= dab->phase_limit) && (phase >= -dab->phase_limit))
            {
                dpc_phase_shift_run_f32(phase, &out->phase);
                out->pwm_enable = 1u;
            }
            else
            {
                *out = off;
                dpc_fault_set(&dab->fault, DPC_FAULT_NUMERIC);
            }
        }
    }
    out->faults = dab->fault.active;
}

/** @brief 停机确认（armed==0）后清除 DAB SPS 故障锁存并复位电压 PI 与软启。
 *  @param[in,out] dab 已初始化的 DAB SPS 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须在外部观测到 enable==0 后显式调用。
 */
dpc_status_t dpc_dab_sps_clear_f32(dpc_dab_sps_f32_t *dab)
{
    if (dab == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dab->ready == 0u) || (dab->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_dab_reset(dab);
    dpc_fault_clear(&dab->fault, UINT32_MAX);
    return DPC_OK;
}
