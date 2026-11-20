/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_matrix_f32.h。 */
/** @file dpc_matrix_f64.h
 *  @brief CPU 固定 2×2、3×3、4×4 方阵基础运算。
 */
#ifndef DPC_MATRIX_F64_H
#define DPC_MATRIX_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 允许的数据幅值，保障固定尺寸内积不溢出。 */
#define DPC_MATRIX_MAX_VALUE_F64 1.0e8

/** 行优先存储的小方阵。 */
typedef struct
{
    dpc_f64_t values[16]; /**< 行优先数值，未使用槽位为零。 */
    uint16_t  size;       /**< 方阵边长 [个]，2、3 或 4。 */
} dpc_matrix_f64_t;

/** @brief 从只读行优先数组初始化方阵。
 *  @param[out] matrix 方阵，失败清零。
 *  @param[in] values 有限元素，绝对值不超过 1e8。
 *  @param[in] size 边长 2、3 或 4。
 *  @return DPC_OK、DPC_ERR_PARAM、DPC_ERR_RANGE。
 *  @note CPU 初始化，最多扫描 16 个输入元素。
 */
dpc_status_t dpc_matrix_init_f64(dpc_matrix_f64_t *matrix, const dpc_f64_t *values, uint16_t size);

/** @brief 固定尺寸方阵乘法 out = a*b。
 *  @param[in] a 有效方阵，边长必须同 b。
 *  @param[in] b 有效方阵，边长必须同 a。
 *  @param[out] out 结果，允许与 a/b 地址别名，失败清零；结果元素越界返回 DPC_ERR_RANGE。
 *  @return DPC_OK、DPC_ERR_PARAM、DPC_ERR_RANGE。
 *  @note CPU 有界，最多 64 次乘加，运行实例由一个写者拥有。
 */
dpc_status_t dpc_matrix_mul_f64(const dpc_matrix_f64_t *a, const dpc_matrix_f64_t *b,
                                 dpc_matrix_f64_t *out);

/** @brief 矩阵转置（允许原地执行）。
 *  @param[in] in 已初始化的小方阵。
 *  @param[out] out 结果，失败清零。
 *  @return DPC_OK 或 DPC_ERR_PARAM。
 *  @note CPU 有界，最多 16 元素搬运。
 */
dpc_status_t dpc_matrix_transpose_f64(const dpc_matrix_f64_t *in, dpc_matrix_f64_t *out);

/** @brief 小方阵与列向量相乘。
 *  @param[in] matrix 已初始化小方阵。
 *  @param[in] input 至少 size 个有效有限值，绝对值不大于 1e8。
 *  @param[out] output 至少 4 个元素；成功前 size 个为结果，余下归零；失败全部归零。
 *  @return DPC_OK、DPC_ERR_PARAM、DPC_ERR_RANGE。
 *  @note CPU 有界，至多 16 次乘加。
 */
dpc_status_t dpc_matrix_mul_vec_f64(const dpc_matrix_f64_t *matrix, const dpc_f64_t *input,
                                     dpc_f64_t *output);

#ifdef __cplusplus
}
#endif
#endif
