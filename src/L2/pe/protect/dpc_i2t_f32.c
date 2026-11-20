/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_i2t_f32.c
 *  @brief 带冷却的一阶平方过流软件判据。
 */
#include "L2/pe/protect/dpc_i2t_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_i2t_init_f32(dpc_i2t_f32_t *i2t, dpc_f32_t rated, dpc_f32_t ts,
                               dpc_f32_t budget, dpc_f32_t retention)
{
    if (i2t == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_i2t_f32_t empty = {0};
    *i2t = empty;
    if ((dpc_isfinite_f32(rated) == 0u) || (dpc_isfinite_f32(ts) == 0u) ||
        (dpc_isfinite_f32(budget) == 0u) || (dpc_isfinite_f32(retention) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((rated < 0.01f) || (rated > 1000.0f) || (ts < 1.0e-6f) || (ts > 0.1f) ||
        (budget < 0.001f) || (budget > 1.0e9f) ||
        (retention < 0.0f) || (retention > 1.0f))
    {
        return DPC_ERR_RANGE;
    }
    i2t->limit_squared = rated * rated;
    i2t->ts = ts;
    i2t->budget = budget;
    i2t->retention = retention;
    return DPC_OK;
}

uint16_t dpc_i2t_run_f32(dpc_i2t_f32_t *i2t, dpc_f32_t current)
{
    if (i2t->tripped != 0u)
    {
        return 1u;
    }
    if ((dpc_isfinite_f32(current) == 0u) || (current < -1000.0f) || (current > 1000.0f))
    {
        i2t->tripped = 1u;
        return 1u;
    }
    const dpc_f32_t excess = current * current - i2t->limit_squared;
    const dpc_f32_t added = (excess > 0.0f) ? excess * i2t->ts : 0.0f;
    i2t->heat = i2t->retention * i2t->heat + added;
    if (i2t->heat >= i2t->budget)
    {
        i2t->heat = i2t->budget;
        i2t->tripped = 1u;
    }
    return i2t->tripped;
}

void dpc_i2t_reset_f32(dpc_i2t_f32_t *i2t)
{
    i2t->heat = 0.0f;
    i2t->tripped = 0u;
}
