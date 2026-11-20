/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_svpwm_f32.c。 */
/** @file dpc_svpwm_f64.c
 *  @brief CPU 带校验七段/五段 SVPWM 与六扇区矢量作用时间计算。
 */
#include "L2/pe/modulation/dpc_svpwm_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static void dpc_svpwm_neutral(dpc_abc_f64_t *duty)
{
    duty->a = 0.5;
    duty->b = 0.5;
    duty->c = 0.5;
}

static dpc_status_t dpc_svpwm_validate(const dpc_ab_f64_t *request, dpc_f64_t guard)
{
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
    return DPC_OK;
}

dpc_status_t dpc_svpwm_run_checked_f64(const dpc_ab_f64_t *request, dpc_f64_t guard, uint16_t mode,
                                       dpc_abc_f64_t *duty)
{
    if (duty == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_svpwm_neutral(duty);
    const dpc_status_t status = dpc_svpwm_validate(request, guard);
    if (status != DPC_OK)
    {
        return status;
    }
    if (mode > DPC_SVPWM_MODE_5SEG_MAX)
    {
        return DPC_ERR_RANGE;
    }

    dpc_abc_f64_t phase;
    dpc_clarke_inv_f64(request, &phase);
    const dpc_f64_t low   = dpc_min_f64(dpc_min_f64(phase.a, phase.b), phase.c);
    const dpc_f64_t high  = dpc_max_f64(dpc_max_f64(phase.a, phase.b), phase.c);
    const dpc_f64_t upper = 1.0 - guard;
    dpc_f64_t       offset;
    if (mode == DPC_SVPWM_MODE_7SEG)
    {
        offset = 0.5 - 0.5 * (low + high);
    }
    else if (mode == DPC_SVPWM_MODE_5SEG_MIN)
    {
        offset = guard - low;
    }
    else
    {
        offset = upper - high;
    }
    duty->a = dpc_clamp_f64(phase.a + offset, guard, upper);
    duty->b = dpc_clamp_f64(phase.b + offset, guard, upper);
    duty->c = dpc_clamp_f64(phase.c + offset, guard, upper);
    return DPC_OK;
}

dpc_status_t dpc_svpwm_sector_f64(const dpc_ab_f64_t *request, dpc_f64_t guard,
                                  dpc_svpwm_sector_out_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_svpwm_sector_out_f64_t safe = {{0.5, 0.5, 0.5}, 0.0, 0.0, 1.0, 1u, 0u};
    *out                                         = safe;
    const dpc_status_t status                    = dpc_svpwm_validate(request, guard);
    if (status != DPC_OK)
    {
        return status;
    }

    const dpc_f64_t sqrt3   = 1.7320508075688772;
    const dpc_f64_t half_s3 = 0.8660254037844386;
    const dpc_f64_t u1      = request->beta;
    const dpc_f64_t u2      = half_s3 * request->alpha - 0.5 * request->beta;
    const dpc_f64_t u3      = -half_s3 * request->alpha - 0.5 * request->beta;
    const uint16_t  code =
        (uint16_t)(((u1 > 0.0) ? 1u : 0u) + ((u2 > 0.0) ? 2u : 0u) + ((u3 > 0.0) ? 4u : 0u));

    const dpc_f64_t x = sqrt3 * request->beta;
    const dpc_f64_t y = 1.5 * request->alpha + half_s3 * request->beta;
    const dpc_f64_t z = -1.5 * request->alpha + half_s3 * request->beta;

    uint16_t  sector = 1u;
    dpc_f64_t t1     = 0.0;
    dpc_f64_t t2     = 0.0;
    switch (code)
    {
    case 3u:
        sector = 1u;
        t1     = -z;
        t2     = x;
        break;
    case 1u:
        sector = 2u;
        t1     = y;
        t2     = z;
        break;
    case 5u:
        sector = 3u;
        t1     = x;
        t2     = -y;
        break;
    case 4u:
        sector = 4u;
        t1     = z;
        t2     = -x;
        break;
    case 6u:
        sector = 5u;
        t1     = -y;
        t2     = -z;
        break;
    case 2u:
        sector = 6u;
        t1     = -x;
        t2     = y;
        break;
    default:
        sector = 1u;
        t1     = 0.0;
        t2     = 0.0;
        break;
    }

    t1             = dpc_max_f64(t1, 0.0);
    t2             = dpc_max_f64(t2, 0.0);
    dpc_f64_t sum  = t1 + t2;
    uint16_t  over = 0u;
    dpc_f64_t t0   = 0.0;
    if (sum > 1.0)
    {
        const dpc_f64_t inv_sum = 1.0 / sum;
        t1 *= inv_sum;
        t2 *= inv_sum;
        over = 1u;
    }
    else
    {
        t0 = 1.0 - sum;
    }

    const dpc_f64_t half_t0 = 0.5 * t0;
    const dpc_f64_t low_d   = half_t0;
    const dpc_f64_t mid1    = t1 + half_t0;
    const dpc_f64_t mid2    = t2 + half_t0;
    const dpc_f64_t high_d  = t1 + t2 + half_t0;
    dpc_f64_t       da      = 0.5;
    dpc_f64_t       db      = 0.5;
    dpc_f64_t       dc      = 0.5;
    switch (sector)
    {
    case 1u:
        da = high_d;
        db = mid2;
        dc = low_d;
        break;
    case 2u:
        da = mid1;
        db = high_d;
        dc = low_d;
        break;
    case 3u:
        da = low_d;
        db = high_d;
        dc = mid2;
        break;
    case 4u:
        da = low_d;
        db = mid1;
        dc = high_d;
        break;
    case 5u:
        da = mid2;
        db = low_d;
        dc = high_d;
        break;
    default:
        da = high_d;
        db = low_d;
        dc = mid1;
        break;
    }

    const dpc_f64_t upper = 1.0 - guard;
    out->duty.a           = dpc_clamp_f64(da, guard, upper);
    out->duty.b           = dpc_clamp_f64(db, guard, upper);
    out->duty.c           = dpc_clamp_f64(dc, guard, upper);
    out->t1               = t1;
    out->t2               = t2;
    out->t0               = t0;
    out->sector           = sector;
    out->overmod          = over;
    return DPC_OK;
}
