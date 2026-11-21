/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_2p2z_f32.c。 */
/** @file dpc_2p2z_f64.c
 *  @brief 2P2Z 参数校验。
 */
#include "L2/ctrl/controller/dpc_2p2z_f64.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

static uint16_t dpc_priv_valid_coefficient_f64(dpc_f64_t value)
{
    return (uint16_t)(dpc_isfinite_f64(value) && (value >= -1.0e6) && (value <= 1.0e6));
}

dpc_status_t dpc_2p2z_init_f64(dpc_2p2z_f64_t *ctrl, const dpc_2p2z_cfg_f64_t *cfg)
{
    if (ctrl == NULL)
    {
        return DPC_ERR_PARAM;
    }

    const dpc_2p2z_f64_t empty = {0};
    *ctrl                      = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->out_min) || !dpc_isfinite_f64(cfg->out_max))
    {
        return DPC_ERR_PARAM;
    }
    if (cfg->out_min >= cfg->out_max)
    {
        return DPC_ERR_RANGE;
    }
    for (uint32_t index = 0u; index < 2u; ++index)
    {
        if (!dpc_priv_valid_coefficient_f64(cfg->a[index]) || !dpc_priv_valid_coefficient_f64(cfg->b[index]))
        {
            return DPC_ERR_RANGE;
        }
    }
    if (!dpc_priv_valid_coefficient_f64(cfg->b[2]))
    {
        return DPC_ERR_RANGE;
    }
    ctrl->cfg = *cfg;
    return DPC_OK;
}
void dpc_2p2z_track_f64(dpc_2p2z_f64_t *ctrl, dpc_f64_t error, dpc_f64_t applied)
{
    const dpc_f64_t limited = dpc_clamp_f64(applied, ctrl->cfg.out_min, ctrl->cfg.out_max);
    ctrl->state[0] = limited - ctrl->cfg.b[0] * error;
    for (uint16_t index = 1u; index < 2u; ++index)
    {
        ctrl->state[index] = 0.0;
    }
}

dpc_status_t dpc_2p2z_set_cfg_f64(dpc_2p2z_f64_t *ctrl, const dpc_2p2z_cfg_f64_t *cfg)
{
    return dpc_2p2z_init_f64(ctrl, cfg);
}

dpc_status_t dpc_2p2z_update_cfg_f64(dpc_2p2z_f64_t *ctrl, const dpc_2p2z_cfg_f64_t *cfg)
{
    if (ctrl == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_2p2z_f64_t checked;
    const dpc_status_t status = dpc_2p2z_init_f64(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    ctrl->cfg = checked.cfg;
    return DPC_OK;
}
