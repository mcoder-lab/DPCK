/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_interp2d_f32.c。 */
/** @file dpc_interp2d_f64.c
 *  @brief 二维表系数预计算、端点处理和双线性插值。
 */
#include "L1/math/dpc_interp2d_f64.h"
#include "L0/core/dpc_finite.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_interp2d_init_f64(dpc_interp2d_f64_t *table, const dpc_f64_t *values,
                                    uint16_t nx, uint16_t ny, dpc_f64_t x0,
                                    dpc_f64_t dx, dpc_f64_t y0, dpc_f64_t dy)
{
    if (table == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_interp2d_f64_t empty = {0};
    *table = empty;
    if ((values == NULL) || (dpc_isfinite_f64(x0) == 0u) || (dpc_isfinite_f64(y0) == 0u) ||
        (dpc_isfinite_f64(dx) == 0u) || (dpc_isfinite_f64(dy) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((nx < 2u) || (ny < 2u) || (nx > 64u) || (ny > 64u) ||
        (dx < DBL_MIN) || (dy < DBL_MIN) ||
        (x0 < -0.25 * DBL_MAX) || (x0 > 0.25 * DBL_MAX) ||
        (y0 < -0.25 * DBL_MAX) || (y0 > 0.25 * DBL_MAX))
    {
        return DPC_ERR_RANGE;
    }
    if ((dx > 0.25 * DBL_MAX / (dpc_f64_t)(nx - 1u)) ||
        (dy > 0.25 * DBL_MAX / (dpc_f64_t)(ny - 1u)))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t xmax = x0 + (dpc_f64_t)(nx - 1u) * dx;
    const dpc_f64_t ymax = y0 + (dpc_f64_t)(ny - 1u) * dy;
    if ((xmax <= x0) || (ymax <= y0))
    {
        return DPC_ERR_RANGE;
    }
    for (uint32_t index = 0u; index < (uint32_t)nx * (uint32_t)ny; ++index)
    {
        if ((dpc_isfinite_f64(values[index]) == 0u) ||
            (values[index] < -0.5 * DBL_MAX) || (values[index] > 0.5 * DBL_MAX))
        {
            return DPC_ERR_RANGE;
        }
    }
    table->values = values;
    table->nx = nx;
    table->ny = ny;
    table->x0 = x0;
    table->y0 = y0;
    table->xmax = xmax;
    table->ymax = ymax;
    table->inv_dx = 1.0 / dx;
    table->inv_dy = 1.0 / dy;
    return DPC_OK;
}

static uint32_t dpc_interp2d_axis_f64(dpc_f64_t value, dpc_f64_t first,
                                      dpc_f64_t last, dpc_f64_t inv,
                                      uint16_t count, dpc_f64_t *fraction)
{
    if ((dpc_isfinite_f64(value) == 0u) || (value <= first))
    {
        *fraction = 0.0;
        return 0u;
    }
    if (value >= last)
    {
        *fraction = 0.0;
        return (uint32_t)count - 1u;
    }
    const dpc_f64_t position = (value - first) * inv;
    const uint32_t index = (uint32_t)position;
    if (index >= (uint32_t)count - 1u)
    {
        *fraction = 0.0;
        return (uint32_t)count - 1u;
    }
    *fraction = position - (dpc_f64_t)index;
    return index;
}

dpc_f64_t dpc_interp2d_run_f64(const dpc_interp2d_f64_t *table, dpc_f64_t x, dpc_f64_t y)
{
    dpc_f64_t fx;
    dpc_f64_t fy;
    const uint32_t ix = dpc_interp2d_axis_f64(x, table->x0, table->xmax, table->inv_dx, table->nx, &fx);
    const uint32_t iy = dpc_interp2d_axis_f64(y, table->y0, table->ymax, table->inv_dy, table->ny, &fy);
    const uint32_t start = iy * (uint32_t)table->nx + ix;
    /* 边界直接读取末行或末列，避免 a + (b - a) 的舍入抵消和越界读取。 */
    const dpc_f64_t a0 = table->values[start];
    const dpc_f64_t a = (fx > 0.0) ? a0 + fx * (table->values[start + 1u] - a0) : a0;
    if (fy <= 0.0)
    {
        return a;
    }
    const uint32_t next = start + (uint32_t)table->nx;
    const dpc_f64_t b0 = table->values[next];
    const dpc_f64_t b = (fx > 0.0) ? b0 + fx * (table->values[next + 1u] - b0) : b0;
    return a + fy * (b - a);
}
