/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_dpwm_f32.c。 */
/** @file dpc_dpwm_f64.c
 *  @brief 基于 Hava 广义零序钳位的三相两电平 DPWM 实现。
 */
#include "L2/pe/modulation/dpc_dpwm_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static uint16_t dpc_dpwm_phase_sum_nonneg(const dpc_ab_f64_t *vec)
{
    dpc_abc_f64_t w;
    dpc_clarke_inv_f64(vec, &w);
    const dpc_f64_t lo = dpc_min_f64(dpc_min_f64(w.a, w.b), w.c);
    const dpc_f64_t hi = dpc_max_f64(dpc_max_f64(w.a, w.b), w.c);
    return ((hi + lo) >= 0.0) ? 1u : 0u;
}

dpc_status_t dpc_dpwm_run_f64(const dpc_ab_f64_t *request, dpc_f64_t guard, uint16_t mode, dpc_dpwm_out_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_dpwm_out_f64_t neutral = {{0.5, 0.5, 0.5}, 0u, 0u};
    *out                                    = neutral;
    if ((request == NULL) || !dpc_isfinite_f64(request->alpha) || !dpc_isfinite_f64(request->beta) ||
        !dpc_isfinite_f64(guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f64(request->alpha) > 2.0) || (dpc_abs_f64(request->beta) > 2.0) || (guard < 0.0) ||
        (guard >= 0.5) || (mode > DPC_DPWM_3))
    {
        return DPC_ERR_RANGE;
    }

    dpc_abc_f64_t phase;
    dpc_clarke_inv_f64(request, &phase);

    uint16_t  min_idx = 0u;
    dpc_f64_t low     = phase.a;
    if (phase.b < low)
    {
        low     = phase.b;
        min_idx = 1u;
    }
    if (phase.c < low)
    {
        low     = phase.c;
        min_idx = 2u;
    }

    uint16_t  max_idx = 0u;
    dpc_f64_t high    = phase.a;
    if (phase.b > high)
    {
        high    = phase.b;
        max_idx = 1u;
    }
    if (phase.c > high)
    {
        high    = phase.c;
        max_idx = 2u;
    }

    const dpc_f64_t cos30      = 0.8660254037844386;
    uint16_t        clamp_high = 0u;
    switch (mode)
    {
    case DPC_DPWM_MIN:
        clamp_high = 0u;
        break;
    case DPC_DPWM_MAX:
        clamp_high = 1u;
        break;
    case DPC_DPWM_0:
    {
        /* 旋转 +30° 用于判别，等效将钳位窗向滞后方向平移 30°。 */
        const dpc_ab_f64_t rot = {
            cos30 * request->alpha - 0.5 * request->beta,
            0.5 * request->alpha + cos30 * request->beta,
        };
        clamp_high = dpc_dpwm_phase_sum_nonneg(&rot);
        break;
    }
    case DPC_DPWM_1:
        clamp_high = ((high + low) >= 0.0) ? 1u : 0u;
        break;
    case DPC_DPWM_2:
    {
        /* 旋转 -30° 用于判别，等效将钳位窗向超前方向平移 30°。 */
        const dpc_ab_f64_t rot = {
            cos30 * request->alpha + 0.5 * request->beta,
            -0.5 * request->alpha + cos30 * request->beta,
        };
        clamp_high = dpc_dpwm_phase_sum_nonneg(&rot);
        break;
    }
    default:
        /* DPWM3 与 DPWM1 互补，在电压过零附近形成 30° 钳位段。 */
        clamp_high = ((high + low) < 0.0) ? 1u : 0u;
        break;
    }

    const dpc_f64_t upper  = 1.0 - guard;
    const dpc_f64_t offset = (clamp_high != 0u) ? (upper - high) : (guard - low);
    out->duty.a            = dpc_clamp_f64(phase.a + offset, guard, upper);
    out->duty.b            = dpc_clamp_f64(phase.b + offset, guard, upper);
    out->duty.c            = dpc_clamp_f64(phase.c + offset, guard, upper);
    out->clamp_high        = clamp_high;
    out->clamped_phase     = (clamp_high != 0u) ? max_idx : min_idx;
    return DPC_OK;
}
