/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_trig_f32.c
 *  @brief CPU 四象限反正切的参数边界和输出安全状态。
 */
#include "L1/math/dpc_trig_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_trig_atan2_f32(dpc_f32_t y, dpc_f32_t x, dpc_f32_t *angle)
{
    if (angle == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *angle = 0.0f;
    if ((dpc_isfinite_f32(x) == 0u) || (dpc_isfinite_f32(y) == 0u) ||
        ((x >= 0.0f) && (x <= 0.0f) && (y >= 0.0f) && (y <= 0.0f)))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t value = dpc_port_atan2_f32(y, x);
    if (dpc_isfinite_f32(value) == 0u)
    {
        return DPC_ERR_NUMERIC;
    }
    *angle = value;
    return DPC_OK;
}
