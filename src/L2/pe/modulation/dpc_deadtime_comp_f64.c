/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_deadtime_comp_f32.c。 */
/** @file dpc_deadtime_comp_f64.c
 *  @brief 带过零过渡区的桥臂死区补偿初始化与 CPU 校验接口。
 */
#include "L2/pe/modulation/dpc_deadtime_comp_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static dpc_status_t dpc_deadtime_comp_ready(const dpc_deadtime_comp_f64_t *comp)
{
    if (comp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_isfinite_f64(comp->amount) || !dpc_isfinite_f64(comp->inv_band) || (comp->amount < 0.0) ||
        (comp->amount > 0.1) || (comp->inv_band <= 0.0))
    {
        return DPC_ERR_STATE;
    }
    return DPC_OK;
}

dpc_status_t dpc_deadtime_comp_init_f64(dpc_deadtime_comp_f64_t *comp, dpc_f64_t fraction, dpc_f64_t band)
{
    if (comp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    comp->amount   = 0.0;
    comp->inv_band = 0.0;
    if (!dpc_isfinite_f64(fraction) || !dpc_isfinite_f64(band))
    {
        return DPC_ERR_PARAM;
    }
    if ((fraction < 0.0) || (fraction > 0.1) || (band < 1.0e-6) || (band > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    comp->amount   = fraction;
    comp->inv_band = 1.0 / band;
    return DPC_OK;
}

dpc_status_t dpc_deadtime_comp_run_checked_f64(const dpc_deadtime_comp_f64_t *comp, dpc_f64_t duty,
                                               dpc_f64_t current, dpc_f64_t guard, dpc_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *out                      = 0.5;
    const dpc_status_t status = dpc_deadtime_comp_ready(comp);
    if (status != DPC_OK)
    {
        return status;
    }
    if (!dpc_isfinite_f64(duty) || !dpc_isfinite_f64(current) || !dpc_isfinite_f64(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((duty < 0.0) || (duty > 1.0) || (dpc_abs_f64(current) > 1.0e6) || (guard < 0.0) || (guard >= 0.5))
    {
        return DPC_ERR_RANGE;
    }
    *out = dpc_deadtime_comp_run_f64(comp, duty, current, guard);
    return DPC_OK;
}

dpc_status_t dpc_deadtime_comp_run3_f64(const dpc_deadtime_comp_f64_t *comp, const dpc_abc_f64_t *duty,
                                        const dpc_abc_f64_t *current, dpc_f64_t guard, dpc_abc_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    out->a = 0.5;
    out->b = 0.5;
    out->c = 0.5;
    if ((duty == NULL) || (current == NULL))
    {
        return DPC_ERR_PARAM;
    }
    dpc_f64_t    da = 0.5;
    dpc_f64_t    db = 0.5;
    dpc_f64_t    dc = 0.5;
    dpc_status_t s  = dpc_deadtime_comp_run_checked_f64(comp, duty->a, current->a, guard, &da);
    if (s != DPC_OK)
    {
        return s;
    }
    s = dpc_deadtime_comp_run_checked_f64(comp, duty->b, current->b, guard, &db);
    if (s != DPC_OK)
    {
        return s;
    }
    s = dpc_deadtime_comp_run_checked_f64(comp, duty->c, current->c, guard, &dc);
    if (s != DPC_OK)
    {
        return s;
    }
    out->a = da;
    out->b = db;
    out->c = dc;
    return DPC_OK;
}
