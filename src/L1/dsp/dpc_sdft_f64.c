/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_sdft_f32.c。 */
/** @file dpc_sdft_f64.c
 *  @brief 最新样本相位为零的滑动频率递推。
 */
#include "L1/dsp/dpc_sdft_f64.h"
#include "L1/math/dpc_const_f64.h"
#include "L1/math/dpc_trig_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

dpc_status_t dpc_sdft_init_f64(dpc_sdft_f64_t *sdft, uint16_t window, uint16_t bin)
{
    if (sdft == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sdft_f64_t empty = {0};
    *sdft = empty;
    if ((window < 4u) || (window > DPC_SDFT_MAX_WINDOW) || (bin > window / 2u))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t omega = DPC_TWO_PI_F64 * (dpc_f64_t)bin / (dpc_f64_t)window;
    dpc_sincos_f64_t sc;
    dpc_trig_sincos_f64(omega, &sc);
    sdft->cos_omega = sc.cos;
    sdft->sin_omega = sc.sin;
    sdft->window = window;
    return DPC_OK;
}

dpc_status_t dpc_sdft_push_f64(dpc_sdft_f64_t *sdft, dpc_f64_t sample)
{
    if ((sdft == NULL) || (sdft->window < 4u) || (sdft->window > DPC_SDFT_MAX_WINDOW))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f64(sample) == 0u) || (sample > 1000.0) || (sample < -1000.0))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t previous = sdft->ring[sdft->next];
    const dpc_f64_t re = sdft->real;
    const dpc_f64_t im = sdft->imag;
    sdft->real = dpc_flush_tiny_f64(sdft->cos_omega * re + sdft->sin_omega * im +
                                    sample - previous);
    sdft->imag = dpc_flush_tiny_f64(sdft->cos_omega * im - sdft->sin_omega * re);
    sdft->ring[sdft->next] = sample;
    ++sdft->next;
    if (sdft->next >= sdft->window)
    {
        sdft->next = 0u;
    }
    if (sdft->filled < sdft->window)
    {
        ++sdft->filled;
    }
    return DPC_OK;
}

dpc_status_t dpc_sdft_rebase_f64(dpc_sdft_f64_t *sdft)
{
    if ((sdft == NULL) || (sdft->window < 4u) || (sdft->window > DPC_SDFT_MAX_WINDOW))
    {
        return DPC_ERR_PARAM;
    }
    dpc_f64_t re = 0.0;
    dpc_f64_t im = 0.0;
    dpc_f64_t wr = 1.0;
    dpc_f64_t wi = 0.0;
    for (uint16_t lag = 0u; lag < sdft->filled; ++lag)
    {
        const uint32_t offset = (uint32_t)sdft->next + (uint32_t)sdft->window - 1u - (uint32_t)lag;
        const uint16_t index = (uint16_t)(offset % (uint32_t)sdft->window);
        const dpc_f64_t value = sdft->ring[index];
        re += value * wr;
        im += value * wi;
        const dpc_f64_t next_wr = wr * sdft->cos_omega + wi * sdft->sin_omega;
        wi = wi * sdft->cos_omega - wr * sdft->sin_omega;
        wr = next_wr;
    }
    sdft->real = dpc_flush_tiny_f64(re);
    sdft->imag = dpc_flush_tiny_f64(im);
    return DPC_OK;
}
