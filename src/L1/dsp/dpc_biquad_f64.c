/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_biquad_f32.c。 */
/** @file dpc_biquad_f64.c
 *  @brief 二阶节初始化与稳定性检查。
 */
#include "L1/dsp/dpc_biquad_f64.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_const_f64.h"
#include "L1/math/dpc_trig_f64.h"
#include <stddef.h>

dpc_status_t dpc_biquad_init_f64(dpc_biquad_f64_t *filter, const dpc_biquad_cfg_f64_t *cfg)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_biquad_f64_t empty = {{0.0, 0.0, 0.0, 0.0, 0.0}, 0.0, 0.0};
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->a1) || !dpc_isfinite_f64(cfg->a2) || !dpc_isfinite_f64(cfg->b0) ||
        !dpc_isfinite_f64(cfg->b1) || !dpc_isfinite_f64(cfg->b2))
    {
        *filter = empty;
        return DPC_ERR_PARAM;
    }
    /* 二阶 Jury 判据：|a2| < 1，且 1 + a2 > |a1|。 */
    const dpc_f64_t a1_abs = (cfg->a1 < 0.0) ? -cfg->a1 : cfg->a1;
    if ((cfg->a2 <= -1.0) || (cfg->a2 >= 1.0) || (a1_abs >= 1.0 + cfg->a2))
    {
        *filter = empty;
        return DPC_ERR_RANGE;
    }
    filter->cfg = *cfg;
    filter->z1  = 0.0;
    filter->z2  = 0.0;
    return DPC_OK;
}
/** @brief 更换 DF2T 系数时，重新初始化避免不连续状态误用。 */
dpc_status_t dpc_biquad_set_cfg_f64(dpc_biquad_f64_t *filter, const dpc_biquad_cfg_f64_t *cfg)
{
    return dpc_biquad_init_f64(filter, cfg);
}

dpc_status_t dpc_biquad_update_cfg_f64(dpc_biquad_f64_t *filter, const dpc_biquad_cfg_f64_t *cfg)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_biquad_f64_t checked;
    const dpc_status_t status = dpc_biquad_init_f64(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    filter->cfg = checked.cfg;
    return DPC_OK;
}

dpc_status_t dpc_biquad_design_lowpass_f64(dpc_biquad_cfg_f64_t *cfg, dpc_f64_t cutoff,
                                            dpc_f64_t ts, dpc_f64_t q)
{
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_biquad_cfg_f64_t empty = {0};
    *cfg = empty;
    if ((dpc_isfinite_f64(cutoff) == 0u) ||
        (dpc_isfinite_f64(ts) == 0u) || (dpc_isfinite_f64(q) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cutoff <= 0.0) || (ts < 1.0e-7) || (ts > 1.0e2) ||
        (q < 0.3) || (q > 10.0) || (cutoff > 1.0e6) ||
        (cutoff * ts >= 0.5) || (cutoff * ts < 1.0e-6))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t omega = DPC_TWO_PI_F64 * cutoff * ts;
    dpc_sincos_f64_t sc;
    dpc_trig_sincos_f64(omega, &sc);
    const dpc_f64_t alpha = sc.sin / (2.0 * q);
    const dpc_f64_t inv_a0 = 1.0 / (1.0 + alpha);
    const dpc_f64_t base = (1.0 - sc.cos) * 0.5;
    dpc_biquad_cfg_f64_t designed;
    designed.b0 = base * inv_a0;
    designed.b1 = (1.0 - sc.cos) * inv_a0;
    designed.b2 = designed.b0;
    designed.a1 = -2.0 * sc.cos * inv_a0;
    designed.a2 = (1.0 - alpha) * inv_a0;
    dpc_biquad_f64_t verification;
    const dpc_status_t status = dpc_biquad_init_f64(&verification, &designed);
    if (status != DPC_OK)
    {
        return status;
    }
    *cfg = designed;
    return DPC_OK;
}

dpc_status_t dpc_biquad_df1_init_f64(dpc_biquad_df1_f64_t *filter,
                                      const dpc_biquad_cfg_f64_t *cfg)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_biquad_df1_f64_t empty = {0};
    *filter = empty;
    dpc_biquad_f64_t verification;
    const dpc_status_t status = dpc_biquad_init_f64(&verification, cfg);
    if (status == DPC_OK)
    {
        filter->cfg = *cfg;
    }
    return status;
}

dpc_f64_t dpc_biquad_df1_run_f64(dpc_biquad_df1_f64_t *filter, dpc_f64_t input)
{
    const dpc_f64_t output = filter->cfg.b0 * input +
                             filter->cfg.b1 * filter->x1 + filter->cfg.b2 * filter->x2 -
                             filter->cfg.a1 * filter->y1 - filter->cfg.a2 * filter->y2;
    filter->x2 = filter->x1;
    filter->x1 = input;
    filter->y2 = filter->y1;
    filter->y1 = dpc_flush_tiny_f64(output);
    return filter->y1;
}

dpc_status_t dpc_biquad_cascade_init_f64(dpc_biquad_cascade_f64_t *cascade,
                                          const dpc_biquad_cfg_f64_t *cfg, uint16_t count)
{
    if (cascade == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_biquad_cascade_f64_t empty = {0};
    *cascade = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((count == 0u) || (count > DPC_BIQUAD_MAX_STAGES))
    {
        return DPC_ERR_RANGE;
    }
    dpc_biquad_cascade_f64_t temporary = {0};
    for (uint16_t i = 0u; i < count; ++i)
    {
        const dpc_status_t status = dpc_biquad_init_f64(&temporary.stages[i], &cfg[i]);
        if (status != DPC_OK)
        {
            return status;
        }
    }
    temporary.count = count;
    *cascade = temporary;
    return DPC_OK;
}

dpc_f64_t dpc_biquad_cascade_run_f64(dpc_biquad_cascade_f64_t *cascade, dpc_f64_t input)
{
    for (uint16_t i = 0u; i < cascade->count; ++i)
    {
        input = dpc_biquad_run_f64(&cascade->stages[i], input);
    }
    return input;
}
