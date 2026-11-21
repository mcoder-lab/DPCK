/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_biquad_f32.c
 *  @brief 二阶节初始化与稳定性检查。
 */
#include "L1/dsp/dpc_biquad_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_const_f32.h"
#include "L1/math/dpc_trig_f32.h"
#include <stddef.h>

dpc_status_t dpc_biquad_init_f32(dpc_biquad_f32_t *filter, const dpc_biquad_cfg_f32_t *cfg)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_biquad_f32_t empty = {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f};
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->a1) || !dpc_isfinite_f32(cfg->a2) || !dpc_isfinite_f32(cfg->b0) ||
        !dpc_isfinite_f32(cfg->b1) || !dpc_isfinite_f32(cfg->b2))
    {
        *filter = empty;
        return DPC_ERR_PARAM;
    }
    /* 二阶 Jury 判据：|a2| < 1，且 1 + a2 > |a1|。 */
    const dpc_f32_t a1_abs = (cfg->a1 < 0.0f) ? -cfg->a1 : cfg->a1;
    if ((cfg->a2 <= -1.0f) || (cfg->a2 >= 1.0f) || (a1_abs >= 1.0f + cfg->a2))
    {
        *filter = empty;
        return DPC_ERR_RANGE;
    }
    filter->cfg = *cfg;
    filter->z1  = 0.0f;
    filter->z2  = 0.0f;
    return DPC_OK;
}
/** @brief 更换 DF2T 系数时，重新初始化避免不连续状态误用。 */
dpc_status_t dpc_biquad_set_cfg_f32(dpc_biquad_f32_t *filter, const dpc_biquad_cfg_f32_t *cfg)
{
    return dpc_biquad_init_f32(filter, cfg);
}

dpc_status_t dpc_biquad_update_cfg_f32(dpc_biquad_f32_t *filter, const dpc_biquad_cfg_f32_t *cfg)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_biquad_f32_t checked;
    const dpc_status_t status = dpc_biquad_init_f32(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    filter->cfg = checked.cfg;
    return DPC_OK;
}

dpc_status_t dpc_biquad_design_lowpass_f32(dpc_biquad_cfg_f32_t *cfg, dpc_f32_t cutoff,
                                            dpc_f32_t ts, dpc_f32_t q)
{
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_biquad_cfg_f32_t empty = {0};
    *cfg = empty;
    if ((dpc_isfinite_f32(cutoff) == 0u) ||
        (dpc_isfinite_f32(ts) == 0u) || (dpc_isfinite_f32(q) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cutoff <= 0.0f) || (ts < 1.0e-7f) || (ts > 1.0e2f) ||
        (q < 0.3f) || (q > 10.0f) || (cutoff > 1.0e6f) ||
        (cutoff * ts >= 0.5f) || (cutoff * ts < 1.0e-6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t omega = DPC_TWO_PI_F32 * cutoff * ts;
    dpc_sincos_f32_t sc;
    dpc_trig_sincos_f32(omega, &sc);
    const dpc_f32_t alpha = sc.sin / (2.0f * q);
    const dpc_f32_t inv_a0 = 1.0f / (1.0f + alpha);
    const dpc_f32_t base = (1.0f - sc.cos) * 0.5f;
    dpc_biquad_cfg_f32_t designed;
    designed.b0 = base * inv_a0;
    designed.b1 = (1.0f - sc.cos) * inv_a0;
    designed.b2 = designed.b0;
    designed.a1 = -2.0f * sc.cos * inv_a0;
    designed.a2 = (1.0f - alpha) * inv_a0;
    dpc_biquad_f32_t verification;
    const dpc_status_t status = dpc_biquad_init_f32(&verification, &designed);
    if (status != DPC_OK)
    {
        return status;
    }
    *cfg = designed;
    return DPC_OK;
}

dpc_status_t dpc_biquad_df1_init_f32(dpc_biquad_df1_f32_t *filter,
                                      const dpc_biquad_cfg_f32_t *cfg)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_biquad_df1_f32_t empty = {0};
    *filter = empty;
    dpc_biquad_f32_t verification;
    const dpc_status_t status = dpc_biquad_init_f32(&verification, cfg);
    if (status == DPC_OK)
    {
        filter->cfg = *cfg;
    }
    return status;
}

dpc_f32_t dpc_biquad_df1_run_f32(dpc_biquad_df1_f32_t *filter, dpc_f32_t input)
{
    const dpc_f32_t output = filter->cfg.b0 * input +
                             filter->cfg.b1 * filter->x1 + filter->cfg.b2 * filter->x2 -
                             filter->cfg.a1 * filter->y1 - filter->cfg.a2 * filter->y2;
    filter->x2 = filter->x1;
    filter->x1 = input;
    filter->y2 = filter->y1;
    filter->y1 = dpc_flush_tiny_f32(output);
    return filter->y1;
}

dpc_status_t dpc_biquad_cascade_init_f32(dpc_biquad_cascade_f32_t *cascade,
                                          const dpc_biquad_cfg_f32_t *cfg, uint16_t count)
{
    if (cascade == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_biquad_cascade_f32_t empty = {0};
    *cascade = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((count == 0u) || (count > DPC_BIQUAD_MAX_STAGES))
    {
        return DPC_ERR_RANGE;
    }
    dpc_biquad_cascade_f32_t temporary = {0};
    for (uint16_t i = 0u; i < count; ++i)
    {
        const dpc_status_t status = dpc_biquad_init_f32(&temporary.stages[i], &cfg[i]);
        if (status != DPC_OK)
        {
            return status;
        }
    }
    temporary.count = count;
    *cascade = temporary;
    return DPC_OK;
}

dpc_f32_t dpc_biquad_cascade_run_f32(dpc_biquad_cascade_f32_t *cascade, dpc_f32_t input)
{
    for (uint16_t i = 0u; i < cascade->count; ++i)
    {
        input = dpc_biquad_run_f32(&cascade->stages[i], input);
    }
    return input;
}
