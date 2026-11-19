/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_zcd_f32.c。 */
/** @file dpc_zcd_f64.c
 *  @brief 过零检测滞回参数校验。
 */
#include "L2/pe/measure/dpc_zcd_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_zcd_init_f64(dpc_zcd_f64_t *detector, dpc_f64_t hysteresis)
{
    if (detector == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_zcd_f64_t empty = {0};
    *detector                 = empty;
    if (!dpc_isfinite_f64(hysteresis))
    {
        return DPC_ERR_PARAM;
    }
    if ((hysteresis <= 0.0) || (hysteresis > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    detector->hysteresis = hysteresis;
    return DPC_OK;
}
