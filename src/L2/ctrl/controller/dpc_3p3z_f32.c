/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_3p3z_f32.c
 *  @brief 3P3Z 参数校验。
 */
#include "L2/ctrl/controller/dpc_3p3z_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static uint16_t dpc_priv_valid_coefficient_f32(dpc_f32_t value)
{
    return (uint16_t)(dpc_isfinite_f32(value) && (value >= -1.0e6f) && (value <= 1.0e6f));
}

dpc_status_t dpc_3p3z_init_f32(dpc_3p3z_f32_t *ctrl, const dpc_3p3z_cfg_f32_t *cfg)
{
    if (ctrl == NULL)
    {
        return DPC_ERR_PARAM;
    }

    const dpc_3p3z_f32_t empty = {0};
    *ctrl                      = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->out_min) || !dpc_isfinite_f32(cfg->out_max))
    {
        return DPC_ERR_PARAM;
    }
    if (cfg->out_min >= cfg->out_max)
    {
        return DPC_ERR_RANGE;
    }
    for (uint32_t index = 0u; index < 3u; ++index)
    {
        if (!dpc_priv_valid_coefficient_f32(cfg->a[index]) ||
            !dpc_priv_valid_coefficient_f32(cfg->b[index]))
        {
            return DPC_ERR_RANGE;
        }
    }
    if (!dpc_priv_valid_coefficient_f32(cfg->b[3]))
    {
        return DPC_ERR_RANGE;
    }
    ctrl->cfg = *cfg;
    return DPC_OK;
}
