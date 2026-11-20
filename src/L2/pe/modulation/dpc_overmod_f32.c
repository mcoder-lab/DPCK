/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_overmod_f32.c
 *  @brief Holtz 双模空间矢量过调制（查表反演 + 六边形投影 + 六步保持）。
 */
#include "L2/pe/modulation/dpc_overmod_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static const dpc_f32_t dpc_overmod_uc_table[17] = {
    0.0f,        0.0827070f, 0.1200190f, 0.1502047f, 0.1769087f, 0.2015676f,
    0.2249483f,  0.2475419f, 0.2697126f, 0.2917701f, 0.3140180f, 0.3367997f,
    0.3605656f,  0.3860050f, 0.4143960f, 0.4489655f, 0.5235988f,
};

static const dpc_f32_t dpc_overmod_ah_table[17] = {
    0.0f,        0.0168539f, 0.0342559f, 0.0522669f, 0.0709597f, 0.0904228f,
    0.1107653f,  0.1321243f, 0.1546765f, 0.1786561f, 0.2043848f, 0.2323260f,
    0.2631910f,  0.2981780f, 0.3396241f, 0.3935659f, 0.5235988f,
};

static dpc_f32_t dpc_overmod_lut16(const dpc_f32_t table[17], dpc_f32_t norm)
{
    const dpc_f32_t clamped = dpc_clamp_f32(norm, 0.0f, 1.0f);
    const dpc_f32_t pos     = clamped * 16.0f;
    uint32_t        idx     = (uint32_t)pos;
    if (idx >= 16u)
    {
        return table[16];
    }
    const dpc_f32_t frac = pos - (dpc_f32_t)idx;
    return table[idx] + frac * (table[idx + 1u] - table[idx]);
}

dpc_status_t dpc_overmod_init_f32(dpc_overmod_f32_t *om, const dpc_overmod_cfg_f32_t *cfg)
{
    if (om == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_overmod_f32_t empty = {0};
    *om                                  = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->max_mi))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->max_mi < DPC_OVERMOD_MI_LINEAR_F32) || (cfg->max_mi > 1.0f) || (cfg->enable_mode2 > 1u))
    {
        return DPC_ERR_RANGE;
    }
    om->max_mi       = cfg->max_mi;
    om->enable_mode2 = cfg->enable_mode2;
    om->ready        = 1u;
    return DPC_OK;
}

dpc_status_t dpc_overmod_run_f32(const dpc_overmod_f32_t *om, const dpc_ab_f32_t *request,
                                 dpc_overmod_out_f32_t *result)
{
    if (result == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_overmod_out_f32_t empty = {{0.0f, 0.0f}, 0.0f, DPC_OVERMOD_LINEAR, 0u};
    *result                                  = empty;
    if (om == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (om->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if ((request == NULL) || !dpc_isfinite_f32(request->alpha) || !dpc_isfinite_f32(request->beta))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_abs_f32(request->alpha) > 2.0f) || (dpc_abs_f32(request->beta) > 2.0f))
    {
        return DPC_ERR_RANGE;
    }

    dpc_f32_t mag = 0.0f;
    (void)dpc_fastmath_hypot_f32(request->alpha, request->beta, &mag);
    const dpc_f32_t mi_raw = mag * DPC_HALF_PI_F32;
    if (mi_raw <= DPC_OVERMOD_MI_LINEAR_F32)
    {
        result->out    = *request;
        result->mi     = mi_raw;
        result->region = DPC_OVERMOD_LINEAR;
        return DPC_OK;
    }

    dpc_f32_t theta = 0.0f;
    (void)dpc_trig_atan2_f32(request->beta, request->alpha, &theta);
    const dpc_f32_t theta_pos = (theta < 0.0f) ? (theta + DPC_TWO_PI_F32) : theta;
    const dpc_f32_t pi_over_3 = DPC_PI_F32 / 3.0f;
    const dpc_f32_t pi_over_6 = DPC_PI_F32 / 6.0f;
    const dpc_f32_t inv_sqrt3 = 0.57735026918962576f;
    const dpc_f32_t two_third = 0.66666666666666663f;

    uint32_t sec = (uint32_t)(theta_pos * (3.0f / DPC_PI_F32));
    if (sec > 5u)
    {
        sec = 5u;
    }
    const dpc_f32_t base  = (dpc_f32_t)sec * pi_over_3;
    const dpc_f32_t gamma = dpc_clamp_f32(theta_pos - base, 0.0f, pi_over_3);

    dpc_f32_t mi_cap = om->max_mi;
    if ((om->enable_mode2 == 0u) && (mi_cap > DPC_OVERMOD_MI_MODE12_F32))
    {
        mi_cap = DPC_OVERMOD_MI_MODE12_F32;
    }
    const dpc_f32_t mi_eff = dpc_min_f32(mi_raw, mi_cap);

    if (mi_eff <= DPC_OVERMOD_MI_MODE12_F32)
    {
        const dpc_f32_t norm  = (mi_eff - DPC_OVERMOD_MI_LINEAR_F32) /
                                (DPC_OVERMOD_MI_MODE12_F32 - DPC_OVERMOD_MI_LINEAR_F32);
        const dpc_f32_t uc    = dpc_overmod_lut16(dpc_overmod_uc_table, norm);
        const dpc_f32_t r_c   = inv_sqrt3 / dpc_trig_cos_f32(uc);
        const dpc_f32_t r_hex = inv_sqrt3 / dpc_trig_cos_f32(gamma - pi_over_6);
        const dpc_f32_t r_out = dpc_min_f32(r_c, r_hex);
        const dpc_f32_t scale = r_out / mag;
        result->out.alpha     = request->alpha * scale;
        result->out.beta      = request->beta * scale;
        result->mi            = mi_eff;
        result->region        = DPC_OVERMOD_MODE1;
        return DPC_OK;
    }

    dpc_f32_t g_out  = 0.0f;
    dpc_f32_t r_out  = two_third;
    uint16_t  region = DPC_OVERMOD_SIXSTEP;
    if (mi_eff >= 0.999999f)
    {
        g_out = (gamma < pi_over_6) ? 0.0f : pi_over_3;
    }
    else
    {
        region               = DPC_OVERMOD_MODE2;
        const dpc_f32_t norm = (mi_eff - DPC_OVERMOD_MI_MODE12_F32) / (1.0f - DPC_OVERMOD_MI_MODE12_F32);
        const dpc_f32_t ah   = dpc_overmod_lut16(dpc_overmod_ah_table, norm);
        if (gamma <= ah)
        {
            g_out = 0.0f;
        }
        else if (gamma >= (pi_over_3 - ah))
        {
            g_out = pi_over_3;
        }
        else
        {
            g_out = ((gamma - ah) * pi_over_3) / (pi_over_3 - 2.0f * ah);
            r_out = inv_sqrt3 / dpc_trig_cos_f32(g_out - pi_over_6);
        }
    }

    dpc_sincos_f32_t sc;
    dpc_trig_sincos_f32(dpc_angle_wrap_pm_pi_f32(base + g_out), &sc);
    result->out.alpha = r_out * sc.cos;
    result->out.beta  = r_out * sc.sin;
    result->mi        = mi_eff;
    result->region    = region;
    return DPC_OK;
}
