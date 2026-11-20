/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_overmod_f32.c。 */
/** @file dpc_overmod_f64.c
 *  @brief Holtz 双模空间矢量过调制（查表反演 + 六边形投影 + 六步保持）。
 */
#include "L2/pe/modulation/dpc_overmod_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static const dpc_f64_t dpc_overmod_uc_table[17] = {
    0.0,        0.0827070, 0.1200190, 0.1502047, 0.1769087, 0.2015676,
    0.2249483,  0.2475419, 0.2697126, 0.2917701, 0.3140180, 0.3367997,
    0.3605656,  0.3860050, 0.4143960, 0.4489655, 0.5235988,
};

static const dpc_f64_t dpc_overmod_ah_table[17] = {
    0.0,        0.0168539, 0.0342559, 0.0522669, 0.0709597, 0.0904228,
    0.1107653,  0.1321243, 0.1546765, 0.1786561, 0.2043848, 0.2323260,
    0.2631910,  0.2981780, 0.3396241, 0.3935659, 0.5235988,
};

static dpc_f64_t dpc_overmod_lut16(const dpc_f64_t table[17], dpc_f64_t norm)
{
    const dpc_f64_t clamped = dpc_clamp_f64(norm, 0.0, 1.0);
    const dpc_f64_t pos     = clamped * 16.0;
    uint32_t        idx     = (uint32_t)pos;
    if (idx >= 16u)
    {
        return table[16];
    }
    const dpc_f64_t frac = pos - (dpc_f64_t)idx;
    return table[idx] + frac * (table[idx + 1u] - table[idx]);
}

dpc_status_t dpc_overmod_init_f64(dpc_overmod_f64_t *om, const dpc_overmod_cfg_f64_t *cfg)
{
    if (om == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_overmod_f64_t empty = {0};
    *om                                  = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->max_mi))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->max_mi < DPC_OVERMOD_MI_LINEAR_F64) || (cfg->max_mi > 1.0) || (cfg->enable_mode2 > 1u))
    {
        return DPC_ERR_RANGE;
    }
    om->max_mi       = cfg->max_mi;
    om->enable_mode2 = cfg->enable_mode2;
    om->ready        = 1u;
    return DPC_OK;
}

dpc_status_t dpc_overmod_run_f64(const dpc_overmod_f64_t *om, const dpc_ab_f64_t *request,
                                 dpc_overmod_out_f64_t *result)
{
    if (result == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_overmod_out_f64_t empty = {{0.0, 0.0}, 0.0, DPC_OVERMOD_LINEAR, 0u};
    *result                                  = empty;
    if (om == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (om->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if ((request == NULL) || !dpc_isfinite_f64(request->alpha) || !dpc_isfinite_f64(request->beta))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f64(request->alpha) > 2.0) || (dpc_abs_f64(request->beta) > 2.0))
    {
        return DPC_ERR_RANGE;
    }

    dpc_f64_t mag = 0.0;
    (void)dpc_fastmath_hypot_f64(request->alpha, request->beta, &mag);
    const dpc_f64_t mi_raw = mag * DPC_HALF_PI_F64;
    if (mi_raw <= DPC_OVERMOD_MI_LINEAR_F64)
    {
        result->out    = *request;
        result->mi     = mi_raw;
        result->region = DPC_OVERMOD_LINEAR;
        return DPC_OK;
    }

    dpc_f64_t theta = 0.0;
    (void)dpc_trig_atan2_f64(request->beta, request->alpha, &theta);
    const dpc_f64_t theta_pos = (theta < 0.0) ? (theta + DPC_TWO_PI_F64) : theta;
    const dpc_f64_t pi_over_3 = DPC_PI_F64 / 3.0;
    const dpc_f64_t pi_over_6 = DPC_PI_F64 / 6.0;
    const dpc_f64_t inv_sqrt3 = 0.57735026918962576;
    const dpc_f64_t two_third = 0.66666666666666663;

    uint32_t sec = (uint32_t)(theta_pos * (3.0 / DPC_PI_F64));
    if (sec > 5u)
    {
        sec = 5u;
    }
    const dpc_f64_t base  = (dpc_f64_t)sec * pi_over_3;
    const dpc_f64_t gamma = dpc_clamp_f64(theta_pos - base, 0.0, pi_over_3);

    dpc_f64_t mi_cap = om->max_mi;
    if ((om->enable_mode2 == 0u) && (mi_cap > DPC_OVERMOD_MI_MODE12_F64))
    {
        mi_cap = DPC_OVERMOD_MI_MODE12_F64;
    }
    const dpc_f64_t mi_eff = dpc_min_f64(mi_raw, mi_cap);

    if (mi_eff <= DPC_OVERMOD_MI_MODE12_F64)
    {
        const dpc_f64_t norm  = (mi_eff - DPC_OVERMOD_MI_LINEAR_F64) /
                                (DPC_OVERMOD_MI_MODE12_F64 - DPC_OVERMOD_MI_LINEAR_F64);
        const dpc_f64_t uc    = dpc_overmod_lut16(dpc_overmod_uc_table, norm);
        const dpc_f64_t r_c   = inv_sqrt3 / dpc_trig_cos_f64(uc);
        const dpc_f64_t r_hex = inv_sqrt3 / dpc_trig_cos_f64(gamma - pi_over_6);
        const dpc_f64_t r_out = dpc_min_f64(r_c, r_hex);
        const dpc_f64_t scale = r_out / mag;
        result->out.alpha     = request->alpha * scale;
        result->out.beta      = request->beta * scale;
        result->mi            = mi_eff;
        result->region        = DPC_OVERMOD_MODE1;
        return DPC_OK;
    }

    dpc_f64_t g_out  = 0.0;
    dpc_f64_t r_out  = two_third;
    uint16_t  region = DPC_OVERMOD_SIXSTEP;
    if (mi_eff >= 0.999999)
    {
        g_out = (gamma < pi_over_6) ? 0.0 : pi_over_3;
    }
    else
    {
        region               = DPC_OVERMOD_MODE2;
        const dpc_f64_t norm = (mi_eff - DPC_OVERMOD_MI_MODE12_F64) / (1.0 - DPC_OVERMOD_MI_MODE12_F64);
        const dpc_f64_t ah   = dpc_overmod_lut16(dpc_overmod_ah_table, norm);
        if (gamma <= ah)
        {
            g_out = 0.0;
        }
        else if (gamma >= (pi_over_3 - ah))
        {
            g_out = pi_over_3;
        }
        else
        {
            g_out = ((gamma - ah) * pi_over_3) / (pi_over_3 - 2.0 * ah);
            r_out = inv_sqrt3 / dpc_trig_cos_f64(g_out - pi_over_6);
        }
    }

    dpc_sincos_f64_t sc;
    dpc_trig_sincos_f64(dpc_angle_wrap_pm_pi_f64(base + g_out), &sc);
    result->out.alpha = r_out * sc.cos;
    result->out.beta  = r_out * sc.sin;
    result->mi        = mi_eff;
    result->region    = region;
    return DPC_OK;
}
