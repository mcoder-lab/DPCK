/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_symcomp_f32.c。 */
/** @file dpc_symcomp_f64.c
 *  @brief 对称分量：a = -1/2 + j sqrt(3)/2。
 */
#include "L1/dsp/dpc_symcomp_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static uint16_t dpc_symcomp_valid_f64(const dpc_symcomp_complex_f64_t *value)
{
    return (uint16_t)((value != NULL) && (dpc_isfinite_f64(value->re) != 0u) &&
                      (dpc_isfinite_f64(value->im) != 0u) &&
                      (value->re >= -1.0e6) && (value->re <= 1.0e6) &&
                      (value->im >= -1.0e6) && (value->im <= 1.0e6));
}

dpc_status_t dpc_symcomp_run_f64(const dpc_symcomp_complex_f64_t *a,
                                  const dpc_symcomp_complex_f64_t *b,
                                  const dpc_symcomp_complex_f64_t *c,
                                  dpc_symcomp_f64_t *result)
{
    if (result == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_symcomp_f64_t empty = {0};
    *result = empty;
    if ((dpc_symcomp_valid_f64(a) == 0u) ||
        (dpc_symcomp_valid_f64(b) == 0u) || (dpc_symcomp_valid_f64(c) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    const dpc_f64_t beta = 0.8660254037844386;
    const dpc_f64_t s_re = b->re + c->re;
    const dpc_f64_t d_re = b->re - c->re;
    const dpc_f64_t s_im = b->im + c->im;
    const dpc_f64_t d_im = b->im - c->im;
    result->zero.re = (a->re + s_re) / 3.0;
    result->zero.im = (a->im + s_im) / 3.0;
    result->positive.re = (a->re - 0.5 * s_re - beta * d_im) / 3.0;
    result->positive.im = (a->im - 0.5 * s_im + beta * d_re) / 3.0;
    result->negative.re = (a->re - 0.5 * s_re + beta * d_im) / 3.0;
    result->negative.im = (a->im - 0.5 * s_im - beta * d_re) / 3.0;
    return DPC_OK;
}
