/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_matrix_f32.c。 */
/** @file dpc_matrix_f64.c
 *  @brief 固定尺寸行优先矩阵原语。
 */
#include "L1/math/dpc_matrix_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static uint16_t dpc_matrix_valid_f64(const dpc_matrix_f64_t *matrix)
{
    if ((matrix == NULL) || (matrix->size < 2u) || (matrix->size > 4u))
    {
        return 0u;
    }
    const uint16_t n = matrix->size;
    for (uint16_t i = 0u; i < n * n; ++i)
    {
        const dpc_f64_t value = matrix->values[i];
        if ((dpc_isfinite_f64(value) == 0u) ||
            (value > DPC_MATRIX_MAX_VALUE_F64) || (value < -DPC_MATRIX_MAX_VALUE_F64))
        {
            return 0u;
        }
    }
    return 1u;
}

dpc_status_t dpc_matrix_init_f64(dpc_matrix_f64_t *matrix, const dpc_f64_t *values, uint16_t size)
{
    if (matrix == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_matrix_f64_t empty = {0};
    *matrix = empty;
    if (values == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((size < 2u) || (size > 4u))
    {
        return DPC_ERR_RANGE;
    }
    for (uint16_t i = 0u; i < size * size; ++i)
    {
        if ((dpc_isfinite_f64(values[i]) == 0u) ||
            (values[i] > DPC_MATRIX_MAX_VALUE_F64) ||
            (values[i] < -DPC_MATRIX_MAX_VALUE_F64))
        {
            return DPC_ERR_RANGE;
        }
    }
    for (uint16_t i = 0u; i < size * size; ++i)
    {
        matrix->values[i] = values[i];
    }
    matrix->size = size;
    return DPC_OK;
}

dpc_status_t dpc_matrix_mul_f64(const dpc_matrix_f64_t *a, const dpc_matrix_f64_t *b,
                                 dpc_matrix_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_matrix_f64_t result = {0};
    if ((dpc_matrix_valid_f64(a) == 0u) || (dpc_matrix_valid_f64(b) == 0u) ||
        (a->size != b->size))
    {
        *out = result;
        return DPC_ERR_PARAM;
    }
    const uint16_t n = a->size;
    result.size = n;
    for (uint16_t i = 0u; i < n; ++i)
    {
        for (uint16_t j = 0u; j < n; ++j)
        {
            dpc_f64_t sum = 0.0;
            for (uint16_t k = 0u; k < n; ++k)
            {
                sum += a->values[i * n + k] * b->values[k * n + j];
            }
            if ((sum > DPC_MATRIX_MAX_VALUE_F64) || (sum < -DPC_MATRIX_MAX_VALUE_F64))
            {
                const dpc_matrix_f64_t empty = {0};
                *out = empty;
                return DPC_ERR_RANGE;
            }
            result.values[i * n + j] = sum;
        }
    }
    *out = result;
    return DPC_OK;
}

dpc_status_t dpc_matrix_transpose_f64(const dpc_matrix_f64_t *in, dpc_matrix_f64_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_matrix_f64_t result = {0};
    if (dpc_matrix_valid_f64(in) == 0u)
    {
        *out = result;
        return DPC_ERR_PARAM;
    }
    const uint16_t n = in->size;
    result.size = n;
    for (uint16_t i = 0u; i < n; ++i)
    {
        for (uint16_t j = 0u; j < n; ++j)
        {
            result.values[i * n + j] = in->values[j * n + i];
        }
    }
    *out = result;
    return DPC_OK;
}

dpc_status_t dpc_matrix_mul_vec_f64(const dpc_matrix_f64_t *matrix, const dpc_f64_t *input,
                                     dpc_f64_t *output)
{
    if (output == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_f64_t result[4] = {0};
    dpc_status_t status = DPC_OK;
    if ((input == NULL) || (dpc_matrix_valid_f64(matrix) == 0u))
    {
        status = DPC_ERR_PARAM;
    }
    else
    {
        const uint16_t n = matrix->size;
        for (uint16_t k = 0u; k < n; ++k)
        {
            if ((dpc_isfinite_f64(input[k]) == 0u) ||
                (input[k] > DPC_MATRIX_MAX_VALUE_F64) ||
                (input[k] < -DPC_MATRIX_MAX_VALUE_F64))
            {
                status = DPC_ERR_RANGE;
                break;
            }
        }
        if (status == DPC_OK)
        {
            for (uint16_t i = 0u; i < n; ++i)
            {
                for (uint16_t k = 0u; k < n; ++k)
                {
                    result[i] += matrix->values[i * n + k] * input[k];
                }
            }
        }
    }
    for (uint16_t i = 0u; i < 4u; ++i)
    {
        output[i] = result[i];
    }
    return status;
}
