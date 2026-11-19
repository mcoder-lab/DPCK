/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_poly_f32.c
 *  @brief 有界多项式三角函数后端，开方使用目标的标准 sqrtf。
 */
#include "L0/core/dpc_math_backend.h"
#include <math.h>

dpc_f32_t dpc_port_sin_f32(dpc_f32_t angle)
{
    /* 接口把输入限制在 [-π, π]。先反射至 [-π/2, π/2]，
     * 再用 11 阶 Taylor 多项式。该区间的截断误差不超过 (π/2)^13 / 13!。
     */
    const dpc_f32_t pi      = 3.1415926535897932f;
    const dpc_f32_t half_pi = 1.5707963267948966f;
    dpc_f32_t       x       = angle;
    if (angle > half_pi)
    {
        x = pi - angle;
    }
    else if (angle < -half_pi)
    {
        x = -pi - angle;
    }
    else
    {
        /* 输入已经在展开区间内。 */
    }

    const dpc_f32_t square = x * x;
    const dpc_f32_t p11    = -1.0f / 39916800.0f;
    const dpc_f32_t p9     = 1.0f / 362880.0f;
    const dpc_f32_t p7     = -1.0f / 5040.0f;
    const dpc_f32_t p5     = 1.0f / 120.0f;
    const dpc_f32_t p3     = -1.0f / 6.0f;
    const dpc_f32_t p      = (((p11 * square + p9) * square + p7) * square + p5) * square + p3;
    return x + x * square * p;
}

dpc_f32_t dpc_port_sqrt_f32(dpc_f32_t value)
{
    return sqrtf(value);
}
