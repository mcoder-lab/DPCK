/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_deadtime_comp_f32.c
 *  @brief 带过零过渡区的桥臂死区补偿。
 */
#include "L2/pe/modulation/dpc_deadtime_comp_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_deadtime_comp_init_f32(dpc_deadtime_comp_f32_t *comp, dpc_f32_t fraction,
                                        dpc_f32_t band)
{
    if (comp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    comp->amount   = 0.0f;
    comp->inv_band = 0.0f;
    if (!dpc_isfinite_f32(fraction) || !dpc_isfinite_f32(band))
    {
        return DPC_ERR_PARAM;
    }
    if ((fraction < 0.0f) || (fraction > 0.1f) || (band < 1.0e-6f) || (band > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    comp->amount   = fraction;
    comp->inv_band = 1.0f / band;
    return DPC_OK;
}
