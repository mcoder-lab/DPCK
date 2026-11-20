/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_minpulse_f32.c
 *  @brief 最小脉宽限制与窄脉冲消除实现。
 */
#include "L2/pe/modulation/dpc_minpulse_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static dpc_f32_t dpc_minpulse_apply(const dpc_minpulse_f32_t *mp, dpc_f32_t duty)
{
    if (mp->mode == DPC_MINPULSE_CLAMP)
    {
        return dpc_clamp_f32(duty, mp->min_duty, mp->max_duty);
    }
    if (duty < mp->min_duty)
    {
        return (duty < mp->half_min) ? 0.0f : mp->min_duty;
    }
    if (duty > mp->max_duty)
    {
        return (duty > (1.0f - mp->half_min)) ? 1.0f : mp->max_duty;
    }
    return duty;
}

dpc_status_t dpc_minpulse_init_f32(dpc_minpulse_f32_t *mp, const dpc_minpulse_cfg_f32_t *cfg)
{
    if (mp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_minpulse_f32_t empty = {0};
    *mp                                   = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->min_duty))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->min_duty < 0.0f) || (cfg->min_duty > 0.25f) || (cfg->mode > DPC_MINPULSE_SNAP))
    {
        return DPC_ERR_RANGE;
    }
    mp->min_duty = cfg->min_duty;
    mp->max_duty = 1.0f - cfg->min_duty;
    mp->half_min = 0.5f * cfg->min_duty;
    mp->mode     = cfg->mode;
    mp->ready    = 1u;
    return DPC_OK;
}

dpc_status_t dpc_minpulse_run_f32(const dpc_minpulse_f32_t *mp, dpc_f32_t duty, dpc_f32_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *out = 0.0f;
    if (mp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (mp->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f32(duty))
    {
        return DPC_ERR_PARAM;
    }
    if ((duty < 0.0f) || (duty > 1.0f))
    {
        return DPC_ERR_RANGE;
    }
    *out = dpc_minpulse_apply(mp, duty);
    return DPC_OK;
}

dpc_status_t dpc_minpulse_run3_f32(const dpc_minpulse_f32_t *mp, const dpc_abc_f32_t *duty, dpc_abc_f32_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    out->a = 0.0f;
    out->b = 0.0f;
    out->c = 0.0f;
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_f32_t    da = 0.0f;
    dpc_f32_t    db = 0.0f;
    dpc_f32_t    dc = 0.0f;
    dpc_status_t s  = dpc_minpulse_run_f32(mp, duty->a, &da);
    if (s != DPC_OK)
    {
        return s;
    }
    s = dpc_minpulse_run_f32(mp, duty->b, &db);
    if (s != DPC_OK)
    {
        return s;
    }
    s = dpc_minpulse_run_f32(mp, duty->c, &dc);
    if (s != DPC_OK)
    {
        return s;
    }
    out->a = da;
    out->b = db;
    out->c = dc;
    return DPC_OK;
}
