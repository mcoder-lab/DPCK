/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_goertzel_f32.c。 */
/** @file dpc_goertzel_f64.c
 *  @brief 固定窗单频 Goertzel 幅相递推。
 */
#include "L1/dsp/dpc_goertzel_f64.h"
#include "L1/math/dpc_const_f64.h"
#include "L1/math/dpc_trig_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

dpc_status_t dpc_goertzel_init_f64(dpc_goertzel_f64_t *dsp, uint16_t window, uint16_t bin)
{
    if (dsp == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_goertzel_f64_t empty = {0};
    *dsp = empty;
    if ((window < 4u) || (window > DPC_GOERTZEL_MAX_WINDOW) || (bin > window / 2u))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t omega = DPC_TWO_PI_F64 * (dpc_f64_t)bin / (dpc_f64_t)window;
    dpc_sincos_f64_t sc;
    dpc_trig_sincos_f64(omega, &sc);
    dsp->coefficient = 2.0 * sc.cos;
    dsp->cos_omega = sc.cos;
    dsp->sin_omega = sc.sin;
    dsp->window = window;
    return DPC_OK;
}

dpc_status_t dpc_goertzel_push_f64(dpc_goertzel_f64_t *dsp, dpc_f64_t sample)
{
    if ((dsp == NULL) || (dsp->window < 4u) || (dsp->count >= dsp->window))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(sample) == 0u) || (sample > 1000.0) || (sample < -1000.0))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t next = sample + dsp->coefficient * dsp->q1 - dsp->q2;
    dsp->q2 = dsp->q1;
    dsp->q1 = dpc_flush_tiny_f64(next);
    ++dsp->count;
    return DPC_OK;
}

dpc_status_t dpc_goertzel_result_f64(const dpc_goertzel_f64_t *dsp,
                                      dpc_f64_t *real, dpc_f64_t *imag)
{
    if ((real == NULL) || (imag == NULL))
    {
        return DPC_ERR_PARAM;
    }
    *real = 0.0;
    *imag = 0.0;
    if ((dsp == NULL) || (dsp->window < 4u) || (dsp->count != dsp->window))
    {
        return DPC_ERR_STATE;
    }
    *real = dsp->q1 - dsp->cos_omega * dsp->q2;
    /* 与 SDFT 对齐：最新样本为相位零，DFT 使用负指数。 */
    *imag = -dsp->sin_omega * dsp->q2;
    return DPC_OK;
}

void dpc_goertzel_reset_f64(dpc_goertzel_f64_t *dsp)
{
    dsp->q1 = 0.0;
    dsp->q2 = 0.0;
    dsp->count = 0u;
}
