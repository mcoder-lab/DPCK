/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_basic_f32.c
 *  @brief CPU 非有限输入安全限幅。
 */
#include "L1/math/dpc_basic_f32.h"
#include "L0/core/dpc_finite.h"

dpc_f32_t dpc_sat_nan_safe_f32(dpc_f32_t value, dpc_f32_t lower, dpc_f32_t upper)
{
    if (dpc_isfinite_f32(value) == 0u)
    {
        return dpc_clamp_f32(0.0f, lower, upper);
    }
    return dpc_clamp_f32(value, lower, upper);
}
