/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_backend.h
 *  @brief 单精度后端接口。调用方校验输入范围。
 */
#ifndef DPC_MATH_BACKEND_H
#define DPC_MATH_BACKEND_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

#if !DPC_TARGET_CLA
    /**
 * @brief 计算正弦。
 * @param[in] angle 角度 [rad]，范围 [-π, π]。
 * @return 正弦值，范围 [-1, 1]。
 * @note 任意上下文，可重入。实时预算依赖目标后端。
 */
    dpc_f32_t dpc_port_sin_f32(dpc_f32_t angle);

    /**
 * @brief 计算平方根。
 * @param[in] value 有限非负值 [-]。
 * @return 非负平方根 [-]。
 * @note 任意上下文，可重入。实时预算依赖目标后端。
 */
    dpc_f32_t dpc_port_sqrt_f32(dpc_f32_t value);
#endif

#ifdef __cplusplus
}
#endif
#endif
