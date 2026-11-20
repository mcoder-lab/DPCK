/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fastmath_f32.c
 *  @brief 二维模长的安全缩放实现。
 */
#include "L1/math/dpc_fastmath_f32.h"
#include "L0/core/dpc_finite.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_fastmath_hypot_f32(dpc_f32_t x, dpc_f32_t y, dpc_f32_t *magnitude)
{
    if (magnitude == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *magnitude = 0.0f;
    if ((dpc_isfinite_f32(x) == 0u) || (dpc_isfinite_f32(y) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t ax = (x < 0.0f) ? -x : x;
    const dpc_f32_t ay = (y < 0.0f) ? -y : y;
    const dpc_f32_t hi = (ax > ay) ? ax : ay;
    const dpc_f32_t lo = (ax > ay) ? ay : ax;
    if (hi <= 0.0f)
    {
        return DPC_OK;
    }
    const dpc_f32_t ratio = lo / hi;
    /* sqrt(1 + ratio^2) <= sqrt(2)，先检查最终乘法避免 FP trap。 */
    const dpc_f32_t factor = dpc_fastmath_sqrt_f32(1.0f + ratio * ratio);
    if (hi > FLT_MAX / factor)
    {
        return DPC_ERR_NUMERIC;
    }
    const dpc_f32_t value = hi * factor;
    if (dpc_isfinite_f32(value) == 0u)
    {
        return DPC_ERR_NUMERIC;
    }
    *magnitude = value;
    return DPC_OK;
}
