/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_ato_f32.c
 *  @brief 角度跟踪观测器参数检查。
 */
#include "L2/ctrl/observer/dpc_ato_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_ato_init_f32(dpc_ato_f32_t *ato, const dpc_ato_cfg_f32_t *cfg)
{
    if (ato == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_ato_f32_t empty = {0};
    *ato                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->kp) || !dpc_isfinite_f32(cfg->ki) ||
        !dpc_isfinite_f32(cfg->speed_limit))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->kp < 0.0f) || (cfg->kp > 1.0e5f) || (cfg->ki < 0.0f) ||
        (cfg->ki > 1.0e6f) || (cfg->speed_limit <= 0.0f) || (cfg->speed_limit > 1000.0f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_pi_cfg_f32_t pi     = {cfg->kp, cfg->ki, cfg->ts, -cfg->speed_limit, cfg->speed_limit};
    const dpc_status_t     status = dpc_pi_init_f32(&ato->loop, &pi);
    if (status == DPC_OK)
    {
        ato->ts = cfg->ts;
    }
    return status;
}
