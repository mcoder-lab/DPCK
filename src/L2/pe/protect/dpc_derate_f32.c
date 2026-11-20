/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_derate_f32.c
 *  @brief 预计算降额比例曲线。
 */
#include "L2/pe/protect/dpc_derate_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_derate_init_f32(dpc_derate_f32_t *derate, dpc_f32_t start_c,
                                  dpc_f32_t end_c, dpc_f32_t minimum)
{
    if (derate == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_derate_f32_t empty = {0};
    *derate = empty;
    if ((dpc_isfinite_f32(start_c) == 0u) || (dpc_isfinite_f32(end_c) == 0u) ||
        (dpc_isfinite_f32(minimum) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((start_c < -100.0f) || (start_c > 200.0f) || (end_c > 250.0f) ||
        (end_c - start_c < 0.01f) || (minimum < 0.0f) || (minimum > 1.0f))
    {
        return DPC_ERR_RANGE;
    }
    derate->start_c = start_c;
    derate->end_c = end_c;
    derate->minimum = minimum;
    derate->slope = (1.0f - minimum) / (end_c - start_c);
    return DPC_OK;
}

dpc_f32_t dpc_derate_run_f32(const dpc_derate_f32_t *derate, dpc_f32_t temp_c)
{
    if (dpc_isfinite_f32(temp_c) == 0u)
    {
        return 0.0f;
    }
    if (temp_c <= derate->start_c)
    {
        return 1.0f;
    }
    if (temp_c >= derate->end_c)
    {
        return derate->minimum;
    }
    return 1.0f - (temp_c - derate->start_c) * derate->slope;
}
