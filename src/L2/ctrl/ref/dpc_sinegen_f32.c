/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_sinegen_f32.c
 *  @brief 有界相位正弦发生器。
 */
#include "L2/ctrl/ref/dpc_sinegen_f32.h"
#include "L1/math/dpc_const_f32.h"
#include "L1/math/dpc_trig_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_sinegen_init_f32(dpc_sinegen_f32_t *gen, dpc_f32_t frequency,
                                   dpc_f32_t ts, dpc_f32_t amplitude, dpc_f32_t offset)
{
    if (gen == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sinegen_f32_t empty = {0};
    *gen = empty;
    if ((dpc_isfinite_f32(frequency) == 0u) || (dpc_isfinite_f32(ts) == 0u) ||
        (dpc_isfinite_f32(amplitude) == 0u) || (dpc_isfinite_f32(offset) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < 1.0e-6f) || (ts > 1.0f) || (amplitude < 0.0f) ||
        (amplitude > 1.0e6f) || (offset < -1.0e6f) || (offset > 1.0e6f) ||
        (frequency < -1.0e5f) || (frequency > 1.0e5f) ||
        (frequency * ts < -0.5f) || (frequency * ts > 0.5f))
    {
        return DPC_ERR_RANGE;
    }
    gen->increment = DPC_TWO_PI_F32 * (frequency * ts);
    gen->amplitude = amplitude;
    gen->offset = offset;
    return DPC_OK;
}

dpc_status_t dpc_sinegen_reset_f32(dpc_sinegen_f32_t *gen, dpc_f32_t phase)
{
    if (gen == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f32(phase) == 0u) || (phase < 0.0f) || (phase >= DPC_TWO_PI_F32))
    {
        return DPC_ERR_RANGE;
    }
    gen->phase = phase;
    return DPC_OK;
}

dpc_f32_t dpc_sinegen_run_f32(dpc_sinegen_f32_t *gen)
{
    dpc_sincos_f32_t sc;
    dpc_trig_sincos_f32(gen->phase, &sc);
    const dpc_f32_t output = gen->offset + gen->amplitude * sc.sin;
    gen->phase += gen->increment;
    if (gen->phase >= DPC_TWO_PI_F32)
    {
        gen->phase -= DPC_TWO_PI_F32;
    }
    if (gen->phase < 0.0f)
    {
        gen->phase += DPC_TWO_PI_F32;
    }
    return output;
}
