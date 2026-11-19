/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_trig_f32.h
 *  @brief 基于配置后端的有界 sin/cos 运算。
 */
#ifndef DPC_TRIG_F32_H
#define DPC_TRIG_F32_H

#include "L0/core/dpc_math_backend.h"
#include "L1/math/dpc_angle_f32.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /** 正交三角函数值，归一化，无量纲，范围 [-1, 1]。 */
    typedef struct
    {
        dpc_f32_t sin; /**< 正弦值。 */
        dpc_f32_t cos; /**< 余弦值。 */
    } dpc_sincos_f32_t;

    /**
 * @brief 同时计算正弦与余弦。
 * @param[in] angle 有限角度 [rad]，范围 [-π, 2π)。
 * @param[out] out 正交分量。
 * @note 快速环，可重入。CLA 由移植层提供固定阶数多项式。
 */
    DPC_FORCE_INLINE void dpc_trig_sincos_f32(dpc_f32_t angle, dpc_sincos_f32_t *out)
    {
        const dpc_f32_t folded = dpc_angle_wrap_pm_pi_f32(angle);
        out->sin               = dpc_port_sin_f32(folded);
        out->cos = dpc_port_sin_f32(dpc_angle_wrap_pm_pi_f32(folded + DPC_M_HALF_PI_F32));
    }

#ifdef __cplusplus
}
#endif
#endif
