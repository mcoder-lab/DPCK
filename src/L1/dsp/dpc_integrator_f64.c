/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_integrator_f32.c。 */
/** @file dpc_integrator_f64.c
 *  @brief 有界离散积分器。
 */
#include "L1/dsp/dpc_integrator_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_integrator_init_f64(dpc_integrator_f64_t *integrator,
                                      dpc_f64_t ts, dpc_f64_t lower, dpc_f64_t upper,
                                      uint16_t method, uint16_t mode)
{
    if (integrator == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_integrator_f64_t empty = {0};
    *integrator = empty;
    if ((dpc_isfinite_f64(ts) == 0u) || (dpc_isfinite_f64(lower) == 0u) ||
        (dpc_isfinite_f64(upper) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < DBL_MIN) || (lower >= upper) ||
        ((method != DPC_INTEGRATOR_EULER) && (method != DPC_INTEGRATOR_TUSTIN)) ||
        ((mode != DPC_INTEGRATOR_SAT) && (mode != DPC_INTEGRATOR_WRAP)) ||
        (lower < -1.0e6) || (upper > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    integrator->ts = ts;
    integrator->min = lower;
    integrator->max = upper;
    integrator->state = (lower > 0.0) ? lower : ((upper < 0.0) ? upper : 0.0);
    integrator->method = method;
    integrator->mode = mode;
    return DPC_OK;
}

dpc_f64_t dpc_integrator_run_f64(dpc_integrator_f64_t *integrator, dpc_f64_t input)
{
    const dpc_f64_t x = (integrator->method == DPC_INTEGRATOR_TUSTIN) ?
                         (input + integrator->previous) * 0.5 : input;
    dpc_f64_t y = integrator->state + integrator->ts * x;
    integrator->previous = input;
    if (integrator->mode == DPC_INTEGRATOR_WRAP)
    {
        const dpc_f64_t period = integrator->max - integrator->min;
        if (y >= integrator->max)
        {
            y -= period;
        }
        if (y < integrator->min)
        {
            y += period;
        }
    }
    else
    {
        y = (y > integrator->max) ? integrator->max :
            ((y < integrator->min) ? integrator->min : y);
    }
    integrator->state = dpc_flush_tiny_f64(y);
    return integrator->state;
}

void dpc_integrator_reset_f64(dpc_integrator_f64_t *integrator, dpc_f64_t state)
{
    integrator->state = state;
    integrator->previous = 0.0;
}
