/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_totem_pfc_f32.c
 *  @brief 无桥图腾柱（Totem-Pole）PFC 极性换向消隐与高低频桥臂驱动实现。
 *  @details
 *    复用内部 dpc_boost_pfc_f32_t 双闭环：在工频电压过零区（|vac| <= polarity_band）与
 *    极性切换后的 blank_samples 拍内封锁高频/工频开关并冻结内外环积分，杜绝工频管换向
 *    瞬间的反向恢复电流尖峰；同时监测反向电流超限（reversal_current）防直通。
 */
#include "L3/app/power/pfc/dpc_totem_pfc_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/** @brief 初始化无桥图腾柱 PFC（极性过零死区、换向消隐拍数、反向电流门限与内嵌 Boost 双环）。
 *  @details 要求 polarity_band >= boost.zero_band，保障工频臂换向始终在高频封波区内完成；失败清零。
 *  @param[out] pfc 图腾柱 PFC 实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（含内嵌 Boost PFC 参数、极性死区、消隐拍数与反流保护阈值）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用。
 */
dpc_status_t dpc_totem_pfc_init_f32(dpc_totem_pfc_f32_t *pfc, const dpc_totem_pfc_cfg_f32_t *cfg)
{
    if (pfc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_totem_pfc_f32_t empty = {0};
    *pfc                                   = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->polarity_band) || !dpc_isfinite_f32(cfg->reversal_current))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->polarity_band < cfg->boost.zero_band) || (cfg->polarity_band > 0.1f * cfg->boost.ac_peak) ||
        (cfg->polarity_band <= 0.0f) || (cfg->reversal_current < 0.0f) ||
        (cfg->reversal_current > cfg->boost.current_trip) || (cfg->blank_samples == 0u) ||
        (cfg->blank_samples > 1000u) || (dpc_boost_pfc_init_f32(&pfc->boost, &cfg->boost) != DPC_OK))
    {
        *pfc = empty;
        return DPC_ERR_RANGE;
    }
    pfc->polarity_band = cfg->polarity_band;
    pfc->reverse_limit = cfg->reversal_current;
    pfc->blank_samples = cfg->blank_samples;
    pfc->ready         = 1u;
    return DPC_OK;
}

/** @brief 无桥图腾柱 PFC 快环单拍执行（反流监测 + 过零换向消隐 + 外环冻结 + 高低频桥臂分配）。
 *  @details
 *    阶段 1：安全封波初始化，校验输入/互锁与电压-电流极性一致性（反流超限锁存故障）；
 *    阶段 2：备份外环电压 PI 与软启状态，取 |il_signed| 送入内嵌 Boost PFC 双环计算；
 *    阶段 3：检测交流电压正负半周切换，在过零死区及 blank_samples 拍内封锁全部管子并冻结外环；
 *    阶段 4：消隐结束后按半周极性导通对应工频臂（lf_positive / lf_negative）并使能高频臂。
 *  @param[in,out] pfc 已初始化的图腾柱 PFC 实例（单写者）。
 *  @param[in]     in  本拍有符号交流电压、有符号电感电流、直流母线电压与互锁使能信号。
 *  @param[out]    out 完全覆写的高频占空比/使能、工频正负半周导通命令、消隐标志与故障位。
 *  @note 快环 ISR 调用；高低频桥臂死区与硬件退饱和保护由驱动级负责。
 */
void dpc_totem_pfc_fast_step_f32(dpc_totem_pfc_f32_t *pfc, const dpc_totem_pfc_in_f32_t *in,
                                 dpc_totem_pfc_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_totem_pfc_out_f32_t off = {0};
    *out                                     = off;
    if ((pfc == NULL) || (pfc->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if (in == NULL)
    {
        pfc->boost.armed = 1u;
        dpc_fault_set(&pfc->boost.fault, DPC_FAULT_INPUT);
        out->faults = pfc->boost.fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        const dpc_boost_pfc_in_f32_t stopped = {0};
        dpc_boost_pfc_out_f32_t      result;
        dpc_boost_pfc_fast_step_f32(&pfc->boost, &stopped, &result);
        pfc->last_sign = 0;
        pfc->remaining = pfc->blank_samples;
        out->faults    = result.faults;
        return;
    }
    if ((in->enable != 1u) || (in->interlock_ok != 1u) || !dpc_isfinite_f32(in->vac) ||
        !dpc_isfinite_f32(in->il_signed))
    {
        pfc->boost.armed = 1u;
        dpc_fault_set(&pfc->boost.fault, DPC_FAULT_INPUT);
        out->faults = pfc->boost.fault.active;
        return;
    }
    const dpc_f32_t magnitude = (in->il_signed < 0.0f) ? -in->il_signed : in->il_signed;
    if (((in->vac > pfc->polarity_band) && (in->il_signed < -pfc->reverse_limit)) ||
        ((in->vac < -pfc->polarity_band) && (in->il_signed > pfc->reverse_limit)))
    {
        dpc_fault_set(&pfc->boost.fault, DPC_FAULT_INPUT);
    }
    /* 在执行内部 Boost PFC 步进前保存电压外环与软启动状态，若本拍处于工频过零消隐期则冻结外环积分。 */
    const dpc_f32_t old_v_integ = pfc->boost.voltage.integ;
    const dpc_f32_t old_v_out   = pfc->boost.voltage.out;
    const dpc_f32_t old_peak    = pfc->boost.current_peak;
    const dpc_f32_t old_ramp    = pfc->boost.start.ramp.value;
    const uint32_t  old_cnt     = pfc->boost.counter;

    const dpc_boost_pfc_in_f32_t rectified = {in->vac,          in->vbus,       magnitude, in->vbus_ref,
                                              in->sample_valid, in->grid_valid, 1u};
    dpc_boost_pfc_out_f32_t      boost;
    dpc_boost_pfc_fast_step_f32(&pfc->boost, &rectified, &boost);
    out->faults = boost.faults;
    if (boost.faults != 0u)
    {
        return;
    }
    int32_t sign = 0;
    if (in->vac > pfc->polarity_band)
    {
        sign = 1;
    }
    else if (in->vac < -pfc->polarity_band)
    {
        sign = -1;
    }
    if (sign != pfc->last_sign)
    {
        pfc->last_sign = sign;
        pfc->remaining = pfc->blank_samples;
    }
    if (sign == 0)
    {
        pfc->remaining = pfc->blank_samples;
    }
    else if (pfc->remaining != 0u)
    {
        out->blanking = 1u;
        --pfc->remaining;
    }
    if ((sign == 0) || (out->blanking != 0u) || (pfc->remaining != 0u))
    {
        /* 过零消隐关管期间冻结电压外环、清零电流内环并暂停软启动推进，防止出消隐后产生电流冲击。 */
        out->blanking               = 1u;
        dpc_pi_reset_f32(&pfc->boost.current, 0.0f);
        pfc->boost.voltage.integ    = old_v_integ;
        pfc->boost.voltage.out      = old_v_out;
        pfc->boost.current_peak     = old_peak;
        pfc->boost.start.ramp.value = old_ramp;
        pfc->boost.counter          = old_cnt;
    }
    else if (boost.pwm_enable != 0u)
    {
        out->duty        = boost.duty;
        out->current_ref = boost.current_ref;
        out->theta       = boost.theta;
        out->hf_enable   = 1u;
        out->lf_positive = (sign > 0) ? 1u : 0u;
        out->lf_negative = (sign < 0) ? 1u : 0u;
    }
}

/** @brief 停机确认后清除图腾柱 PFC（及内嵌 Boost 双环）故障锁存并重置消隐计数。
 *  @param[in,out] pfc 已初始化的图腾柱 PFC 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_totem_pfc_clear_f32(dpc_totem_pfc_f32_t *pfc)
{
    if (pfc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (pfc->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    const dpc_status_t status = dpc_boost_pfc_clear_f32(&pfc->boost);
    if (status == DPC_OK)
    {
        pfc->last_sign = 0;
        pfc->remaining = pfc->blank_samples;
    }
    return status;
}
