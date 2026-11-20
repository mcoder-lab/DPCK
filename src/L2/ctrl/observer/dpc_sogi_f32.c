/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_sogi_f32.c
 *  @brief 双线性 SOGI：同旧 SOGI-PLL 的离散系统，单独使用。
 */
#include "L2/ctrl/observer/dpc_sogi_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_sogi_init_f32(dpc_sogi_f32_t *sogi, const dpc_sogi_cfg_f32_t *cfg)
{
    if (sogi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sogi_f32_t empty = {0};
    *sogi = empty;
    if ((cfg == NULL) || (dpc_isfinite_f32(cfg->ts) == 0u) ||
        (dpc_isfinite_f32(cfg->omega) == 0u) || (dpc_isfinite_f32(cfg->k) == 0u) ||
        (dpc_isfinite_f32(cfg->input_scale) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t step = cfg->ts * cfg->omega;
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) ||
        (cfg->omega <= 0.0f) || (cfg->omega > 1000.0f) ||
        (step > 0.5f) || (cfg->k <= 0.0f) || (cfg->k > 3.0f) ||
        (cfg->input_scale <= 0.0f) || (cfg->input_scale > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t q = 0.5f * step;
    const dpc_f32_t g = cfg->k * q;
    const dpc_f32_t q2 = q*q;
    const dpc_f32_t inv = 1.0f/(1.0f + g + q2);
    sogi->aa = (1.0f-g-q2)*inv;
    sogi->ab = -2.0f*q*inv;
    sogi->ba = 2.0f*q*inv;
    sogi->bb = (1.0f+g-q2)*inv;
    sogi->au = g*inv;
    sogi->bu = g*q*inv;
    sogi->scale = cfg->input_scale;
    sogi->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_sogi_run_f32(dpc_sogi_f32_t *sogi, dpc_f32_t sample, dpc_ab_f32_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    out->alpha = 0.0f;
    out->beta = 0.0f;
    if ((sogi == NULL) || (sogi->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f32_t input = sample*sogi->scale;
    if ((dpc_isfinite_f32(input) == 0u) || (input < -2.0f) || (input > 2.0f))
    {
        dpc_sogi_reset_f32(sogi);
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t summed = sogi->previous + input;
    const dpc_f32_t alpha = sogi->out.alpha;
    const dpc_f32_t beta = sogi->out.beta;
    sogi->out.alpha = sogi->aa*alpha + sogi->ab*beta + sogi->au*summed;
    sogi->out.beta = sogi->ba*alpha + sogi->bb*beta + sogi->bu*summed;
    sogi->previous = input;
    *out = sogi->out;
    return DPC_OK;
}
void dpc_sogi_reset_f32(dpc_sogi_f32_t *sogi)
{
    sogi->previous = 0.0f;
    sogi->out.alpha = 0.0f;
    sogi->out.beta = 0.0f;
}
