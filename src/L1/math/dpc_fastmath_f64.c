/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_fastmath_f32.c。 */
/** @file dpc_fastmath_f64.c
 *  @brief 二维模长的安全缩放实现。
 */
#include "L1/math/dpc_fastmath_f64.h"
#include "L0/core/dpc_finite.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_fastmath_hypot_f64(dpc_f64_t x, dpc_f64_t y, dpc_f64_t *magnitude)
{
    if (magnitude == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *magnitude = 0.0;
    if ((dpc_isfinite_f64(x) == 0u) || (dpc_isfinite_f64(y) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f64_t ax = (x < 0.0) ? -x : x;
    const dpc_f64_t ay = (y < 0.0) ? -y : y;
    const dpc_f64_t hi = (ax > ay) ? ax : ay;
    const dpc_f64_t lo = (ax > ay) ? ay : ax;
    if (hi <= 0.0)
    {
        return DPC_OK;
    }
    const dpc_f64_t ratio = lo / hi;
    /* sqrt(1 + ratio^2) <= sqrt(2)，先检查最终乘法避免 FP trap。 */
    const dpc_f64_t factor = dpc_fastmath_sqrt_f64(1.0 + ratio * ratio);
    if (hi > DBL_MAX / factor)
    {
        return DPC_ERR_NUMERIC;
    }
    const dpc_f64_t value = hi * factor;
    if (dpc_isfinite_f64(value) == 0u)
    {
        return DPC_ERR_NUMERIC;
    }
    *magnitude = value;
    return DPC_OK;
}
