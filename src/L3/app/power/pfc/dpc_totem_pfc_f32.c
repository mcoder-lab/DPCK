/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_totem_pfc_f32.c
 *  @brief 图腾柱 PFC 极性与高频开关命令的非重叠窗口。
 */
#include "L3/app/power/pfc/dpc_totem_pfc_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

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
        dpc_pi_reset_f32(&pfc->boost.current, 0.0f);
    }
    else if (pfc->remaining != 0u)
    {
        out->blanking = 1u;
        --pfc->remaining;
        dpc_pi_reset_f32(&pfc->boost.current, 0.0f);
    }
    if ((sign == 0) || (out->blanking != 0u) || (pfc->remaining != 0u))
    {
        out->blanking = 1u;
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

dpc_status_t dpc_totem_pfc_clear_f32(dpc_totem_pfc_f32_t *pfc)
{
    if ((pfc == NULL) || (pfc->ready == 0u))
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
