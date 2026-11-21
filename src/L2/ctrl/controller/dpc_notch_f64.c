/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_notch_f32.c。 */
/** @file dpc_notch_f64.c
 *  @brief 有界频率和阻尼的二阶陷波器系数生成。
 */
#include "L2/ctrl/controller/dpc_notch_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_notch_init_f64(dpc_notch_f64_t *notch, const dpc_notch_cfg_f64_t *cfg)
{
    if (notch == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_notch_f64_t empty = {0};
    *notch                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->ts) || !dpc_isfinite_f64(cfg->f_center) ||
        !dpc_isfinite_f64(cfg->zero_damping) || !dpc_isfinite_f64(cfg->pole_damping))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 1.0e-3) || (cfg->f_center <= 0.0) || (cfg->f_center > 2.0e4) ||
        (cfg->zero_damping < 0.0) || (cfg->zero_damping >= cfg->pole_damping) || (cfg->pole_damping > 1.0) ||
        (cfg->ts * cfg->f_center >= 0.25))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t            omega       = 6.2831853071795865 * cfg->f_center;
    const dpc_f64_t            h           = 2.0 / cfg->ts;
    const dpc_f64_t            h2          = h * h;
    const dpc_f64_t            w2          = omega * omega;
    const dpc_f64_t            numerator   = 2.0 * cfg->zero_damping * omega * h;
    const dpc_f64_t            denominator = 2.0 * cfg->pole_damping * omega * h;
    const dpc_f64_t            inv         = 1.0 / (h2 + denominator + w2);
    const dpc_biquad_cfg_f64_t discretized = {(h2 + numerator + w2) * inv, 2.0 * (w2 - h2) * inv,
                                              (h2 - numerator + w2) * inv, 2.0 * (w2 - h2) * inv,
                                              (h2 - denominator + w2) * inv};
    return dpc_biquad_init_f64(&notch->section, &discretized);
}
dpc_status_t dpc_notch_retune_f64(dpc_notch_f64_t *notch, const dpc_notch_cfg_f64_t *cfg)
{
    return dpc_notch_init_f64(notch, cfg);
}

dpc_status_t dpc_notch_update_cfg_f64(dpc_notch_f64_t *notch, const dpc_notch_cfg_f64_t *cfg)
{
    if (notch == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_notch_f64_t checked;
    const dpc_status_t status = dpc_notch_init_f64(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    return dpc_biquad_update_cfg_f64(&notch->section, &checked.section.cfg);
}

void dpc_notch_reset_f64(dpc_notch_f64_t *notch)
{
    notch->section.z1 = 0.0;
    notch->section.z2 = 0.0;
}
