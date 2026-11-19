/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pr_f32.c
 *  @brief 准 PR 的双线性频率离散化，快速运行路径无需除法。
 */
#include "L2/ctrl/controller/dpc_pr_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_pr_init_f32(dpc_pr_f32_t *pr, const dpc_pr_cfg_f32_t *cfg)
{
    if (pr == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_pr_f32_t empty = {0};
    *pr                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->kp) || !dpc_isfinite_f32(cfg->kr) ||
        !dpc_isfinite_f32(cfg->omega) || !dpc_isfinite_f32(cfg->bandwidth) || !dpc_isfinite_f32(cfg->out_min) ||
        !dpc_isfinite_f32(cfg->out_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->kp < 0.0f) || (cfg->kp > 1000.0f) || (cfg->kr < 0.0f) ||
        (cfg->kr > 1000.0f) || (cfg->omega <= 0.0f) || (cfg->omega > 2000.0f) || (cfg->bandwidth <= 0.0f) ||
        (cfg->bandwidth > cfg->omega) || (cfg->omega * cfg->ts > 0.5f) || (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t          h           = 2.0f / cfg->ts;
    const dpc_f32_t          w2          = cfg->omega * cfg->omega;
    const dpc_f32_t          k           = 2.0f * cfg->bandwidth * h;
    const dpc_f32_t          inv         = 1.0f / (h * h + k + w2);
    const dpc_f32_t          a1          = 2.0f * (w2 - h * h) * inv;
    const dpc_f32_t          a2          = (h * h - k + w2) * inv;
    const dpc_f32_t          peak        = cfg->kr * k * inv;
    const dpc_2p2z_cfg_f32_t discretized = {
        {cfg->kp + peak, cfg->kp * a1, cfg->kp * a2 - peak}, {a1, a2}, cfg->out_min, cfg->out_max};
    return dpc_2p2z_init_f32(&pr->core, &discretized);
}
