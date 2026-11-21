/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pi_q31.c
 *  @brief Q31 定点 PI 初始化、无扰在线改参与复位实现。
 */
#include "L2/ctrl/controller/dpc_pi_q31.h"

static dpc_q31_t dpc_priv_clamp_q31(dpc_q31_t value, dpc_q31_t lower, dpc_q31_t upper)
{
    if (value > upper)
    {
        return upper;
    }
    if (value < lower)
    {
        return lower;
    }
    return value;
}

dpc_status_t dpc_pi_init_q31(dpc_pi_q31_t *pi, const dpc_pi_cfg_q31_t *cfg)
{
    if (pi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_pi_q31_t empty = {0};
    *pi                      = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->kp_q31 < 0) || (cfg->ki_ts_q31 < 0) || (cfg->kp_shift > 15u) || (cfg->ki_shift > 15u) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    pi->kp_q31    = cfg->kp_q31;
    pi->ki_ts_q31 = cfg->ki_ts_q31;
    pi->kp_shift  = cfg->kp_shift;
    pi->ki_shift  = cfg->ki_shift;
    pi->out_min   = cfg->out_min;
    pi->out_max   = cfg->out_max;
    pi->out       = dpc_priv_clamp_q31(0, pi->out_min, pi->out_max);
    return DPC_OK;
}

dpc_status_t dpc_pi_update_cfg_q31(dpc_pi_q31_t *pi, const dpc_pi_cfg_q31_t *cfg)
{
    if (pi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_pi_q31_t checked;
    const dpc_status_t status = dpc_pi_init_q31(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    pi->kp_q31    = checked.kp_q31;
    pi->ki_ts_q31 = checked.ki_ts_q31;
    pi->kp_shift  = checked.kp_shift;
    pi->ki_shift  = checked.ki_shift;
    pi->out_min   = checked.out_min;
    pi->out_max   = checked.out_max;
    pi->integ     = dpc_priv_clamp_q31(pi->integ, (pi->out_min < 0) ? pi->out_min : 0,
                                       (pi->out_max > 0) ? pi->out_max : 0);
    pi->out       = dpc_priv_clamp_q31(pi->out, pi->out_min, pi->out_max);
    return DPC_OK;
}

void dpc_pi_reset_q31(dpc_pi_q31_t *pi, dpc_q31_t preset)
{
    DPC_ASSERT(pi != NULL);
    const dpc_q31_t clamped = dpc_priv_clamp_q31(preset, pi->out_min, pi->out_max);
    pi->integ               = clamped;
    pi->out                 = clamped;
    pi->is_saturated        = 0u;
}
