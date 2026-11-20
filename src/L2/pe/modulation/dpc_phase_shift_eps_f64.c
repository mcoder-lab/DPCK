/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_phase_shift_eps_f32.c。 */
/** @file dpc_phase_shift_eps_f64.c
 *  @brief DAB 扩展移相 EPS 校验接口。
 */
#include "L2/pe/modulation/dpc_phase_shift_eps_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_phase_shift_eps_run_checked_f64(dpc_f64_t outer, dpc_f64_t inner,
                                                 dpc_phase_shift_eps_out_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_phase_shift_eps_out_f64_t empty = {0};
    *out                                             = empty;
    if (!dpc_isfinite_f64(outer) || !dpc_isfinite_f64(inner))
    {
        return DPC_ERR_PARAM;
    }
    if ((outer < -0.25) || (outer > 0.25) || (inner < 0.0) || (inner > 0.2))
    {
        return DPC_ERR_RANGE;
    }
    dpc_phase_shift_eps_run_f64(outer, inner, out);
    return DPC_OK;
}
