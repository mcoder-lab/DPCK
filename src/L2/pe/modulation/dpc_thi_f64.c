/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_thi_f32.c。 */
/** @file dpc_thi_f64.c
 *  @brief 三相三次谐波注入调制（代数 αβ 与角度双入口）。
 */
#include "L2/pe/modulation/dpc_thi_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static void dpc_thi_neutral(dpc_abc_f64_t *duty)
{
    duty->a = 0.5;
    duty->b = 0.5;
    duty->c = 0.5;
}

dpc_status_t dpc_thi_ab_run_f64(const dpc_ab_f64_t *request, dpc_f64_t k3, dpc_f64_t guard, dpc_abc_f64_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_thi_neutral(duty);
    if ((request == NULL) || !dpc_isfinite_f64(request->alpha) || !dpc_isfinite_f64(request->beta) ||
        !dpc_isfinite_f64(k3) || !dpc_isfinite_f64(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f64(request->alpha) > 2.0) || (dpc_abs_f64(request->beta) > 2.0) || (k3 < 0.0) || (k3 > 0.25) ||
        (guard < 0.0) || (guard >= 0.5))
    {
        return DPC_ERR_RANGE;
    }

    dpc_abc_f64_t phase;
    dpc_clarke_inv_f64(request, &phase);
    const dpc_f64_t r2 = request->alpha * request->alpha + request->beta * request->beta;
    dpc_f64_t       v3 = 0.0;
    if (r2 > 1.0e-12)
    {
        v3 = (4.0 * phase.a * phase.b * phase.c) / r2;
    }
    const dpc_f64_t zero  = 0.5 - k3 * v3;
    const dpc_f64_t upper = 1.0 - guard;
    duty->a               = dpc_clamp_f64(phase.a + zero, guard, upper);
    duty->b               = dpc_clamp_f64(phase.b + zero, guard, upper);
    duty->c               = dpc_clamp_f64(phase.c + zero, guard, upper);
    return DPC_OK;
}

dpc_status_t dpc_thi_angle_run_f64(dpc_f64_t magnitude, dpc_f64_t theta, dpc_f64_t k3, dpc_f64_t guard,
                                   dpc_abc_f64_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_thi_neutral(duty);
    if (!dpc_isfinite_f64(magnitude) || !dpc_isfinite_f64(theta) || !dpc_isfinite_f64(k3) || !dpc_isfinite_f64(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((magnitude < 0.0) || (magnitude > 1.0) || (dpc_abs_f64(theta) > DPC_TWO_PI_F64) || (k3 < 0.0) ||
        (k3 > 0.25) || (guard < 0.0) || (guard >= 0.5))
    {
        return DPC_ERR_RANGE;
    }

    dpc_sincos_f64_t sc;
    dpc_trig_sincos_f64(dpc_angle_wrap_pm_pi_f64(theta), &sc);
    const dpc_ab_f64_t vec = {magnitude * sc.cos, magnitude * sc.sin};
    dpc_abc_f64_t      phase;
    dpc_clarke_inv_f64(&vec, &phase);
    const dpc_f64_t cos3  = (4.0 * sc.cos * sc.cos - 3.0) * sc.cos;
    const dpc_f64_t zero  = 0.5 - k3 * magnitude * cos3;
    const dpc_f64_t upper = 1.0 - guard;
    duty->a               = dpc_clamp_f64(phase.a + zero, guard, upper);
    duty->b               = dpc_clamp_f64(phase.b + zero, guard, upper);
    duty->c               = dpc_clamp_f64(phase.c + zero, guard, upper);
    return DPC_OK;
}
