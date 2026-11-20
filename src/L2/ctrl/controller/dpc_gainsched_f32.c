/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_gainsched_f32.c
 *  @brief 限幅归一化的两节点增益插值。
 */
#include "L2/ctrl/controller/dpc_gainsched_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_gainsched_init_f32(dpc_gainsched_f32_t *sched,
                                    const dpc_gainsched_cfg_f32_t *cfg)
{
    if (sched == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_gainsched_f32_t empty = {0};
    *sched = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->low) == 0u) ||
        (dpc_isfinite_f32(cfg->high) == 0u) ||
        (dpc_isfinite_f32(cfg->kp_low) == 0u) || (dpc_isfinite_f32(cfg->kp_high) == 0u) ||
        (dpc_isfinite_f32(cfg->ki_low) == 0u) || (dpc_isfinite_f32(cfg->ki_high) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->low < -1.0e6f) || (cfg->high > 1.0e6f) ||
        ((cfg->high - cfg->low) < 1.0e-5f) ||
        (cfg->kp_low < 0.0f) || (cfg->kp_low > 1000.0f) ||
        (cfg->kp_high < 0.0f) || (cfg->kp_high > 1000.0f) ||
        (cfg->ki_low < 0.0f) || (cfg->ki_low > 1000.0f) ||
        (cfg->ki_high < 0.0f) || (cfg->ki_high > 1000.0f))
    {
        return DPC_ERR_RANGE;
    }
    sched->cfg = *cfg;
    sched->inv_span = 1.0f / (cfg->high - cfg->low);
    return DPC_OK;
}

void dpc_gainsched_run_f32(const dpc_gainsched_f32_t *sched, dpc_f32_t metric,
                           dpc_f32_t *kp, dpc_f32_t *ki)
{
    dpc_f32_t weight = (metric - sched->cfg.low) * sched->inv_span;
    if (weight < 0.0f)
    {
        weight = 0.0f;
    }
    if (weight > 1.0f)
    {
        weight = 1.0f;
    }
    *kp = sched->cfg.kp_low + weight * (sched->cfg.kp_high - sched->cfg.kp_low);
    *ki = sched->cfg.ki_low + weight * (sched->cfg.ki_high - sched->cfg.ki_low);
}
