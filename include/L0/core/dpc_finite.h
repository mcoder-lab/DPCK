/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_finite.h
 *  @brief CPU 浮点有限值判断，供初始化和参数处理使用。
 */
#ifndef DPC_FINITE_H
#define DPC_FINITE_H

#include "L0/core/dpc_types.h"

#if !DPC_TARGET_CLA
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 判断单精度输入是否有限。
 * @param[in] value 浮点值，单位不限。
 * @return 有限为 1，其他为 0。
 * @note 任意 CPU 上下文，执行时间有界，可重入。
 */
DPC_STATIC_INLINE uint16_t dpc_isfinite_f32(dpc_f32_t value)
{
#if defined(__GNUC__) || defined(__clang__)
    return (uint16_t)((__builtin_isfinite(value) != 0) ? 1u : 0u);
#elif defined(_MSC_VER)
    return (uint16_t)((_finite((dpc_f64_t)value) != 0) ? 1u : 0u);
#else
    return (uint16_t)((isfinite(value) != 0) ? 1u : 0u);
#endif
}

/**
 * @brief 判断双精度输入是否有限。
 * @param[in] value 浮点值，单位不限。
 * @return 有限为 1，其他为 0。
 * @note 任意 CPU 上下文，执行时间有界，可重入。
 */
DPC_STATIC_INLINE uint16_t dpc_isfinite_f64(dpc_f64_t value)
{
#if defined(__GNUC__) || defined(__clang__)
    return (uint16_t)((__builtin_isfinite(value) != 0) ? 1u : 0u);
#elif defined(_MSC_VER)
    return (uint16_t)((_finite(value) != 0) ? 1u : 0u);
#else
    return (uint16_t)((isfinite(value) != 0) ? 1u : 0u);
#endif
}

#ifdef __cplusplus
}
#endif
#else
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief CLA1 单精度有限值判断（免 <math.h>，浮点比较判定非 NaN 且未溢出至无穷大）。
 * @param[in] value 浮点值，单位不限。
 * @return 有限为 1，其他为 0。
 */
DPC_STATIC_INLINE uint16_t dpc_isfinite_f32(dpc_f32_t value)
{
    return (uint16_t)(((value - value) == 0.0f) ? 1u : 0u);
}

#ifdef __cplusplus
}
#endif
#endif
#endif
