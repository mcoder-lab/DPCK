/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_interleave_f32.c。 */
/** @file dpc_interleave_f64.c
 *  @brief 多相交错相位预计算。
 */
#include "L2/pe/modulation/dpc_interleave_f64.h"
#include <stddef.h>

dpc_status_t dpc_interleave_init_f64(dpc_interleave_f64_t *interleave, uint32_t count)
{
    if (interleave == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_interleave_f64_t empty = {0};
    *interleave                             = empty;
    if ((count < 2u) || (count > 16u))
    {
        return DPC_ERR_RANGE;
    }
    interleave->step  = 1.0 / (dpc_f64_t)count;
    interleave->count = count;
    interleave->ready = 1u;
    return DPC_OK;
}
