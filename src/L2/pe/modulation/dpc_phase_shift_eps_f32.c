/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_phase_shift_eps_f32.c
 *  @brief DAB 扩展移相 EPS 校验接口。
 */
#include "L2/pe/modulation/dpc_phase_shift_eps_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_phase_shift_eps_run_checked_f32(dpc_f32_t outer, dpc_f32_t inner,
                                                 dpc_phase_shift_eps_out_f32_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_phase_shift_eps_out_f32_t empty = {0};
    *out                                             = empty;
    if (!dpc_isfinite_f32(outer) || !dpc_isfinite_f32(inner))
    {
        return DPC_ERR_PARAM;
    }
    if ((outer < -0.25f) || (outer > 0.25f) || (inner < 0.0f) || (inner > 0.2f))
    {
        return DPC_ERR_RANGE;
    }
    dpc_phase_shift_eps_run_f32(outer, inner, out);
    return DPC_OK;
}
