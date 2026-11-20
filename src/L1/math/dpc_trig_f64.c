/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_trig_f32.c。 */
/** @file dpc_trig_f64.c
 *  @brief CPU 四象限反正切的参数边界和输出安全状态。
 */
#include "L1/math/dpc_trig_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_trig_atan2_f64(dpc_f64_t y, dpc_f64_t x, dpc_f64_t *angle)
{
    if (angle == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *angle = 0.0;
    if ((dpc_isfinite_f64(x) == 0u) || (dpc_isfinite_f64(y) == 0u) ||
        ((x >= 0.0) && (x <= 0.0) && (y >= 0.0) && (y <= 0.0)))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f64_t value = dpc_port_atan2_f64(y, x);
    if (dpc_isfinite_f64(value) == 0u)
    {
        return DPC_ERR_NUMERIC;
    }
    *angle = value;
    return DPC_OK;
}
