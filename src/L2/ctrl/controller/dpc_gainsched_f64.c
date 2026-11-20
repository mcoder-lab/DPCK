/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_gainsched_f32.c。 */
/** @file dpc_gainsched_f64.c
 *  @brief 限幅归一化的两节点增益插值。
 */
#include "L2/ctrl/controller/dpc_gainsched_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_gainsched_init_f64(dpc_gainsched_f64_t *sched,
                                    const dpc_gainsched_cfg_f64_t *cfg)
{
    if (sched == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_gainsched_f64_t empty = {0};
    *sched = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->low) == 0u) ||
        (dpc_isfinite_f64(cfg->high) == 0u) ||
        (dpc_isfinite_f64(cfg->kp_low) == 0u) || (dpc_isfinite_f64(cfg->kp_high) == 0u) ||
        (dpc_isfinite_f64(cfg->ki_low) == 0u) || (dpc_isfinite_f64(cfg->ki_high) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->low < -1.0e6) || (cfg->high > 1.0e6) ||
        ((cfg->high - cfg->low) < 1.0e-5) ||
        (cfg->kp_low < 0.0) || (cfg->kp_low > 1000.0) ||
        (cfg->kp_high < 0.0) || (cfg->kp_high > 1000.0) ||
        (cfg->ki_low < 0.0) || (cfg->ki_low > 1000.0) ||
        (cfg->ki_high < 0.0) || (cfg->ki_high > 1000.0))
    {
        return DPC_ERR_RANGE;
    }
    sched->cfg = *cfg;
    sched->inv_span = 1.0 / (cfg->high - cfg->low);
    return DPC_OK;
}

void dpc_gainsched_run_f64(const dpc_gainsched_f64_t *sched, dpc_f64_t metric,
                           dpc_f64_t *kp, dpc_f64_t *ki)
{
    dpc_f64_t weight = (metric - sched->cfg.low) * sched->inv_span;
    if (weight < 0.0)
    {
        weight = 0.0;
    }
    if (weight > 1.0)
    {
        weight = 1.0;
    }
    *kp = sched->cfg.kp_low + weight * (sched->cfg.kp_high - sched->cfg.kp_low);
    *ki = sched->cfg.ki_low + weight * (sched->cfg.ki_high - sched->cfg.ki_low);
}
