/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_angle_f32.h。 */
/** @file dpc_angle_f64.h
 *  @brief 有界角度回绕与角差，单位为弧度。
 */
#ifndef DPC_ANGLE_F64_H
#define DPC_ANGLE_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_M_PI_F64 3.1415926535897932
#define DPC_M_TWO_PI_F64 6.2831853071795865
#define DPC_M_HALF_PI_F64 1.5707963267948966

/**
 * @brief 将角度回绕到 [-π, π)。
 * @param[in] angle 输入 [rad]，有限，范围 [-3π, 3π)。
 * @return 回绕角 [rad]。
 * @note 快速环，可重入。有界输入下只需一次周期修正。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_angle_wrap_pm_pi_f64(dpc_f64_t angle)
{
    if (angle >= DPC_M_PI_F64)
    {
        return angle - DPC_M_TWO_PI_F64;
    }
    return (angle < -DPC_M_PI_F64) ? angle + DPC_M_TWO_PI_F64 : angle;
}

/**
 * @brief 在圆上求两绝对角之间的最短有向差。
 * @param[in] target 目标角 [rad]，范围 [0, 2π)。
 * @param[in] actual 实际角 [rad]，范围 [0, 2π)。
 * @return 目标减实际 [rad]，范围 [-π, π)。
 * @note 快速环，可重入。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_angle_diff_f64(dpc_f64_t target, dpc_f64_t actual)
{
    return dpc_angle_wrap_pm_pi_f64(target - actual);
}

#ifdef __cplusplus
}
#endif
#endif
