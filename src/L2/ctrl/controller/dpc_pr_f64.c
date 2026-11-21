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
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 1.0e-3) || (cfg->kp < 0.0) || (cfg->kp > 1.0e6) || (cfg->kr < 0.0) ||
        (cfg->kr > 1.0e6) || (cfg->omega <= 0.0) || (cfg->omega > 5.0e4) || (cfg->bandwidth <= 0.0) ||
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
dpc_status_t dpc_pr_retune_f64(dpc_pr_f64_t *pr, const dpc_pr_cfg_f64_t *cfg)
{
    return dpc_pr_init_f64(pr, cfg);
}

dpc_status_t dpc_pr_update_cfg_f64(dpc_pr_f64_t *pr, const dpc_pr_cfg_f64_t *cfg)
{
    if (pr == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_pr_f64_t checked;
    const dpc_status_t status = dpc_pr_init_f64(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    return dpc_2p2z_update_cfg_f64(&pr->core, &checked.core.cfg);
}

dpc_status_t dpc_pr_bank_init_f64(dpc_pr_bank_f64_t *bank,
                                   const dpc_pr_bank_cfg_f64_t *cfg)
{
    if (bank == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_pr_bank_f64_t empty = {0};
    *bank = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->kp) == 0u) ||
        (dpc_isfinite_f64(cfg->fundamental) == 0u) ||
        (dpc_isfinite_f64(cfg->out_min) == 0u) ||
        (dpc_isfinite_f64(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->count == 0u) || (cfg->count > DPC_PR_MAX_HARMONICS) ||
        (cfg->kp < 0.0) || (cfg->kp > 1.0e6) ||
        (cfg->fundamental <= 0.0) || (cfg->fundamental > 5.0e4) ||
        (cfg->out_min < -1.0e6) || (cfg->out_max > 1.0e6) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    dpc_pr_bank_f64_t temporary = {0};
    for (uint16_t i = 0u; i < cfg->count; ++i)
    {
        const dpc_pr_harmonic_f64_t *harmonic = &cfg->harmonic[i];
        if ((dpc_isfinite_f64(harmonic->kr) == 0u) ||
            (dpc_isfinite_f64(harmonic->bandwidth) == 0u))
        {
            return DPC_ERR_PARAM;
        }
        if ((harmonic->order == 0u) || (harmonic->order > 8u) ||
            (harmonic->kr < 0.0) || (harmonic->kr > 1.0e6) ||
            (harmonic->bandwidth <= 0.0))
        {
            return DPC_ERR_RANGE;
        }
        const dpc_f64_t omega = cfg->fundamental * (dpc_f64_t)harmonic->order;
        if ((omega > 5.0e4) || (harmonic->bandwidth > omega))
        {
            return DPC_ERR_RANGE;
        }
        const dpc_pr_cfg_f64_t section = {cfg->ts, 0.0, harmonic->kr,
                                           omega, harmonic->bandwidth,
                                           -1.0e6, 1.0e6};
        const dpc_status_t status = dpc_pr_init_f64(&temporary.resonator[i], &section);
        if (status != DPC_OK)
        {
            return status;
        }
    }
    temporary.cfg = *cfg;
    *bank = temporary;
    return DPC_OK;
}

dpc_status_t dpc_pr_bank_retune_f64(dpc_pr_bank_f64_t *bank, dpc_f64_t fundamental)
{
    if (bank == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (dpc_isfinite_f64(fundamental) == 0u)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_pr_bank_cfg_f64_t original = bank->cfg;
    dpc_pr_bank_cfg_f64_t new_cfg = original;
    new_cfg.fundamental = fundamental;
    dpc_pr_bank_f64_t temporary;
    const dpc_status_t status = dpc_pr_bank_init_f64(&temporary, &new_cfg);
    if (status == DPC_OK)
    {
        *bank = temporary;
    }
    return status;
}

dpc_f64_t dpc_pr_bank_run_f64(dpc_pr_bank_f64_t *bank, dpc_f64_t error)
{
    dpc_f64_t output = bank->cfg.kp * error;
    for (uint16_t i = 0u; i < bank->cfg.count; ++i)
    {
        output += dpc_pr_run_f64(&bank->resonator[i], error);
    }
    return (output > bank->cfg.out_max) ? bank->cfg.out_max :
           ((output < bank->cfg.out_min) ? bank->cfg.out_min : output);
}
