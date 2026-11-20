/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_symcomp_f32.c
 *  @brief 对称分量：a = -1/2 + j sqrt(3)/2。
 */
#include "L1/dsp/dpc_symcomp_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static uint16_t dpc_symcomp_valid_f32(const dpc_symcomp_complex_f32_t *value)
{
    return (uint16_t)((value != NULL) && (dpc_isfinite_f32(value->re) != 0u) &&
                      (dpc_isfinite_f32(value->im) != 0u) &&
                      (value->re >= -1.0e6f) && (value->re <= 1.0e6f) &&
                      (value->im >= -1.0e6f) && (value->im <= 1.0e6f));
}

dpc_status_t dpc_symcomp_run_f32(const dpc_symcomp_complex_f32_t *a,
                                  const dpc_symcomp_complex_f32_t *b,
                                  const dpc_symcomp_complex_f32_t *c,
                                  dpc_symcomp_f32_t *result)
{
    if (result == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_symcomp_f32_t empty = {0};
    *result = empty;
    if ((dpc_symcomp_valid_f32(a) == 0u) ||
        (dpc_symcomp_valid_f32(b) == 0u) || (dpc_symcomp_valid_f32(c) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t beta = 0.8660254037844386f;
    const dpc_f32_t s_re = b->re + c->re;
    const dpc_f32_t d_re = b->re - c->re;
    const dpc_f32_t s_im = b->im + c->im;
    const dpc_f32_t d_im = b->im - c->im;
    result->zero.re = (a->re + s_re) / 3.0f;
    result->zero.im = (a->im + s_im) / 3.0f;
    result->positive.re = (a->re - 0.5f * s_re - beta * d_im) / 3.0f;
    result->positive.im = (a->im - 0.5f * s_im + beta * d_re) / 3.0f;
    result->negative.re = (a->re - 0.5f * s_re + beta * d_im) / 3.0f;
    result->negative.im = (a->im - 0.5f * s_im - beta * d_re) / 3.0f;
    return DPC_OK;
}
