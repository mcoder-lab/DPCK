/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_basic_f32.c。 */
/** @file dpc_basic_f64.c
 *  @brief CPU 非有限输入安全限幅。
 */
#include "L1/math/dpc_basic_f64.h"
#include "L0/core/dpc_finite.h"

dpc_f64_t dpc_sat_nan_safe_f64(dpc_f64_t value, dpc_f64_t lower, dpc_f64_t upper)
{
    if (dpc_isfinite_f64(value) == 0u)
    {
        return dpc_clamp_f64(0.0, lower, upper);
    }
    return dpc_clamp_f64(value, lower, upper);
}
