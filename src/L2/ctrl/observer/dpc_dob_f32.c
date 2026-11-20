/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_dob_f32.c
 *  @brief 一阶 LESO 形式输入扰动辨识，离散状态显式限幅。
 */
#include "L2/ctrl/observer/dpc_dob_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_dob_init_f32(dpc_dob_f32_t *dob, const dpc_dob_cfg_f32_t *cfg)
{
    if (dob == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_dob_f32_t empty = {0};
    *dob = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->a) == 0u) ||
        (dpc_isfinite_f32(cfg->b) == 0u) || (dpc_isfinite_f32(cfg->l1) == 0u) ||
        (dpc_isfinite_f32(cfg->l2) == 0u) || (dpc_isfinite_f32(cfg->disturbance_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->a < 0.0f) || (cfg->a >= 1.0f) ||
        (cfg->b < 1.0e-6f) || (cfg->b > 10.0f) ||
        (cfg->l1 <= 0.0f) || (cfg->l1 > 1.0f) ||
        (cfg->l2 <= 0.0f) || (cfg->l2 > 1.0f) ||
        (cfg->disturbance_max <= 0.0f) || (cfg->disturbance_max > 1.0e4f))
    {
        return DPC_ERR_RANGE;
    }
    dob->a = cfg->a;
    dob->b = cfg->b;
    dob->l1 = cfg->l1;
    dob->l2_over_b = cfg->l2/cfg->b;
    dob->maximum = cfg->disturbance_max;
    dob->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_dob_run_f32(dpc_dob_f32_t *dob, dpc_f32_t measured, dpc_f32_t applied)
{
    if ((dob == NULL) || (dob->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f32(measured) == 0u) || (dpc_isfinite_f32(applied) == 0u) ||
        (measured < -1.0e4f) || (measured > 1.0e4f) ||
        (applied < -1.0e4f) || (applied > 1.0e4f))
    {
        dpc_dob_reset_f32(dob);
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t prediction = dob->a*dob->xhat + dob->b*(applied + dob->disturbance);
    const dpc_f32_t residual = measured - prediction;
    dob->xhat = prediction + dob->l1*residual;
    dpc_f32_t estimated = dob->disturbance + dob->l2_over_b*residual;
    if (estimated > dob->maximum)
    {
        estimated = dob->maximum;
    }
    else if (estimated < -dob->maximum)
    {
        estimated = -dob->maximum;
    }
    dob->disturbance = estimated;
    if ((dpc_isfinite_f32(dob->xhat) == 0u) || (dpc_isfinite_f32(estimated) == 0u) ||
        (dob->xhat > 1.0e6f) || (dob->xhat < -1.0e6f))
    {
        dpc_dob_reset_f32(dob);
        return DPC_ERR_RANGE;
    }
    dob->valid = 1u;
    return DPC_OK;
}
void dpc_dob_reset_f32(dpc_dob_f32_t *dob)
{
    dob->xhat = 0.0f;
    dob->disturbance = 0.0f;
    dob->valid = 0u;
}
