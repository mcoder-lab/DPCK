/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_zcd_f32.c
 *  @brief 过零检测滞回参数校验。
 */
#include "L2/pe/measure/dpc_zcd_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_zcd_init_f32(dpc_zcd_f32_t *detector, dpc_f32_t hysteresis)
{
    if (detector == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_zcd_f32_t empty = {0};
    *detector                 = empty;
    if (!dpc_isfinite_f32(hysteresis))
    {
        return DPC_ERR_PARAM;
    }
    if ((hysteresis <= 0.0f) || (hysteresis > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    detector->hysteresis = hysteresis;
    return DPC_OK;
}
