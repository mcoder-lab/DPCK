/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_dob_f32.c。 */
/** @file dpc_dob_f64.c
 *  @brief 一阶 LESO 形式输入扰动辨识，离散状态显式限幅。
 */
#include "L2/ctrl/observer/dpc_dob_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_dob_init_f64(dpc_dob_f64_t *dob, const dpc_dob_cfg_f64_t *cfg)
{
    if (dob == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_dob_f64_t empty = {0};
    *dob = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->a) == 0u) ||
        (dpc_isfinite_f64(cfg->b) == 0u) || (dpc_isfinite_f64(cfg->l1) == 0u) ||
        (dpc_isfinite_f64(cfg->l2) == 0u) || (dpc_isfinite_f64(cfg->disturbance_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->a < 0.0) || (cfg->a >= 1.0) ||
        (cfg->b < 1.0e-6) || (cfg->b > 10.0) ||
        (cfg->l1 <= 0.0) || (cfg->l1 > 1.0) ||
        (cfg->l2 <= 0.0) || (cfg->l2 > 1.0) ||
        (cfg->disturbance_max <= 0.0) || (cfg->disturbance_max > 1.0e4))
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
dpc_status_t dpc_dob_run_f64(dpc_dob_f64_t *dob, dpc_f64_t measured, dpc_f64_t applied)
{
    if ((dob == NULL) || (dob->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(measured) == 0u) || (dpc_isfinite_f64(applied) == 0u) ||
        (measured < -1.0e4) || (measured > 1.0e4) ||
        (applied < -1.0e4) || (applied > 1.0e4))
    {
        dpc_dob_reset_f64(dob);
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t prediction = dob->a*dob->xhat + dob->b*(applied + dob->disturbance);
    const dpc_f64_t residual = measured - prediction;
    dob->xhat = prediction + dob->l1*residual;
    dpc_f64_t estimated = dob->disturbance + dob->l2_over_b*residual;
    if (estimated > dob->maximum)
    {
        estimated = dob->maximum;
    }
    else if (estimated < -dob->maximum)
    {
        estimated = -dob->maximum;
    }
    dob->disturbance = estimated;
    if ((dpc_isfinite_f64(dob->xhat) == 0u) || (dpc_isfinite_f64(estimated) == 0u) ||
        (dob->xhat > 1.0e6) || (dob->xhat < -1.0e6))
    {
        dpc_dob_reset_f64(dob);
        return DPC_ERR_RANGE;
    }
    dob->valid = 1u;
    return DPC_OK;
}
void dpc_dob_reset_f64(dpc_dob_f64_t *dob)
{
    dob->xhat = 0.0;
    dob->disturbance = 0.0;
    dob->valid = 0u;
}
