/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_angle_f32.h
 *  @brief 有界角度回绕与角差，单位为弧度。
 */
#ifndef DPC_ANGLE_F32_H
#define DPC_ANGLE_F32_H

#include "L1/math/dpc_const_f32.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 将角度回绕到 [-π, π)。
 * @param[in] angle 输入 [rad]，有限，范围 [-3π, 3π)。
 * @return 回绕角 [rad]。
 * @note 快速环，可重入。有界输入下只需一次周期修正。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_angle_wrap_pm_pi_f32(dpc_f32_t angle)
{
    if (angle >= DPC_M_PI_F32)
    {
        return angle - DPC_M_TWO_PI_F32;
    }
    return (angle < -DPC_M_PI_F32) ? angle + DPC_M_TWO_PI_F32 : angle;
}

/**
 * @brief 在圆上求两绝对角之间的最短有向差。
 * @param[in] target 目标角 [rad]，范围 [0, 2π)。
 * @param[in] actual 实际角 [rad]，范围 [0, 2π)。
 * @return 目标减实际 [rad]，范围 [-π, π)。
 * @note 快速环，可重入。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_angle_diff_f32(dpc_f32_t target, dpc_f32_t actual)
{
    return dpc_angle_wrap_pm_pi_f32(target - actual);
}

/** @brief 回绕至 [0, 2π)。
 *  @param[in] angle 有限输入 [rad]，范围 [-2π, 4π)。
 *  @return 正区间角度 [rad]，上端点不包含 2π。
 *  @note 快环可重入，最多一次增减周期。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_angle_wrap_0_2pi_f32(dpc_f32_t angle)
{
    if (angle >= DPC_TWO_PI_F32)
    {
        return angle - DPC_TWO_PI_F32;
    }
    return (angle < 0.0f) ? angle + DPC_TWO_PI_F32 : angle;
}

/** @brief 弧度转角度。
 *  @param[in] angle 有限输入 [rad]，幅值不大于 1e5。
 *  @return 角度 [deg]，可重入。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_angle_rad_to_deg_f32(dpc_f32_t angle)
{
    return angle * DPC_RAD_TO_DEG_F32;
}

/** @brief 角度转弧度。
 *  @param[in] angle 有限输入 [deg]，幅值不大于 1e5。
 *  @return 弧度 [rad]，可重入。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_angle_deg_to_rad_f32(dpc_f32_t angle)
{
    return angle * DPC_DEG_TO_RAD_F32;
}

#ifdef __cplusplus
}
#endif
#endif
