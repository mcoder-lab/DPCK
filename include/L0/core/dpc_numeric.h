/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_numeric.h
 *  @brief 可配置的极小浮点状态清理原语。
 *  @details 仅对有衰减到零行为的状态执行更新后清理，不改变通用数学后端。
 *           采用有界比较而非位模式，适用于 8/16 位 CHAR_BIT。
 */
#ifndef DPC_NUMERIC_H
#define DPC_NUMERIC_H

#include "L0/core/dpc_types.h"
#if !DPC_TARGET_CLA
#include "L0/core/dpc_finite.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/** 状态清理阈值 [输入单位]，严格小于阈值的有限幅值归零。
 *  正常化阈值高于 IEEE binary32 最小正规数，避免跨平台非正规数差异。
 */
#define DPC_TINY_F32 1.0e-30f

/** @brief 按配置将接近零的 f32 状态归零。
 *  @param[in] value 输入有限或非有限的浮点数，单位由调用方定义。
 *  @return 启用保护且 -DPC_TINY_F32 < value < DPC_TINY_F32 时返回 +0；
 *          禁用时原样返回。CPU 遇 NaN/Inf 原样返回，避免开启异常陷阱时比较触发异常。
 *          CLA 调用方必须提供有限输入。
 *  @note 任意上下文、CLA/快环可用，恒定时间，不改变浮点控制寄存器。
 *        只在滤波器、积分器、观测器等有衰减的状态更新后调用。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_flush_tiny_f32(dpc_f32_t value)
{
#if DPC_CFG_SAFE_DENORMAL
#if !DPC_TARGET_CLA
    if (dpc_isfinite_f32(value) == 0u)
    {
        return value;
    }
#endif
    return ((value > -DPC_TINY_F32) && (value < DPC_TINY_F32)) ? 0.0f : value;
#else
    return value;
#endif
}

#if !DPC_TARGET_CLA
/** 双精度状态清理阈值，选在 binary64 正规数范围内。 */
#define DPC_TINY_F64 1.0e-300

/** @brief 按配置将接近零的 f64 状态归零。
 *  @param[in] value 双精度输入，单位由调用方定义。
 *  @return 启用保护且幅值严格小于 DPC_TINY_F64 时返回 +0；
 *          NaN/Inf 与禁用保护的输入原样返回。
 *  @note 任意 CPU 上下文，可重入、常数复杂度。禁止在 CLA 上使用。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_flush_tiny_f64(dpc_f64_t value)
{
#if DPC_CFG_SAFE_DENORMAL
    if (dpc_isfinite_f64(value) == 0u)
    {
        return value;
    }
    return ((value > -DPC_TINY_F64) && (value < DPC_TINY_F64)) ? 0.0 : value;
#else
    return value;
#endif
}
#endif

#ifdef __cplusplus
}
#endif
#endif
