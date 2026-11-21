/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_notch_f32.c
 *  @brief 有界频率和阻尼的二阶陷波器系数生成。
 */
#include "L2/ctrl/controller/dpc_notch_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_notch_init_f32(dpc_notch_f32_t *notch, const dpc_notch_cfg_f32_t *cfg)
{
    if (notch == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_notch_f32_t empty = {0};
    *notch                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->f_center) ||
        !dpc_isfinite_f32(cfg->zero_damping) || !dpc_isfinite_f32(cfg->pole_damping))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->f_center <= 0.0f) || (cfg->f_center > 2.0e4f) ||
        (cfg->zero_damping < 0.0f) || (cfg->zero_damping >= cfg->pole_damping) || (cfg->pole_damping > 1.0f) ||
        (cfg->ts * cfg->f_center >= 0.25f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t            omega       = 6.2831853071795865f * cfg->f_center;
    const dpc_f32_t            h           = 2.0f / cfg->ts;
    const dpc_f32_t            h2          = h * h;
    const dpc_f32_t            w2          = omega * omega;
    const dpc_f32_t            numerator   = 2.0f * cfg->zero_damping * omega * h;
    const dpc_f32_t            denominator = 2.0f * cfg->pole_damping * omega * h;
    const dpc_f32_t            inv         = 1.0f / (h2 + denominator + w2);
    const dpc_biquad_cfg_f32_t discretized = {(h2 + numerator + w2) * inv, 2.0f * (w2 - h2) * inv,
                                              (h2 - numerator + w2) * inv, 2.0f * (w2 - h2) * inv,
                                              (h2 - denominator + w2) * inv};
    return dpc_biquad_init_f32(&notch->section, &discretized);
}
dpc_status_t dpc_notch_retune_f32(dpc_notch_f32_t *notch, const dpc_notch_cfg_f32_t *cfg)
{
    return dpc_notch_init_f32(notch, cfg);
}

dpc_status_t dpc_notch_update_cfg_f32(dpc_notch_f32_t *notch, const dpc_notch_cfg_f32_t *cfg)
{
    if (notch == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_notch_f32_t checked;
    const dpc_status_t status = dpc_notch_init_f32(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    return dpc_biquad_update_cfg_f32(&notch->section, &checked.section.cfg);
}

void dpc_notch_reset_f32(dpc_notch_f32_t *notch)
{
    notch->section.z1 = 0.0f;
    notch->section.z2 = 0.0f;
}
