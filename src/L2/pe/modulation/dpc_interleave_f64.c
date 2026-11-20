/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_interleave_f32.c。 */
/** @file dpc_interleave_f64.c
 *  @brief 多相交错相位预计算、切相与安全批量输出。
 */
#include "L2/pe/modulation/dpc_interleave_f64.h"
#include "L0/core/dpc_finite.h"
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

dpc_status_t dpc_interleave_set_count_f64(dpc_interleave_f64_t *interleave, uint32_t count)
{
    if (interleave == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (interleave->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if ((count < 1u) || (count > 16u))
    {
        return DPC_ERR_RANGE;
    }
    interleave->step  = (count == 1u) ? 0.0 : (1.0 / (dpc_f64_t)count);
    interleave->count = count;
    return DPC_OK;
}

dpc_status_t dpc_interleave_phase_checked_f64(const dpc_interleave_f64_t *interleave, uint32_t channel, dpc_f64_t base,
                                              dpc_f64_t *phase_out)
{
    if (phase_out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *phase_out = 0.0;
    if (interleave == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (interleave->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f64(base))
    {
        return DPC_ERR_PARAM;
    }
    if ((channel >= interleave->count) || (base < 0.0) || (base >= 1.0))
    {
        return DPC_ERR_RANGE;
    }
    *phase_out = dpc_interleave_phase_f64(interleave, channel, base);
    return DPC_OK;
}

dpc_status_t dpc_interleave_run_f64(const dpc_interleave_f64_t *interleave, dpc_f64_t base, dpc_f64_t *phases,
                                    uint32_t capacity)
{
    if (phases == NULL)
    {
        return DPC_ERR_PARAM;
    }
    for (uint32_t i = 0u; i < capacity; ++i)
    {
        phases[i] = 0.0;
    }
    if (interleave == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (interleave->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f64(base))
    {
        return DPC_ERR_PARAM;
    }
    if ((capacity < interleave->count) || (base < 0.0) || (base >= 1.0))
    {
        return DPC_ERR_RANGE;
    }
    for (uint32_t i = 0u; i < interleave->count; ++i)
    {
        phases[i] = dpc_interleave_phase_f64(interleave, i, base);
    }
    return DPC_OK;
}
