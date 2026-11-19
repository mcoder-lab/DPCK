/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_biquad_f32.c
 *  @brief 二阶节初始化与稳定性检查。
 */
#include "L1/dsp/dpc_biquad_f32.h"
#include "L0/core/dpc_finite.h"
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
