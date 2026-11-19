/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_sogi_pll_f32.c。 */
/** @file dpc_sogi_pll_f64.c
 *  @brief SOGI 两状态双线性变换系数预计算。
 */
#include "L2/ctrl/observer/dpc_sogi_pll_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_sogi_pll_init_f64(dpc_sogi_pll_f64_t *sogi, const dpc_sogi_pll_cfg_f64_t *cfg)
{
    if (sogi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sogi_pll_f64_t empty = {0};
    *sogi                          = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->k) || !dpc_isfinite_f64(cfg->input_scale))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->k <= 0.0) || (cfg->k > 3.0) || (cfg->input_scale <= 0.0) || (cfg->input_scale > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_status_t status = dpc_srf_pll_init_f64(&sogi->pll, &cfg->srf);
    if (status != DPC_OK)
    {
        return status;
    }
    const dpc_f64_t cycle = cfg->srf.ts * cfg->srf.omega_nom;
    if (cycle > 0.5)
    {
        *sogi = empty;
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t q   = cycle * 0.5;
    const dpc_f64_t g   = cfg->k * q;
    const dpc_f64_t q2  = q * q;
    const dpc_f64_t inv = 1.0 / (1.0 + g + q2);
    sogi->aa            = (1.0 - g - q2) * inv;
    sogi->ab            = -2.0 * q * inv;
    sogi->ba            = 2.0 * q * inv;
    sogi->bb            = (1.0 + g - q2) * inv;
    sogi->au            = g * inv;
    sogi->bu            = g * q * inv;
    sogi->scale         = cfg->input_scale;
    return DPC_OK;
}
