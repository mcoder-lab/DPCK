/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_thi_f32.c
 *  @brief 三相三次谐波注入调制（代数 αβ 与角度双入口）。
 */
#include "L2/pe/modulation/dpc_thi_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static void dpc_thi_neutral(dpc_abc_f32_t *duty)
{
    duty->a = 0.5f;
    duty->b = 0.5f;
    duty->c = 0.5f;
}

dpc_status_t dpc_thi_ab_run_f32(const dpc_ab_f32_t *request, dpc_f32_t k3, dpc_f32_t guard, dpc_abc_f32_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_thi_neutral(duty);
    if ((request == NULL) || !dpc_isfinite_f32(request->alpha) || !dpc_isfinite_f32(request->beta) ||
        !dpc_isfinite_f32(k3) || !dpc_isfinite_f32(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f32(request->alpha) > 2.0f) || (dpc_abs_f32(request->beta) > 2.0f) || (k3 < 0.0f) || (k3 > 0.25f) ||
        (guard < 0.0f) || (guard >= 0.5f))
    {
        return DPC_ERR_RANGE;
    }

    dpc_abc_f32_t phase;
    dpc_clarke_inv_f32(request, &phase);
    const dpc_f32_t r2 = request->alpha * request->alpha + request->beta * request->beta;
    dpc_f32_t       v3 = 0.0f;
    if (r2 > 1.0e-12f)
    {
        v3 = (4.0f * phase.a * phase.b * phase.c) / r2;
    }
    const dpc_f32_t zero  = 0.5f - k3 * v3;
    const dpc_f32_t upper = 1.0f - guard;
    duty->a               = dpc_clamp_f32(phase.a + zero, guard, upper);
    duty->b               = dpc_clamp_f32(phase.b + zero, guard, upper);
    duty->c               = dpc_clamp_f32(phase.c + zero, guard, upper);
    return DPC_OK;
}

dpc_status_t dpc_thi_angle_run_f32(dpc_f32_t magnitude, dpc_f32_t theta, dpc_f32_t k3, dpc_f32_t guard,
                                   dpc_abc_f32_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_thi_neutral(duty);
    if (!dpc_isfinite_f32(magnitude) || !dpc_isfinite_f32(theta) || !dpc_isfinite_f32(k3) || !dpc_isfinite_f32(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((magnitude < 0.0f) || (magnitude > 1.0f) || (dpc_abs_f32(theta) > DPC_TWO_PI_F32) || (k3 < 0.0f) ||
        (k3 > 0.25f) || (guard < 0.0f) || (guard >= 0.5f))
    {
        return DPC_ERR_RANGE;
    }

    dpc_sincos_f32_t sc;
    dpc_trig_sincos_f32(dpc_angle_wrap_pm_pi_f32(theta), &sc);
    const dpc_ab_f32_t vec = {magnitude * sc.cos, magnitude * sc.sin};
    dpc_abc_f32_t      phase;
    dpc_clarke_inv_f32(&vec, &phase);
    const dpc_f32_t cos3  = (4.0f * sc.cos * sc.cos - 3.0f) * sc.cos;
    const dpc_f32_t zero  = 0.5f - k3 * magnitude * cos3;
    const dpc_f32_t upper = 1.0f - guard;
    duty->a               = dpc_clamp_f32(phase.a + zero, guard, upper);
    duty->b               = dpc_clamp_f32(phase.b + zero, guard, upper);
    duty->c               = dpc_clamp_f32(phase.c + zero, guard, upper);
    return DPC_OK;
}
