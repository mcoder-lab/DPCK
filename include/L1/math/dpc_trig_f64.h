/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_trig_f32.h。 */
/** @file dpc_trig_f64.h
 *  @brief 基于配置后端的有界 sin/cos 运算。
 */
#ifndef DPC_TRIG_F64_H
#define DPC_TRIG_F64_H

#include "L0/core/dpc_math_backend_f64.h"
#include "L1/math/dpc_angle_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 正交三角函数值，归一化，无量纲，范围 [-1, 1]。 */
typedef struct
{
    dpc_f64_t sin; /**< 正弦值。 */
    dpc_f64_t cos; /**< 余弦值。 */
} dpc_sincos_f64_t;

/**
 * @brief 同时计算正弦与余弦。
 * @param[in] angle 有限角度 [rad]，范围 [-π, 2π)。
 * @param[out] out 正交分量。
 * @note 快速环，可重入。双精度仅在 CPU 计算。
 */
DPC_FORCE_INLINE void dpc_trig_sincos_f64(dpc_f64_t angle, dpc_sincos_f64_t *out)
{
    const dpc_f64_t folded = dpc_angle_wrap_pm_pi_f64(angle);
    out->sin               = dpc_port_sin_f64(folded);
    out->cos               = dpc_port_sin_f64(dpc_angle_wrap_pm_pi_f64(folded + DPC_M_HALF_PI_F64));
}

/** @brief 计算有界正弦。
 *  @param[in] angle 有限角度 [rad]，范围 [-π,2π)。
 *  @return sin(angle)，无量纲。
 *  @note 快环/CLA 可用，由 L0 数学后端决定执行周期。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_trig_sin_f64(dpc_f64_t angle)
{
    return dpc_port_sin_f64(dpc_angle_wrap_pm_pi_f64(angle));
}

/** @brief 计算有界余弦。
 *  @param[in] angle 有限角度 [rad]，范围 [-π,2π)。
 *  @return cos(angle)，无量纲。
 *  @note 快环/CLA 可用。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_trig_cos_f64(dpc_f64_t angle)
{
    const dpc_f64_t folded = dpc_angle_wrap_pm_pi_f64(angle);
    return dpc_port_sin_f64(dpc_angle_wrap_pm_pi_f64(folded + DPC_HALF_PI_F64));
}

/** @brief CPU 四象限反正切。
 *  @param[in] y 正交纵轴值，有限。
 *  @param[in] x 正交横轴值，有限。
 *  @param[out] angle 角度 [rad]，成功输出 [-π,π]，失败归零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_NUMERIC。
 *  @note CPU 慢速路径，不能直接用于 CLA 热循环。
 */
dpc_status_t dpc_trig_atan2_f64(dpc_f64_t y, dpc_f64_t x, dpc_f64_t *angle);

#ifdef __cplusplus
}
#endif
#endif
