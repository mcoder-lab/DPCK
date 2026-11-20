/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_fra_f32.c。 */
/** @file dpc_fra_f64.c
 *  @brief FRA 振荡器初始化及同步检波增益读出。
 */
#include "L2/ctrl/observer/dpc_fra_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_fra_init_f64(dpc_fra_f64_t *fra, const dpc_fra_cfg_f64_t *cfg)
{
    if (fra == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_fra_f64_t empty = {0};
    *fra                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->amplitude))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->amplitude <= 0.0) || (cfg->amplitude > 10000.0) || (cfg->samples_per_cycle < 16u) ||
        (cfg->samples_per_cycle > 4096u) || (cfg->cycles == 0u) || (cfg->cycles > 256u))
    {
        return DPC_ERR_RANGE;
    }
    dpc_sincos_f64_t step;
    const dpc_f64_t  angle = DPC_M_TWO_PI_F64 / (dpc_f64_t)cfg->samples_per_cycle;
    dpc_trig_sincos_f64(angle, &step);
    fra->amplitude = cfg->amplitude;
    fra->sin_step  = step.sin;
    fra->cos_step  = step.cos;
    fra->cosine    = 1.0;
    fra->total     = cfg->samples_per_cycle * cfg->cycles;
    fra->inv_scale = 2.0 / ((dpc_f64_t)fra->total * cfg->amplitude);
    fra->ready     = 1u;
    return DPC_OK;
}

dpc_status_t dpc_fra_finish_f64(const dpc_fra_f64_t *fra, dpc_fra_result_f64_t *result)
{
    if ((fra == NULL) || (result == NULL))
    {
        return DPC_ERR_PARAM;
    }
    result->real = 0.0;
    result->imag = 0.0;
    if ((fra->ready == 0u) || (fra->count != fra->total))
    {
        return DPC_ERR_STATE;
    }
    result->real = fra->response_sin * fra->inv_scale;
    result->imag = fra->response_cos * fra->inv_scale;
    if (!dpc_isfinite_f64(result->real) || !dpc_isfinite_f64(result->imag))
    {
        result->real = 0.0;
        result->imag = 0.0;
        return DPC_ERR_NUMERIC;
    }
    return DPC_OK;
}

void dpc_fra_reset_f64(dpc_fra_f64_t *fra)
{
    fra->sine = 0.0;
    fra->cosine = 1.0;
    fra->response_sin = 0.0;
    fra->response_cos = 0.0;
    fra->count = 0u;
}
dpc_status_t dpc_fra_sample_checked_f64(dpc_fra_f64_t *fra,
                                         dpc_f64_t measured, uint16_t *done)
{
    if (done == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *done = 0u;
    if ((fra == NULL) || (fra->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(measured) == 0u) ||
        (measured > 1.0e4) || (measured < -1.0e4))
    {
        dpc_fra_reset_f64(fra);
        return DPC_ERR_RANGE;
    }
    *done = (uint16_t)dpc_fra_sample_f64(fra, measured);
    return DPC_OK;
}
