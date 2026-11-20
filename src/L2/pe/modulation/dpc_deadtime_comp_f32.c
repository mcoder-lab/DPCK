/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_deadtime_comp_f32.c
 *  @brief 带过零过渡区的桥臂死区补偿初始化与 CPU 校验接口。
 */
#include "L2/pe/modulation/dpc_deadtime_comp_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static dpc_status_t dpc_deadtime_comp_ready(const dpc_deadtime_comp_f32_t *comp)
{
    if (comp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_isfinite_f32(comp->amount) || !dpc_isfinite_f32(comp->inv_band) || (comp->amount < 0.0f) ||
        (comp->amount > 0.1f) || (comp->inv_band <= 0.0f))
    {
        return DPC_ERR_STATE;
    }
    return DPC_OK;
}

dpc_status_t dpc_deadtime_comp_init_f32(dpc_deadtime_comp_f32_t *comp, dpc_f32_t fraction, dpc_f32_t band)
{
    if (comp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    comp->amount   = 0.0f;
    comp->inv_band = 0.0f;
    if (!dpc_isfinite_f32(fraction) || !dpc_isfinite_f32(band))
    {
        return DPC_ERR_PARAM;
    }
    if ((fraction < 0.0f) || (fraction > 0.1f) || (band < 1.0e-6f) || (band > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    comp->amount   = fraction;
    comp->inv_band = 1.0f / band;
    return DPC_OK;
}

dpc_status_t dpc_deadtime_comp_run_checked_f32(const dpc_deadtime_comp_f32_t *comp, dpc_f32_t duty,
                                               dpc_f32_t current, dpc_f32_t guard, dpc_f32_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *out                      = 0.5f;
    const dpc_status_t status = dpc_deadtime_comp_ready(comp);
    if (status != DPC_OK)
    {
        return status;
    }
    if (!dpc_isfinite_f32(duty) || !dpc_isfinite_f32(current) || !dpc_isfinite_f32(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((duty < 0.0f) || (duty > 1.0f) || (dpc_abs_f32(current) > 1.0e6f) || (guard < 0.0f) || (guard >= 0.5f))
    {
        return DPC_ERR_RANGE;
    }
    *out = dpc_deadtime_comp_run_f32(comp, duty, current, guard);
    return DPC_OK;
}

dpc_status_t dpc_deadtime_comp_run3_f32(const dpc_deadtime_comp_f32_t *comp, const dpc_abc_f32_t *duty,
                                        const dpc_abc_f32_t *current, dpc_f32_t guard, dpc_abc_f32_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    out->a = 0.5f;
    out->b = 0.5f;
    out->c = 0.5f;
    if ((duty == NULL) || (current == NULL))
    {
        return DPC_ERR_PARAM;
    }
    dpc_f32_t    da = 0.5f;
    dpc_f32_t    db = 0.5f;
    dpc_f32_t    dc = 0.5f;
    dpc_status_t s  = dpc_deadtime_comp_run_checked_f32(comp, duty->a, current->a, guard, &da);
    if (s != DPC_OK)
    {
        return s;
    }
    s = dpc_deadtime_comp_run_checked_f32(comp, duty->b, current->b, guard, &db);
    if (s != DPC_OK)
    {
        return s;
    }
    s = dpc_deadtime_comp_run_checked_f32(comp, duty->c, current->c, guard, &dc);
    if (s != DPC_OK)
    {
        return s;
    }
    out->a = da;
    out->b = db;
    out->c = dc;
    return DPC_OK;
}
