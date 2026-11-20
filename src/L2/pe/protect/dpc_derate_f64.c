/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_derate_f32.c。 */
/** @file dpc_derate_f64.c
 *  @brief 预计算降额比例曲线。
 */
#include "L2/pe/protect/dpc_derate_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_derate_init_f64(dpc_derate_f64_t *derate, dpc_f64_t start_c,
                                  dpc_f64_t end_c, dpc_f64_t minimum)
{
    if (derate == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_derate_f64_t empty = {0};
    *derate = empty;
    if ((dpc_isfinite_f64(start_c) == 0u) || (dpc_isfinite_f64(end_c) == 0u) ||
        (dpc_isfinite_f64(minimum) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((start_c < -100.0) || (start_c > 200.0) || (end_c > 250.0) ||
        (end_c - start_c < 0.01) || (minimum < 0.0) || (minimum > 1.0))
    {
        return DPC_ERR_RANGE;
    }
    derate->start_c = start_c;
    derate->end_c = end_c;
    derate->minimum = minimum;
    derate->slope = (1.0 - minimum) / (end_c - start_c);
    return DPC_OK;
}

dpc_f64_t dpc_derate_run_f64(const dpc_derate_f64_t *derate, dpc_f64_t temp_c)
{
    if (dpc_isfinite_f64(temp_c) == 0u)
    {
        return 0.0;
    }
    if (temp_c <= derate->start_c)
    {
        return 1.0;
    }
    if (temp_c >= derate->end_c)
    {
        return derate->minimum;
    }
    return 1.0 - (temp_c - derate->start_c) * derate->slope;
}
