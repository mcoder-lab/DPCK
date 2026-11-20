/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_spwm_f32.c。 */
/** @file dpc_spwm_f64.c
 *  @brief 单相与三相正弦脉宽调制（SPWM）。
 */
#include "L2/pe/modulation/dpc_spwm_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_spwm_1ph_run_f64(dpc_f64_t mod, dpc_f64_t guard, uint16_t mode, dpc_spwm_1ph_out_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    out->leg_a = 0.5;
    out->leg_b = 0.5;
    if (!dpc_isfinite_f64(mod) || !dpc_isfinite_f64(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f64(mod) > 2.0) || (guard < 0.0) || (guard >= 0.5) || (mode > DPC_SPWM_UNIPOLAR))
    {
        return DPC_ERR_RANGE;
    }

    const dpc_f64_t m     = dpc_clamp_f64(mod, -1.0, 1.0);
    const dpc_f64_t upper = 1.0 - guard;
    if (mode == DPC_SPWM_BIPOLAR)
    {
        out->leg_a = dpc_clamp_f64(0.5 + 0.5 * m, guard, upper);
        out->leg_b = dpc_clamp_f64(0.5 - 0.5 * m, guard, upper);
    }
    else if (m >= 0.0)
    {
        out->leg_a = dpc_clamp_f64(m, guard, upper);
        out->leg_b = guard;
    }
    else
    {
        out->leg_a = guard;
        out->leg_b = dpc_clamp_f64(-m, guard, upper);
    }
    return DPC_OK;
}

dpc_status_t dpc_spwm_3ph_abc_run_f64(const dpc_abc_f64_t *mod, dpc_f64_t guard, dpc_abc_f64_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    duty->a = 0.5;
    duty->b = 0.5;
    duty->c = 0.5;
    if ((mod == NULL) || !dpc_isfinite_f64(mod->a) || !dpc_isfinite_f64(mod->b) || !dpc_isfinite_f64(mod->c) ||
        !dpc_isfinite_f64(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f64(mod->a) > 2.0) || (dpc_abs_f64(mod->b) > 2.0) || (dpc_abs_f64(mod->c) > 2.0) ||
        (guard < 0.0) || (guard >= 0.5))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t upper = 1.0 - guard;
    duty->a               = dpc_clamp_f64(0.5 + 0.5 * mod->a, guard, upper);
    duty->b               = dpc_clamp_f64(0.5 + 0.5 * mod->b, guard, upper);
    duty->c               = dpc_clamp_f64(0.5 + 0.5 * mod->c, guard, upper);
    return DPC_OK;
}

dpc_status_t dpc_spwm_3ph_ab_run_f64(const dpc_ab_f64_t *request, dpc_f64_t guard, dpc_abc_f64_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    duty->a = 0.5;
    duty->b = 0.5;
    duty->c = 0.5;
    if ((request == NULL) || !dpc_isfinite_f64(request->alpha) || !dpc_isfinite_f64(request->beta) ||
        !dpc_isfinite_f64(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f64(request->alpha) > 2.0) || (dpc_abs_f64(request->beta) > 2.0) || (guard < 0.0) ||
        (guard >= 0.5))
    {
        return DPC_ERR_RANGE;
    }
    dpc_abc_f64_t phase;
    dpc_clarke_inv_f64(request, &phase);
    const dpc_f64_t upper = 1.0 - guard;
    duty->a               = dpc_clamp_f64(0.5 + phase.a, guard, upper);
    duty->b               = dpc_clamp_f64(0.5 + phase.b, guard, upper);
    duty->c               = dpc_clamp_f64(0.5 + phase.c, guard, upper);
    return DPC_OK;
}
