/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_thd_f32.c。 */
/** @file dpc_thd_f64.c
 *  @brief 同步谐波 Goertzel 累积与 THD 读取。
 */
#include "L2/pe/measure/dpc_thd_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_math_backend_f64.h"
#include <stddef.h>

dpc_status_t dpc_thd_init_f64(dpc_thd_f64_t *thd, uint16_t window, uint16_t order)
{
    if (thd == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_thd_f64_t empty = {0};
    *thd = empty;
    if ((window < 32u) || (window > 256u) ||
        (order < 2u) || (order > DPC_THD_MAX_HARMONICS) ||
        (order >= window/2u))
    {
        return DPC_ERR_RANGE;
    }
    for (uint16_t i = 0u; i < order; ++i)
    {
        const dpc_status_t status = dpc_goertzel_init_f64(&thd->harmonic[i], window, (uint16_t)(i+1u));
        if (status != DPC_OK)
        {
            return status;
        }
    }
    thd->window = window;
    thd->order = order;
    return DPC_OK;
}

dpc_status_t dpc_thd_push_f64(dpc_thd_f64_t *thd, dpc_f64_t sample)
{
    if ((thd == NULL) || (thd->window < 32u) || (thd->count >= thd->window))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(sample) == 0u) || (sample < -1000.0) || (sample > 1000.0))
    {
        return DPC_ERR_RANGE;
    }
    for (uint16_t i = 0u; i < thd->order; ++i)
    {
        const dpc_status_t status = dpc_goertzel_push_f64(&thd->harmonic[i], sample);
        if (status != DPC_OK)
        {
            return status;
        }
    }
    ++thd->count;
    return DPC_OK;
}

dpc_status_t dpc_thd_read_f64(const dpc_thd_f64_t *thd, dpc_f64_t *ratio)
{
    if (ratio == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *ratio = 0.0;
    if ((thd == NULL) || (thd->window < 32u) || (thd->count != thd->window))
    {
        return DPC_ERR_STATE;
    }
    dpc_f64_t base = 0.0;
    dpc_f64_t harmonics = 0.0;
    for (uint16_t i = 0u; i < thd->order; ++i)
    {
        dpc_f64_t re = 0.0;
        dpc_f64_t im = 0.0;
        if (dpc_goertzel_result_f64(&thd->harmonic[i], &re, &im) != DPC_OK)
        {
            return DPC_ERR_STATE;
        }
        const dpc_f64_t square = re * re + im * im;
        if (i == 0u)
        {
            base = square;
        }
        else
        {
            harmonics += square;
        }
    }
    if (base <= 1.0e-8)
    {
        return DPC_ERR_NUMERIC;
    }
    *ratio = dpc_port_sqrt_fast_f64(harmonics / base);
    return DPC_OK;
}

void dpc_thd_reset_f64(dpc_thd_f64_t *thd)
{
    for (uint16_t i = 0u; i < thd->order; ++i)
    {
        dpc_goertzel_reset_f64(&thd->harmonic[i]);
    }
    thd->count = 0u;
}
