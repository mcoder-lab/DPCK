/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_f64.c
 *  @brief 基于 C 数学库的双精度后端。
 */
#include "L0/core/dpc_math_backend_f64.h"

#if !DPC_TARGET_CLA
#include <math.h>

dpc_f64_t dpc_port_sin_f64(dpc_f64_t angle)
{
    return sin(angle);
}

dpc_f64_t dpc_port_cos_f64(dpc_f64_t angle)
{
    return cos(angle);
}

dpc_f64_t dpc_port_atan2_f64(dpc_f64_t y, dpc_f64_t x)
{
    return atan2(y, x);
}

dpc_f64_t dpc_port_sqrt_f64(dpc_f64_t value)
{
    return sqrt(value);
}
#endif
