/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_backend_f64.h
 *  @brief 双精度正弦、平方根与平方根倒数通用后端。
 *  @details 仅 CPU 使用。输入有限且在文档规定的定义域内；不以隐式限幅掩盖调用错误。
 */
#ifndef DPC_MATH_BACKEND_F64_H
#define DPC_MATH_BACKEND_F64_H

#include "L0/core/dpc_types.h"

#if !DPC_TARGET_CLA
#ifdef __cplusplus
extern "C" {
#endif

/** @brief 双精度正弦；输入有限且位于 [-π,π] [rad]。
 *  @param[in] angle 有限角度 [rad]。
 *  @return sin(angle)，范围 [-1,1]。
 *  @note CPU 浮点后端，执行预算须按平台实测。
 */
dpc_f64_t dpc_port_sin_f64(dpc_f64_t angle);

/** @brief 双精度余弦；输入有限且位于 [-π,π] [rad]。
 *  @param[in] angle 有限角度 [rad]。
 *  @return cos(angle)，范围 [-1,1]。
 *  @note CPU 浮点后端。
 */
dpc_f64_t dpc_port_cos_f64(dpc_f64_t angle);

/** @brief CPU 双精度四象限反正切。
 *  @param[in] y 有限纵轴值。
 *  @param[in] x 有限横轴值，与 y 不同时为 0。
 *  @return atan2(y,x)，范围 [-π,π] [rad]。
 *  @note 慢速数学路径，非 CLA。
 */
dpc_f64_t dpc_port_atan2_f64(dpc_f64_t y, dpc_f64_t x);

/** @brief 双精度平方根。
 *  @param[in] value 有限且非负。
 *  @return 非负平方根。
 *  @note CPU 浮点后端。
 */
dpc_f64_t dpc_port_sqrt_f64(dpc_f64_t value);

/** @brief 双精度内联正弦分发入口（与 f32 快速接口对称）。 */
DPC_FORCE_INLINE dpc_f64_t dpc_port_sin_fast_f64(dpc_f64_t angle)
{
    return dpc_port_sin_f64(angle);
}

/** @brief 双精度内联余弦分发入口（与 f32 快速接口对称）。 */
DPC_FORCE_INLINE dpc_f64_t dpc_port_cos_fast_f64(dpc_f64_t angle)
{
    return dpc_port_cos_f64(angle);
}

/** @brief 双精度正余弦联合计算入口（与 f32 快速接口对称）。 */
DPC_FORCE_INLINE void dpc_port_sincos_fast_f64(dpc_f64_t angle, dpc_f64_t *sin_out, dpc_f64_t *cos_out)
{
    *sin_out = dpc_port_sin_f64(angle);
    *cos_out = dpc_port_cos_f64(angle);
}

/** @brief 双精度内联平方根分发入口。 */
DPC_FORCE_INLINE dpc_f64_t dpc_port_sqrt_fast_f64(dpc_f64_t value)
{
    return dpc_port_sqrt_f64(value);
}

/** @brief 双精度平方根倒数。
 *  @param[in] value 严格正、有限且结果可表示。
 *  @return 1/sqrt(value)。
 *  @note CPU 计算开销依赖平台。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_port_rsqrt_f64(dpc_f64_t value)
{
    return 1.0 / dpc_port_sqrt_f64(value);
}

#ifdef __cplusplus
}
#endif
#endif
#endif
