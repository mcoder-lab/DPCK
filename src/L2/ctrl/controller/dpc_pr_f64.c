/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_pr_f32.c。 */
/** @file dpc_pr_f64.c
 *  @brief 准 PR 的双线性频率离散化，快速运行路径无需除法。
 */
#include "L2/ctrl/controller/dpc_pr_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_pr_init_f64(dpc_pr_f64_t *pr, const dpc_pr_cfg_f64_t *cfg)
{
    if (pr == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_pr_f64_t empty = {0};
    *pr                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->ts) || !dpc_isfinite_f64(cfg->kp) || !dpc_isfinite_f64(cfg->kr) ||
        !dpc_isfinite_f64(cfg->omega) || !dpc_isfinite_f64(cfg->bandwidth) || !dpc_isfinite_f64(cfg->out_min) ||
        !dpc_isfinite_f64(cfg->out_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 1.0e-3) || (cfg->kp < 0.0) || (cfg->kp > 1000.0) || (cfg->kr < 0.0) ||
        (cfg->kr > 1000.0) || (cfg->omega <= 0.0) || (cfg->omega > 2000.0) || (cfg->bandwidth <= 0.0) ||
        (cfg->bandwidth > cfg->omega) || (cfg->omega * cfg->ts > 0.5) || (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t          h           = 2.0 / cfg->ts;
    const dpc_f64_t          w2          = cfg->omega * cfg->omega;
    const dpc_f64_t          k           = 2.0 * cfg->bandwidth * h;
    const dpc_f64_t          inv         = 1.0 / (h * h + k + w2);
    const dpc_f64_t          a1          = 2.0 * (w2 - h * h) * inv;
    const dpc_f64_t          a2          = (h * h - k + w2) * inv;
    const dpc_f64_t          peak        = cfg->kr * k * inv;
    const dpc_2p2z_cfg_f64_t discretized = {
        {cfg->kp + peak, cfg->kp * a1, cfg->kp * a2 - peak}, {a1, a2}, cfg->out_min, cfg->out_max};
    return dpc_2p2z_init_f64(&pr->core, &discretized);
}
