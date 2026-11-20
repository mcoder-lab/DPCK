/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_poly_f32.c。 */
/** @file dpc_poly_f64.c
 *  @brief 有限参数校验后的 Horner 求值。
 */
#include "L1/math/dpc_poly_f64.h"
#include "L0/core/dpc_finite.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_poly_init_f64(dpc_poly_f64_t *poly, const dpc_f64_t *coeff, uint16_t count)
{
    if (poly == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_poly_f64_t empty = {0};
    *poly = empty;
    if (coeff == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((count == 0u) || (count > DPC_POLY_MAX_COEFF_F64))
    {
        return DPC_ERR_RANGE;
    }
    for (uint16_t index = 0u; index < count; ++index)
    {
        if ((dpc_isfinite_f64(coeff[index]) == 0u) ||
            (coeff[index] < -1.0e6) || (coeff[index] > 1.0e6))
        {
            return DPC_ERR_RANGE;
        }
    }
    poly->coeff = coeff;
    poly->count = count;
    return DPC_OK;
}

dpc_status_t dpc_poly_eval_f64(const dpc_poly_f64_t *poly, dpc_f64_t x, dpc_f64_t *result)
{
    if (result == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *result = 0.0;
    if ((poly == NULL) || (poly->coeff == NULL) ||
        (dpc_isfinite_f64(x) == 0u) || (x < -1000.0) || (x > 1000.0))
    {
        return DPC_ERR_PARAM;
    }
    if ((poly->count == 0u) || (poly->count > DPC_POLY_MAX_COEFF_F64))
    {
        return DPC_ERR_RANGE;
    }
    dpc_f64_t accumulator = poly->coeff[poly->count - 1u];
    for (uint32_t index = (uint32_t)poly->count - 1u; index > 0u; --index)
    {
        /* 已限制 |x|<=1000；在当前精度的浮点乘法前检查避免溢出陷阱。 */
        const dpc_f64_t ax = (x < 0.0) ? -x : x;
        const dpc_f64_t aa = (accumulator < 0.0) ? -accumulator : accumulator;
        if ((ax > 1.0) && (aa > (0.5 * DBL_MAX) / ax))
        {
            return DPC_ERR_RANGE;
        }
        accumulator = accumulator * x;
        /* 系数至多 1e6；|x|>1 已把乘积限制在 0.5 DBL_MAX。
         * |x|<=1 时至多 16 项，绝对和上限 16e6，因此累加不溢出。
         */
        accumulator += poly->coeff[index - 1u];
    }
    *result = accumulator;
    return DPC_OK;
}
