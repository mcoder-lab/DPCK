/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_deadtime_comp_f32.c。 */
/** @file dpc_deadtime_comp_f64.c
 *  @brief 带过零过渡区的桥臂死区补偿。
 */
#include "L2/pe/modulation/dpc_deadtime_comp_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_deadtime_comp_init_f64(dpc_deadtime_comp_f64_t *comp, dpc_f64_t fraction, dpc_f64_t band)
{
    if (comp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    comp->amount   = 0.0;
    comp->inv_band = 0.0;
    if (!dpc_isfinite_f64(fraction) || !dpc_isfinite_f64(band))
    {
        return DPC_ERR_PARAM;
    }
    if ((fraction < 0.0) || (fraction > 0.1) || (band < 1.0e-6) || (band > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    comp->amount   = fraction;
    comp->inv_band = 1.0 / band;
    return DPC_OK;
}
