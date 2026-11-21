/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_poly_f32.c
 *  @brief 有界多项式三角函数后端，开方使用目标的标准 sqrtf。
 */
#include "L0/core/dpc_math_backend.h"
#include <math.h>

dpc_f32_t dpc_port_sin_f32(dpc_f32_t angle)
{
    return dpc_port_sin_poly_f32(angle);
}

dpc_f32_t dpc_port_cos_f32(dpc_f32_t angle)
{
    return dpc_port_cos_poly_f32(angle);
}

dpc_f32_t dpc_port_atan2_f32(dpc_f32_t y, dpc_f32_t x)
{
    return atan2f(y, x);
}

dpc_f32_t dpc_port_sqrt_f32(dpc_f32_t value)
{
    return sqrtf(value);
}
