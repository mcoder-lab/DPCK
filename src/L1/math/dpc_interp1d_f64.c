/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_interp1d_f32.c。 */
/** @file dpc_interp1d_f64.c
 *  @brief 等距线性插值，索引转换前做端点保护。
 */
#include "L1/math/dpc_interp1d_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_interp1d_init_f64(dpc_interp1d_f64_t *table, const dpc_f64_t *values, uint32_t count, dpc_f64_t x0,
                                   dpc_f64_t step)
{
    if (table == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_interp1d_f64_t empty = {0};
    *table                         = empty;
    if ((values == NULL) || !dpc_isfinite_f64(x0) || !dpc_isfinite_f64(step))
    {
        return DPC_ERR_PARAM;
    }
    if ((count < 2u) || (count > 65536u) || (step < DBL_MIN) || (x0 < -0.25 * DBL_MAX) || (x0 > 0.25 * DBL_MAX))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t intervals = (dpc_f64_t)(count - 1u);
    if (step > 0.25 * DBL_MAX / intervals)
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t x_last = x0 + intervals * step;
    if (x_last <= x0)
    {
        return DPC_ERR_RANGE;
    }
    for (uint32_t index = 0u; index < count; ++index)
    {
        /* 相邻点相减后仍须可表示。 */
        if (!dpc_isfinite_f64(values[index]) || (values[index] > 0.5 * DBL_MAX) || (values[index] < -0.5 * DBL_MAX))
        {
            return DPC_ERR_RANGE;
        }
    }
    table->values   = values;
    table->count    = count;
    table->x0       = x0;
    table->x_last   = x_last;
    table->inv_step = 1.0 / step;
    return DPC_OK;
}

dpc_f64_t dpc_interp1d_run_f64(const dpc_interp1d_f64_t *table, dpc_f64_t x)
{
    if (!dpc_isfinite_f64(x) || (x <= table->x0))
    {
        return table->values[0];
    }
    const uint32_t last = table->count - 1u;
    if (x >= table->x_last)
    {
        return table->values[last];
    }
    /* 范围已在初始化和两端检查处限定；浮点舍入可能把索引推到末点。 */
    const dpc_f64_t position = (x - table->x0) * table->inv_step;
    if (position >= (dpc_f64_t)last)
    {
        return table->values[last];
    }
    const uint32_t  index    = (uint32_t)position;
    const dpc_f64_t fraction = position - (dpc_f64_t)index;
    const dpc_f64_t lower    = table->values[index];
    return lower + fraction * (table->values[index + 1u] - lower);
}
dpc_status_t dpc_interp1d_irregular_init_f64(dpc_interp1d_irregular_f64_t *table,
                                               const dpc_f64_t *x, const dpc_f64_t *values,
                                               dpc_f64_t *inv_dx, uint32_t count)
{
    if (table == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_interp1d_irregular_f64_t empty = {0};
    *table = empty;
    if ((x == NULL) || (values == NULL) || (inv_dx == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if ((count < 2u) || (count > 65536u))
    {
        return DPC_ERR_RANGE;
    }
    for (uint32_t index = 0u; index < count; ++index)
    {
        if ((dpc_isfinite_f64(x[index]) == 0u) ||
            (x[index] < -0.25 * DBL_MAX) || (x[index] > 0.25 * DBL_MAX) ||
            (dpc_isfinite_f64(values[index]) == 0u) ||
            (values[index] < -0.5 * DBL_MAX) || (values[index] > 0.5 * DBL_MAX))
        {
            return DPC_ERR_RANGE;
        }
        if (index > 0u)
        {
            const dpc_f64_t step = x[index] - x[index - 1u];
            if (step < DBL_MIN)
            {
                return DPC_ERR_RANGE;
            }
        }
    }
    /* 参数完全校验成功后才写调用者工作区，失败不会留下半初始化实例。 */
    for (uint32_t index = 1u; index < count; ++index)
    {
        inv_dx[index - 1u] = 1.0 / (x[index] - x[index - 1u]);
    }
    table->x = x;
    table->values = values;
    table->inv_dx = inv_dx;
    table->count = count;
    return DPC_OK;
}

static inline uint32_t dpc_interp1d_find_f64(const dpc_interp1d_irregular_f64_t *table, dpc_f64_t x, uint32_t last)
{
    uint32_t low = 0u;
    uint32_t high = last;
    while (high - low > 1u)
    {
        const uint32_t middle = low + (high - low) / 2u;
        if (x < table->x[middle])
        {
            high = middle;
        }
        else
        {
            low = middle;
        }
    }
    return low;
}

static inline dpc_f64_t dpc_interp1d_segment_f64(const dpc_interp1d_irregular_f64_t *table, dpc_f64_t x, uint32_t low)
{
    const uint32_t high = low + 1u;
    const dpc_f64_t inv = table->inv_dx[low];
    const dpc_f64_t fraction = (x - table->x[low]) * inv;
    const dpc_f64_t v0 = table->values[low];
    const dpc_f64_t v1 = table->values[high];
    const dpc_f64_t span = v1 - v0;
    if (fraction <= 0.5)
    {
        return v0 + fraction * span;
    }
    /* 直接测量到右端的距离，避免 1 - fraction 丢失有效位。 */
    const dpc_f64_t right = v1 - ((table->x[high] - x) * inv) * span;
    /* 两种求值路径的舍入方向可能不同，用左半段末值约束切换点的单调性。 */
    const dpc_f64_t middle = v0 + 0.5 * span;
    if (span > 0.0)
    {
        return (right < middle) ? middle : right;
    }
    return (right > middle) ? middle : right;
}

dpc_f64_t dpc_interp1d_irregular_run_f64(const dpc_interp1d_irregular_f64_t *table, dpc_f64_t x)
{
    if ((dpc_isfinite_f64(x) == 0u) || (x <= table->x[0]))
    {
        return table->values[0];
    }
    const uint32_t last = table->count - 1u;
    if (x >= table->x[last])
    {
        return table->values[last];
    }
    return dpc_interp1d_segment_f64(table, x, dpc_interp1d_find_f64(table, x, last));
}

dpc_f64_t dpc_interp1d_irregular_cached_f64(const dpc_interp1d_irregular_f64_t *table, dpc_f64_t x,
                                           uint32_t *segment)
{
    if (segment == NULL)
    {
        return dpc_interp1d_irregular_run_f64(table, x);
    }
    if (dpc_isfinite_f64(x) == 0u)
    {
        return table->values[0];
    }
    const uint32_t last = table->count - 1u;
    uint32_t low = *segment;
    /* 先验证缓存下标再读取坐标。内部节点归右段，与二分路径一致。 */
    if ((low >= last) || (x < table->x[low]) || (x >= table->x[low + 1u]))
    {
        if (x <= table->x[0])
        {
            return table->values[0];
        }
        if (x >= table->x[last])
        {
            return table->values[last];
        }
        /* 缓存有效时，已知查询点在区间外且在表内，沿移动方向只需再检查一个边界。 */
        if (low < last)
        {
            if (x < table->x[low])
            {
                low = (x >= table->x[low - 1u]) ? (low - 1u) : last;
            }
            else
            {
                low = (x < table->x[low + 2u]) ? (low + 1u) : last;
            }
        }
        if (low >= last)
        {
            low = dpc_interp1d_find_f64(table, x, last);
        }
        *segment = low;
    }
    return dpc_interp1d_segment_f64(table, x, low);
}
