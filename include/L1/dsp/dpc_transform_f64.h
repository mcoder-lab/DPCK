/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_transform_f32.h。 */
/** @file dpc_transform_f64.h
 *  @brief 等幅 Clarke 与正交 Park 坐标变换。
 */
#ifndef DPC_TRANSFORM_F64_H
#define DPC_TRANSFORM_F64_H

#include "L1/math/dpc_trig_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_M_INV_SQRT3_F64 0.5773502691896258
#define DPC_M_HALF_SQRT3_F64 0.8660254037844386

/** 三相量。各分量单位一致，取值由调用者限定。 */
typedef struct
{
    dpc_f64_t a;     /**< A 相。 */
    dpc_f64_t b;     /**< B 相。 */
    dpc_f64_t c;     /**< C 相。 */
} dpc_abc_f64_t;

/** 静止坐标系电量，单位与三相输入一致。 */
typedef struct
{
    dpc_f64_t alpha; /**< α 轴。 */
    dpc_f64_t beta;  /**< β 轴。 */
} dpc_ab_f64_t;

/** 旋转坐标系电量，单位与 αβ 输入一致。 */
typedef struct
{
    dpc_f64_t d;     /**< d 轴，FOC 中与转子磁链对齐。 */
    dpc_f64_t q;     /**< q 轴，沿电角度正向超前 d 轴 90°。 */
} dpc_dq_f64_t;

/** @brief 等幅 Clarke（忽略零序）。
 *  @param[in] abc 有限的 A/B/C 三相量。
 *  @param[out] ab 有限的 αβ 分量，单位同输入。
 *  @note 快速环，可重入。
 */
DPC_FORCE_INLINE void dpc_clarke_f64(const dpc_abc_f64_t *abc, dpc_ab_f64_t *ab)
{
    DPC_ASSERT((abc != NULL) && (ab != NULL));
    /* 等幅变换采用 2/3 归一化，保留零序偏差存在时的 αβ 正确值。 */
    ab->alpha = (2.0 / 3.0) * (abc->a - 0.5 * (abc->b + abc->c));
    ab->beta  = DPC_M_INV_SQRT3_F64 * (abc->b - abc->c);
}

/** @brief 将零序为零的 αβ 转回三相。
 *  @param[in] ab 有限 αβ 量。
 *  @param[out] abc A/B/C 分量，单位同输入。
 *  @note 快速环，可重入。
 */
DPC_FORCE_INLINE void dpc_clarke_inv_f64(const dpc_ab_f64_t *ab, dpc_abc_f64_t *abc)
{
    DPC_ASSERT((ab != NULL) && (abc != NULL));
    const dpc_f64_t half_alpha   = -0.5 * ab->alpha;
    const dpc_f64_t shifted_beta = DPC_M_HALF_SQRT3_F64 * ab->beta;
    abc->a                       = ab->alpha;
    abc->b                       = half_alpha + shifted_beta;
    abc->c                       = half_alpha - shifted_beta;
}

/** @brief 将静止 αβ 坐标旋转到 dq。
 *  @param[in] ab 有限 αβ 量。
 *  @param[in] angle 电角度的正弦与余弦。
 *  @param[out] dq 旋转坐标分量，单位同输入。
 *  @note 快速环，可重入。
 */
DPC_FORCE_INLINE void dpc_park_f64(const dpc_ab_f64_t *ab, const dpc_sincos_f64_t *angle, dpc_dq_f64_t *dq)
{
    DPC_ASSERT((ab != NULL) && (angle != NULL) && (dq != NULL));
    dq->d = angle->cos * ab->alpha + angle->sin * ab->beta;
    dq->q = angle->cos * ab->beta - angle->sin * ab->alpha;
}

/** @brief 将 dq 坐标转回静止 αβ。
 *  @param[in] dq 有限 dq 量。
 *  @param[in] angle 电角度的正弦与余弦。
 *  @param[out] ab 静止坐标分量，单位同输入。
 *  @note 快速环，可重入。
 */
DPC_FORCE_INLINE void dpc_park_inv_f64(const dpc_dq_f64_t *dq, const dpc_sincos_f64_t *angle, dpc_ab_f64_t *ab)
{
    DPC_ASSERT((dq != NULL) && (angle != NULL) && (ab != NULL));
    ab->alpha = angle->cos * dq->d - angle->sin * dq->q;
    ab->beta  = angle->sin * dq->d + angle->cos * dq->q;
}

/** @brief 零序为零的两相 Clarke。
 *  @param[in] a 有限 A 相量。
 *  @param[in] b 有限 B 相量，C=-A-B。
 *  @param[out] ab 等幅正交分量。
 *  @note 常数时间，允许快速环。
 */
DPC_FORCE_INLINE void dpc_clarke_2phase_f64(dpc_f64_t a, dpc_f64_t b, dpc_ab_f64_t *ab)
{
    ab->alpha = a;
    ab->beta = (a + 2.0 * b) * DPC_M_INV_SQRT3_F64;
}

/** @brief 从 αβ 计算 A/B 两相。
 *  @param[in] ab 有效 αβ 输入。
 *  @param[out] a A 相输出。
 *  @param[out] b B 相输出。
 */
DPC_FORCE_INLINE void dpc_clarke_inv_2phase_f64(const dpc_ab_f64_t *ab,
                                                 dpc_f64_t *a, dpc_f64_t *b)
{
    *a = ab->alpha;
    *b = -0.5 * ab->alpha + DPC_M_HALF_SQRT3_F64 * ab->beta;
}

/** @brief 对二维实向量执行正角度平面旋转。
 *  @param[in] input 有限 αβ 向量。
 *  @param[in] angle 有效正交 sin/cos。
 *  @param[out] output 原地允许的旋转后 αβ。
 *  @note 快环，保存输入局部副本避免输入输出别名。
 */
DPC_FORCE_INLINE void dpc_rotate_f64(const dpc_ab_f64_t *input,
                                      const dpc_sincos_f64_t *angle, dpc_ab_f64_t *output)
{
    const dpc_f64_t alpha = input->alpha;
    const dpc_f64_t beta = input->beta;
    output->alpha = angle->cos * alpha - angle->sin * beta;
    output->beta = angle->sin * alpha + angle->cos * beta;
}

#ifdef __cplusplus
}
#endif
#endif
