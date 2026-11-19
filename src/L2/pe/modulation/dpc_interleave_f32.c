/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_interleave_f32.c
 *  @brief 多相交错相位预计算。
 */
#include "L2/pe/modulation/dpc_interleave_f32.h"
#include <stddef.h>

dpc_status_t dpc_interleave_init_f32(dpc_interleave_f32_t *interleave, uint32_t count)
{
    if (interleave == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_interleave_f32_t empty = {0};
    *interleave                             = empty;
    if ((count < 2u) || (count > 16u))
    {
        return DPC_ERR_RANGE;
    }
    interleave->step  = 1.0f / (dpc_f32_t)count;
    interleave->count = count;
    interleave->ready = 1u;
    return DPC_OK;
}
