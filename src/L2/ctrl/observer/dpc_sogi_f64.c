/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_sogi_f32.c。 */
/** @file dpc_sogi_f64.c
 *  @brief 双线性 SOGI：同旧 SOGI-PLL 的离散系统，单独使用。
 */
#include "L2/ctrl/observer/dpc_sogi_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_sogi_init_f64(dpc_sogi_f64_t *sogi, const dpc_sogi_cfg_f64_t *cfg)
{
    if (sogi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sogi_f64_t empty = {0};
    *sogi = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->omega) == 0u) || (dpc_isfinite_f64(cfg->k) == 0u) ||
        (dpc_isfinite_f64(cfg->input_scale) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f64_t step = cfg->ts * cfg->omega;
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 1.0e-3) ||
        (cfg->omega <= 0.0) || (cfg->omega > 1000.0) ||
        (step > 0.5) || (cfg->k <= 0.0) || (cfg->k > 3.0) ||
        (cfg->input_scale <= 0.0) || (cfg->input_scale > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t q = 0.5 * step;
    const dpc_f64_t g = cfg->k * q;
    const dpc_f64_t q2 = q*q;
    const dpc_f64_t inv = 1.0/(1.0 + g + q2);
    sogi->aa = (1.0-g-q2)*inv;
    sogi->ab = -2.0*q*inv;
    sogi->ba = 2.0*q*inv;
    sogi->bb = (1.0+g-q2)*inv;
    sogi->au = g*inv;
    sogi->bu = g*q*inv;
    sogi->scale = cfg->input_scale;
    sogi->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_sogi_run_f64(dpc_sogi_f64_t *sogi, dpc_f64_t sample, dpc_ab_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    out->alpha = 0.0;
    out->beta = 0.0;
    if ((sogi == NULL) || (sogi->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f64_t input = sample*sogi->scale;
    if ((dpc_isfinite_f64(input) == 0u) || (input < -2.0) || (input > 2.0))
    {
        dpc_sogi_reset_f64(sogi);
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t summed = sogi->previous + input;
    const dpc_f64_t alpha = sogi->out.alpha;
    const dpc_f64_t beta = sogi->out.beta;
    sogi->out.alpha = sogi->aa*alpha + sogi->ab*beta + sogi->au*summed;
    sogi->out.beta = sogi->ba*alpha + sogi->bb*beta + sogi->bu*summed;
    sogi->previous = input;
    *out = sogi->out;
    return DPC_OK;
}
void dpc_sogi_reset_f64(dpc_sogi_f64_t *sogi)
{
    sogi->previous = 0.0;
    sogi->out.alpha = 0.0;
    sogi->out.beta = 0.0;
}
