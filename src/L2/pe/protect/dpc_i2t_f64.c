/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_i2t_f32.c。 */
/** @file dpc_i2t_f64.c
 *  @brief 带冷却的一阶平方过流软件判据。
 */
#include "L2/pe/protect/dpc_i2t_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_i2t_init_f64(dpc_i2t_f64_t *i2t, dpc_f64_t rated, dpc_f64_t ts,
                               dpc_f64_t budget, dpc_f64_t retention)
{
    if (i2t == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_i2t_f64_t empty = {0};
    *i2t = empty;
    if ((dpc_isfinite_f64(rated) == 0u) || (dpc_isfinite_f64(ts) == 0u) ||
        (dpc_isfinite_f64(budget) == 0u) || (dpc_isfinite_f64(retention) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((rated < 0.01) || (rated > 1000.0) || (ts < 1.0e-6) || (ts > 0.1) ||
        (budget < 0.001) || (budget > 1.0e9) ||
        (retention < 0.0) || (retention > 1.0))
    {
        return DPC_ERR_RANGE;
    }
    i2t->limit_squared = rated * rated;
    i2t->ts = ts;
    i2t->budget = budget;
    i2t->retention = retention;
    return DPC_OK;
}

uint16_t dpc_i2t_run_f64(dpc_i2t_f64_t *i2t, dpc_f64_t current)
{
    if (i2t->tripped != 0u)
    {
        return 1u;
    }
    if ((dpc_isfinite_f64(current) == 0u) || (current < -1000.0) || (current > 1000.0))
    {
        i2t->tripped = 1u;
        return 1u;
    }
    const dpc_f64_t excess = current * current - i2t->limit_squared;
    const dpc_f64_t added = (excess > 0.0) ? excess * i2t->ts : 0.0;
    i2t->heat = i2t->retention * i2t->heat + added;
    if (i2t->heat >= i2t->budget)
    {
        i2t->heat = i2t->budget;
        i2t->tripped = 1u;
    }
    return i2t->tripped;
}

void dpc_i2t_reset_f64(dpc_i2t_f64_t *i2t)
{
    i2t->heat = 0.0;
    i2t->tripped = 0u;
}
