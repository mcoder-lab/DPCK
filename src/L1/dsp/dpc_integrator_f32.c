/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_integrator_f32.c
 *  @brief 有界离散积分器。
 */
#include "L1/dsp/dpc_integrator_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_integrator_init_f32(dpc_integrator_f32_t *integrator,
                                      dpc_f32_t ts, dpc_f32_t lower, dpc_f32_t upper,
                                      uint16_t method, uint16_t mode)
{
    if (integrator == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_integrator_f32_t empty = {0};
    *integrator = empty;
    if ((dpc_isfinite_f32(ts) == 0u) || (dpc_isfinite_f32(lower) == 0u) ||
        (dpc_isfinite_f32(upper) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < FLT_MIN) || (lower >= upper) ||
        ((method != DPC_INTEGRATOR_EULER) && (method != DPC_INTEGRATOR_TUSTIN)) ||
        ((mode != DPC_INTEGRATOR_SAT) && (mode != DPC_INTEGRATOR_WRAP)) ||
        (lower < -1.0e6f) || (upper > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    integrator->ts = ts;
    integrator->min = lower;
    integrator->max = upper;
    integrator->state = (lower > 0.0f) ? lower : ((upper < 0.0f) ? upper : 0.0f);
    integrator->method = method;
    integrator->mode = mode;
    return DPC_OK;
}

dpc_f32_t dpc_integrator_run_f32(dpc_integrator_f32_t *integrator, dpc_f32_t input)
{
    const dpc_f32_t x = (integrator->method == DPC_INTEGRATOR_TUSTIN) ?
                         (input + integrator->previous) * 0.5f : input;
    dpc_f32_t y = integrator->state + integrator->ts * x;
    integrator->previous = input;
    if (integrator->mode == DPC_INTEGRATOR_WRAP)
    {
        const dpc_f32_t period = integrator->max - integrator->min;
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
    integrator->state = dpc_flush_tiny_f32(y);
    return integrator->state;
}

void dpc_integrator_reset_f32(dpc_integrator_f32_t *integrator, dpc_f32_t state)
{
    integrator->state = state;
    integrator->previous = 0.0f;
}
