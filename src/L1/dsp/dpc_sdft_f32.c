/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_sdft_f32.c
 *  @brief 最新样本相位为零的滑动频率递推。
 */
#include "L1/dsp/dpc_sdft_f32.h"
#include "L1/math/dpc_const_f32.h"
#include "L1/math/dpc_trig_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

dpc_status_t dpc_sdft_init_f32(dpc_sdft_f32_t *sdft, uint16_t window, uint16_t bin)
{
    if (sdft == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_sdft_f32_t empty = {0};
    *sdft = empty;
    if ((window < 4u) || (window > DPC_SDFT_MAX_WINDOW) || (bin > window / 2u))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t omega = DPC_TWO_PI_F32 * (dpc_f32_t)bin / (dpc_f32_t)window;
    dpc_sincos_f32_t sc;
    dpc_trig_sincos_f32(omega, &sc);
    sdft->cos_omega = sc.cos;
    sdft->sin_omega = sc.sin;
    sdft->window = window;
    return DPC_OK;
}

dpc_status_t dpc_sdft_push_f32(dpc_sdft_f32_t *sdft, dpc_f32_t sample)
{
    if ((sdft == NULL) || (sdft->window < 4u) || (sdft->window > DPC_SDFT_MAX_WINDOW))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f32(sample) == 0u) || (sample > 1000.0f) || (sample < -1000.0f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t previous = sdft->ring[sdft->next];
    const dpc_f32_t re = sdft->real;
    const dpc_f32_t im = sdft->imag;
    sdft->real = dpc_flush_tiny_f32(sdft->cos_omega * re + sdft->sin_omega * im +
                                    sample - previous);
    sdft->imag = dpc_flush_tiny_f32(sdft->cos_omega * im - sdft->sin_omega * re);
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

dpc_status_t dpc_sdft_rebase_f32(dpc_sdft_f32_t *sdft)
{
    if ((sdft == NULL) || (sdft->window < 4u) || (sdft->window > DPC_SDFT_MAX_WINDOW))
    {
        return DPC_ERR_PARAM;
    }
    dpc_f32_t re = 0.0f;
    dpc_f32_t im = 0.0f;
    dpc_f32_t wr = 1.0f;
    dpc_f32_t wi = 0.0f;
    for (uint16_t lag = 0u; lag < sdft->filled; ++lag)
    {
        const uint32_t offset = (uint32_t)sdft->next + (uint32_t)sdft->window - 1u - (uint32_t)lag;
        const uint16_t index = (uint16_t)(offset % (uint32_t)sdft->window);
        const dpc_f32_t value = sdft->ring[index];
        re += value * wr;
        im += value * wi;
        const dpc_f32_t next_wr = wr * sdft->cos_omega + wi * sdft->sin_omega;
        wi = wi * sdft->cos_omega - wr * sdft->sin_omega;
        wr = next_wr;
    }
    sdft->real = dpc_flush_tiny_f32(re);
    sdft->imag = dpc_flush_tiny_f32(im);
    return DPC_OK;
}
