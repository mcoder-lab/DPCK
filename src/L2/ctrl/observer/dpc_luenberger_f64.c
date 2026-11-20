/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_luenberger_f32.c。 */
/** @file dpc_luenberger_f64.c
 *  @brief 显式展开二维观测矩阵，不引入动态矩阵存储。
 */
#include "L2/ctrl/observer/dpc_luenberger_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_luenberger_init_f64(dpc_luenberger_f64_t *obs,
                                      const dpc_luenberger_cfg_f64_t *cfg)
{
    if (obs == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_luenberger_f64_t empty = {0};
    *obs = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f64_t entries[10] = {cfg->a11,cfg->a12,cfg->a21,cfg->a22,
                                   cfg->b1,cfg->b2,cfg->c1,cfg->c2,cfg->l1,cfg->l2};
    for (uint16_t i = 0u; i < 10u; ++i)
    {
        if (dpc_isfinite_f64(entries[i]) == 0u)
        {
            return DPC_ERR_PARAM;
        }
        if ((entries[i] < -10.0) || (entries[i] > 10.0))
        {
            return DPC_ERR_RANGE;
        }
    }
    obs->cfg = *cfg;
    obs->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_luenberger_run_f64(dpc_luenberger_f64_t *obs,
                                     dpc_f64_t applied, dpc_f64_t measured)
{
    if ((obs == NULL) || (obs->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(applied) == 0u) || (dpc_isfinite_f64(measured) == 0u) ||
        (applied < -1.0e4) || (applied > 1.0e4) ||
        (measured < -1.0e4) || (measured > 1.0e4))
    {
        dpc_luenberger_reset_f64(obs);
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t residual = measured - obs->cfg.c1*obs->x1 - obs->cfg.c2*obs->x2;
    const dpc_f64_t next1 = obs->cfg.a11*obs->x1+obs->cfg.a12*obs->x2 +
                            obs->cfg.b1*applied + obs->cfg.l1*residual;
    const dpc_f64_t next2 = obs->cfg.a21*obs->x1+obs->cfg.a22*obs->x2 +
                            obs->cfg.b2*applied + obs->cfg.l2*residual;
    if ((dpc_isfinite_f64(next1) == 0u) || (dpc_isfinite_f64(next2) == 0u) ||
        (next1 < -1.0e6) || (next1 > 1.0e6) ||
        (next2 < -1.0e6) || (next2 > 1.0e6))
    {
        dpc_luenberger_reset_f64(obs);
        return DPC_ERR_RANGE;
    }
    obs->x1 = next1;
    obs->x2 = next2;
    obs->valid = 1u;
    return DPC_OK;
}
void dpc_luenberger_reset_f64(dpc_luenberger_f64_t *obs)
{
    obs->x1 = 0.0;
    obs->x2 = 0.0;
    obs->valid = 0u;
}
