/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_spwm_f32.c
 *  @brief 单相与三相正弦脉宽调制（SPWM）。
 */
#include "L2/pe/modulation/dpc_spwm_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_spwm_1ph_run_f32(dpc_f32_t mod, dpc_f32_t guard, uint16_t mode, dpc_spwm_1ph_out_f32_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    out->leg_a = 0.5f;
    out->leg_b = 0.5f;
    if (!dpc_isfinite_f32(mod) || !dpc_isfinite_f32(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f32(mod) > 2.0f) || (guard < 0.0f) || (guard >= 0.5f) || (mode > DPC_SPWM_UNIPOLAR))
    {
        return DPC_ERR_RANGE;
    }

    const dpc_f32_t m     = dpc_clamp_f32(mod, -1.0f, 1.0f);
    const dpc_f32_t upper = 1.0f - guard;
    if (mode == DPC_SPWM_BIPOLAR)
    {
        out->leg_a = dpc_clamp_f32(0.5f + 0.5f * m, guard, upper);
        out->leg_b = dpc_clamp_f32(0.5f - 0.5f * m, guard, upper);
    }
    else if (m >= 0.0f)
    {
        out->leg_a = dpc_clamp_f32(m, guard, upper);
        out->leg_b = guard;
    }
    else
    {
        out->leg_a = guard;
        out->leg_b = dpc_clamp_f32(-m, guard, upper);
    }
    return DPC_OK;
}

dpc_status_t dpc_spwm_3ph_abc_run_f32(const dpc_abc_f32_t *mod, dpc_f32_t guard, dpc_abc_f32_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    duty->a = 0.5f;
    duty->b = 0.5f;
    duty->c = 0.5f;
    if ((mod == NULL) || !dpc_isfinite_f32(mod->a) || !dpc_isfinite_f32(mod->b) || !dpc_isfinite_f32(mod->c) ||
        !dpc_isfinite_f32(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f32(mod->a) > 2.0f) || (dpc_abs_f32(mod->b) > 2.0f) || (dpc_abs_f32(mod->c) > 2.0f) ||
        (guard < 0.0f) || (guard >= 0.5f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t upper = 1.0f - guard;
    duty->a               = dpc_clamp_f32(0.5f + 0.5f * mod->a, guard, upper);
    duty->b               = dpc_clamp_f32(0.5f + 0.5f * mod->b, guard, upper);
    duty->c               = dpc_clamp_f32(0.5f + 0.5f * mod->c, guard, upper);
    return DPC_OK;
}

dpc_status_t dpc_spwm_3ph_ab_run_f32(const dpc_ab_f32_t *request, dpc_f32_t guard, dpc_abc_f32_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    duty->a = 0.5f;
    duty->b = 0.5f;
    duty->c = 0.5f;
    if ((request == NULL) || !dpc_isfinite_f32(request->alpha) || !dpc_isfinite_f32(request->beta) ||
        !dpc_isfinite_f32(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f32(request->alpha) > 2.0f) || (dpc_abs_f32(request->beta) > 2.0f) || (guard < 0.0f) ||
        (guard >= 0.5f))
    {
        return DPC_ERR_RANGE;
    }
    dpc_abc_f32_t phase;
    dpc_clarke_inv_f32(request, &phase);
    const dpc_f32_t upper = 1.0f - guard;
    duty->a               = dpc_clamp_f32(0.5f + phase.a, guard, upper);
    duty->b               = dpc_clamp_f32(0.5f + phase.b, guard, upper);
    duty->c               = dpc_clamp_f32(0.5f + phase.c, guard, upper);
    return DPC_OK;
}
