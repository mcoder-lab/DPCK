/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_sinegen_f32.c。 */
/** @file dpc_sinegen_f64.c
 *  @brief 有界相位正弦发生器。
 */
#include "L2/ctrl/ref/dpc_sinegen_f64.h"
#include "L1/math/dpc_const_f64.h"
#include "L1/math/dpc_trig_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_sinegen_init_f64(dpc_sinegen_f64_t *gen, dpc_f64_t frequency,
                                   dpc_f64_t ts, dpc_f64_t amplitude, dpc_f64_t offset)
{
    if (gen == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sinegen_f64_t empty = {0};
    *gen = empty;
    if ((dpc_isfinite_f64(frequency) == 0u) || (dpc_isfinite_f64(ts) == 0u) ||
        (dpc_isfinite_f64(amplitude) == 0u) || (dpc_isfinite_f64(offset) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < 1.0e-6) || (ts > 1.0) || (amplitude < 0.0) ||
        (amplitude > 1.0e6) || (offset < -1.0e6) || (offset > 1.0e6) ||
        (frequency < -1.0e5) || (frequency > 1.0e5) ||
        (frequency * ts < -0.5) || (frequency * ts > 0.5))
    {
        return DPC_ERR_RANGE;
    }
    gen->increment = DPC_TWO_PI_F64 * (frequency * ts);
    gen->amplitude = amplitude;
    gen->offset = offset;
    return DPC_OK;
}

dpc_status_t dpc_sinegen_reset_f64(dpc_sinegen_f64_t *gen, dpc_f64_t phase)
{
    if (gen == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f64(phase) == 0u) || (phase < 0.0) || (phase >= DPC_TWO_PI_F64))
    {
        return DPC_ERR_RANGE;
    }
    gen->phase = phase;
    return DPC_OK;
}

dpc_f64_t dpc_sinegen_run_f64(dpc_sinegen_f64_t *gen)
{
    dpc_sincos_f64_t sc;
    dpc_trig_sincos_f64(gen->phase, &sc);
    const dpc_f64_t output = gen->offset + gen->amplitude * sc.sin;
    gen->phase += gen->increment;
    if (gen->phase >= DPC_TWO_PI_F64)
    {
        gen->phase -= DPC_TWO_PI_F64;
    }
    if (gen->phase < 0.0)
    {
        gen->phase += DPC_TWO_PI_F64;
    }
    return output;
}
