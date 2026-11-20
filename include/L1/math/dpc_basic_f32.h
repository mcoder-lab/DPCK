/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_basic_f32.h
 *  @brief 单精度基本数值运算。
 */
#ifndef DPC_BASIC_F32_H
#define DPC_BASIC_F32_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 将有限值限制到闭区间。
 * @param[in] value 有限输入，单位由调用者定义。
 * @param[in] lower 有限下界，单位同输入，必须 ≤ upper。
 * @param[in] upper 有限上界，单位同输入。
 * @return 限幅值，范围 [lower, upper]。
 * @note 任意上下文，执行时间有界，可重入。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_clamp_f32(dpc_f32_t value, dpc_f32_t lower, dpc_f32_t upper)
{
    dpc_f32_t bounded = (value > upper) ? upper : value;
    return (bounded < lower) ? lower : bounded;
}

/** @brief 有限值的绝对值。
 *  @param[in] value 有限输入，单位任意。
 *  @return 非负数，原单位。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_abs_f32(dpc_f32_t value)
{
    return (value < 0.0f) ? -value : value;
}

/** @brief 有限数最小值。
 *  @param[in] a 第一个有限数。
 *  @param[in] b 第二个有限数。
 *  @return 两数较小者。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_min_f32(dpc_f32_t a, dpc_f32_t b)
{
    return (a < b) ? a : b;
}

/** @brief 有限数最大值。
 *  @param[in] a 第一个有限数。
 *  @param[in] b 第二个有限数。
 *  @return 两数较大者。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_max_f32(dpc_f32_t a, dpc_f32_t b)
{
    return (a > b) ? a : b;
}

/** @brief 有限值符号。
 *  @param[in] value 有限输入。
 *  @return -1、0 或 1，无量纲。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_sign_f32(dpc_f32_t value)
{
    return (value > 0.0f) ? 1.0f : ((value < 0.0f) ? -1.0f : 0.0f);
}

/** @brief 连续对称死区。
 *  @param[in] value 有限输入。
 *  @param[in] threshold 有限非负阈值，单位同输入。
 *  @return 死区内为零，区外幅值扣除阈值。
 *  @note 快环和 CLA 可用，前提为参数有效。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_deadband_f32(dpc_f32_t value, dpc_f32_t threshold)
{
    if (value > threshold)
    {
        return value - threshold;
    }
    return (value < -threshold) ? value + threshold : 0.0f;
}

/** @brief 处理 NaN/Inf 的 CPU 安全限幅。
 *  @param[in] value 任意当前精度的浮点数。
 *  @param[in] lower 有限下界，lower <= upper。
 *  @param[in] upper 有限上界。
 *  @return 有限输入按原有 Clamp；非有限输入返回区间内最接近 0 的值。
 *  @note CPU 慢速/输入保护边界；CLA 快环继续使用有限输入 Clamp。
 */
dpc_f32_t dpc_sat_nan_safe_f32(dpc_f32_t value, dpc_f32_t lower, dpc_f32_t upper);

#ifdef __cplusplus
}
#endif
#endif
