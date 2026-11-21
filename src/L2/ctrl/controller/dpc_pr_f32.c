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
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->kp < 0.0f) || (cfg->kp > 1.0e6f) || (cfg->kr < 0.0f) ||
        (cfg->kr > 1.0e6f) || (cfg->omega <= 0.0f) || (cfg->omega > 5.0e4f) || (cfg->bandwidth <= 0.0f) ||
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
dpc_status_t dpc_pr_retune_f32(dpc_pr_f32_t *pr, const dpc_pr_cfg_f32_t *cfg)
{
    return dpc_pr_init_f32(pr, cfg);
}

dpc_status_t dpc_pr_update_cfg_f32(dpc_pr_f32_t *pr, const dpc_pr_cfg_f32_t *cfg)
{
    if (pr == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_pr_f32_t checked;
    const dpc_status_t status = dpc_pr_init_f32(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    return dpc_2p2z_update_cfg_f32(&pr->core, &checked.core.cfg);
}

dpc_status_t dpc_pr_bank_init_f32(dpc_pr_bank_f32_t *bank,
                                   const dpc_pr_bank_cfg_f32_t *cfg)
{
    if (bank == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_pr_bank_f32_t empty = {0};
    *bank = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->ts) == 0u) ||
        (dpc_isfinite_f32(cfg->kp) == 0u) ||
        (dpc_isfinite_f32(cfg->fundamental) == 0u) ||
        (dpc_isfinite_f32(cfg->out_min) == 0u) ||
        (dpc_isfinite_f32(cfg->out_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->count == 0u) || (cfg->count > DPC_PR_MAX_HARMONICS) ||
        (cfg->kp < 0.0f) || (cfg->kp > 1.0e6f) ||
        (cfg->fundamental <= 0.0f) || (cfg->fundamental > 5.0e4f) ||
        (cfg->out_min < -1.0e6f) || (cfg->out_max > 1.0e6f) ||
        (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }
    dpc_pr_bank_f32_t temporary = {0};
    for (uint16_t i = 0u; i < cfg->count; ++i)
    {
        const dpc_pr_harmonic_f32_t *harmonic = &cfg->harmonic[i];
        if ((dpc_isfinite_f32(harmonic->kr) == 0u) ||
            (dpc_isfinite_f32(harmonic->bandwidth) == 0u))
        {
            return DPC_ERR_PARAM;
        }
        if ((harmonic->order == 0u) || (harmonic->order > 8u) ||
            (harmonic->kr < 0.0f) || (harmonic->kr > 1.0e6f) ||
            (harmonic->bandwidth <= 0.0f))
        {
            return DPC_ERR_RANGE;
        }
        const dpc_f32_t omega = cfg->fundamental * (dpc_f32_t)harmonic->order;
        if ((omega > 5.0e4f) || (harmonic->bandwidth > omega))
        {
            return DPC_ERR_RANGE;
        }
        const dpc_pr_cfg_f32_t section = {cfg->ts, 0.0f, harmonic->kr,
                                           omega, harmonic->bandwidth,
                                           -1.0e6f, 1.0e6f};
        const dpc_status_t status = dpc_pr_init_f32(&temporary.resonator[i], &section);
        if (status != DPC_OK)
        {
            return status;
        }
    }
    temporary.cfg = *cfg;
    *bank = temporary;
    return DPC_OK;
}

dpc_status_t dpc_pr_bank_retune_f32(dpc_pr_bank_f32_t *bank, dpc_f32_t fundamental)
{
    if (bank == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (dpc_isfinite_f32(fundamental) == 0u)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_pr_bank_cfg_f32_t original = bank->cfg;
    dpc_pr_bank_cfg_f32_t new_cfg = original;
    new_cfg.fundamental = fundamental;
    dpc_pr_bank_f32_t temporary;
    const dpc_status_t status = dpc_pr_bank_init_f32(&temporary, &new_cfg);
    if (status == DPC_OK)
    {
        *bank = temporary;
    }
    return status;
}

dpc_f32_t dpc_pr_bank_run_f32(dpc_pr_bank_f32_t *bank, dpc_f32_t error)
{
    dpc_f32_t output = bank->cfg.kp * error;
    for (uint16_t i = 0u; i < bank->cfg.count; ++i)
    {
        output += dpc_pr_run_f32(&bank->resonator[i], error);
    }
    return (output > bank->cfg.out_max) ? bank->cfg.out_max :
           ((output < bank->cfg.out_min) ? bank->cfg.out_min : output);
}
