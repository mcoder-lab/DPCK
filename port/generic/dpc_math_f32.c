/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_f32.c
 *  @brief 基于 C 数学库的通用运行后端。
 */
#include "L0/core/dpc_math_backend.h"
#include <math.h>

dpc_f32_t dpc_port_sin_f32(dpc_f32_t angle)
{
    return sinf(angle);
}

dpc_f32_t dpc_port_cos_f32(dpc_f32_t angle)
{
    return cosf(angle);
}

dpc_f32_t dpc_port_atan2_f32(dpc_f32_t y, dpc_f32_t x)
{
    return atan2f(y, x);
}

dpc_f32_t dpc_port_sqrt_f32(dpc_f32_t value)
{
    return sqrtf(value);
}
