/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_backend.h
 *  @brief 单精度后端接口。调用方校验输入范围。
 *  @details 快速路径按已校验的调用契约执行；NaN/Inf、越界角度及负开方不在此层隐式修复。
 *           三角后端由 Kconfig 唯一选择，平方根由当前 CPU 平台提供。
 */
#ifndef DPC_MATH_BACKEND_H
#define DPC_MATH_BACKEND_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 在 [-π, π] [rad] 内用 11 阶多项式计算正弦。
 *  @param[in] angle 有限角度 [rad]。
 *  @return 正弦，在 [-π,π] 内绝对误差目标小于 1e-6（以参考 libm 检验）。
 *  @note 快速环，可重入。软件后端与 CLA 共用。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_port_sin_poly_f32(dpc_f32_t angle)
{
    /* 接口把输入限制在 [-π, π]。先反射至 [-π/2, π/2]，
     * 再用 11 阶 Taylor 多项式。该区间的截断误差不超过 (π/2)^13 / 13!。
     */
    const dpc_f32_t pi      = 3.1415926535897932f;
    const dpc_f32_t half_pi = 1.5707963267948966f;
    dpc_f32_t       x       = angle;
    if (angle > half_pi)
    {
        x = pi - angle;
    }
    else if (angle < -half_pi)
    {
        x = -pi - angle;
    }
    else
    {
        /* 输入已经在展开区间内。 */
    }

    const dpc_f32_t square = x * x;
    const dpc_f32_t p11    = -1.0f / 39916800.0f;
    const dpc_f32_t p9     = 1.0f / 362880.0f;
    const dpc_f32_t p7     = -1.0f / 5040.0f;
    const dpc_f32_t p5     = 1.0f / 120.0f;
    const dpc_f32_t p3     = -1.0f / 6.0f;
    const dpc_f32_t p      = (((p11 * square + p9) * square + p7) * square + p5) * square + p3;
    return x + x * square * p;
}

/** @brief 在 [-π, π] [rad] 内用 12 阶多项式计算余弦。
 *  @param[in] angle 有限角度 [rad]。
 *  @return 余弦，在 [-π,π] 内绝对误差小于 1e-6。
 *  @note 快速环，可重入。软件后端与 CLA 共用。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_port_cos_poly_f32(dpc_f32_t angle)
{
    const dpc_f32_t pi       = 3.1415926535897932f;
    const dpc_f32_t half_pi  = 1.5707963267948966f;
    dpc_f32_t       x        = angle;
    dpc_f32_t       cos_sign = 1.0f;
    if (angle > half_pi)
    {
        x        = pi - angle;
        cos_sign = -1.0f;
    }
    else if (angle < -half_pi)
    {
        x        = -pi - angle;
        cos_sign = -1.0f;
    }
    else
    {
        /* 输入已经在 [-π/2, π/2] 内。 */
    }

    const dpc_f32_t square = x * x;
    const dpc_f32_t c12    = 1.0f / 479001600.0f;
    const dpc_f32_t c10    = -1.0f / 3628800.0f;
    const dpc_f32_t c8     = 1.0f / 40320.0f;
    const dpc_f32_t c6     = -1.0f / 720.0f;
    const dpc_f32_t c4     = 1.0f / 24.0f;
    const dpc_f32_t c2     = -0.5f;
    const dpc_f32_t c      = ((((c12 * square + c10) * square + c8) * square + c6) * square + c4) * square + c2;
    return cos_sign * (1.0f + square * c);
}

/** @brief 在 [-π, π] [rad] 内单次象限反射同时计算正弦与余弦多项式。
 *  @param[in] angle 有限角度 [rad]。
 *  @param[out] sin_out 正弦输出指针，非空。
 *  @param[out] cos_out 余弦输出指针，非空。
 *  @note 快速环，可重入。软件后端与 CLA 共用。
 */
DPC_FORCE_INLINE void dpc_port_sincos_poly_f32(dpc_f32_t angle, dpc_f32_t *sin_out, dpc_f32_t *cos_out)
{
    const dpc_f32_t pi       = 3.1415926535897932f;
    const dpc_f32_t half_pi  = 1.5707963267948966f;
    dpc_f32_t       x        = angle;
    dpc_f32_t       cos_sign = 1.0f;
    if (angle > half_pi)
    {
        x        = pi - angle;
        cos_sign = -1.0f;
    }
    else if (angle < -half_pi)
    {
        x        = -pi - angle;
        cos_sign = -1.0f;
    }
    else
    {
        /* 输入已经在 [-π/2, π/2] 内。 */
    }

    const dpc_f32_t square = x * x;
    const dpc_f32_t p11    = -1.0f / 39916800.0f;
    const dpc_f32_t p9     = 1.0f / 362880.0f;
    const dpc_f32_t p7     = -1.0f / 5040.0f;
    const dpc_f32_t p5     = 1.0f / 120.0f;
    const dpc_f32_t p3     = -1.0f / 6.0f;
    const dpc_f32_t p      = (((p11 * square + p9) * square + p7) * square + p5) * square + p3;

    const dpc_f32_t c12 = 1.0f / 479001600.0f;
    const dpc_f32_t c10 = -1.0f / 3628800.0f;
    const dpc_f32_t c8  = 1.0f / 40320.0f;
    const dpc_f32_t c6  = -1.0f / 720.0f;
    const dpc_f32_t c4  = 1.0f / 24.0f;
    const dpc_f32_t c2  = -0.5f;
    const dpc_f32_t c   = ((((c12 * square + c10) * square + c8) * square + c6) * square + c4) * square + c2;

    *sin_out = x + x * square * p;
    *cos_out = cos_sign * (1.0f + square * c);
}

#if DPC_TARGET_CLA
/** @brief CLA 正弦后端，输入 [-π, π] [rad]，返回正弦。快速、可重入。
 *  @param[in] angle 有限角度 [rad]。
 *  @return 正弦。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_port_sin_f32(dpc_f32_t angle)
{
    return dpc_port_sin_poly_f32(angle);
}

/** @brief CLA 余弦后端，输入 [-π, π] [rad]，返回余弦。快速、可重入。
 *  @param[in] angle 有限角度 [rad]。
 *  @return 余弦。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_port_cos_f32(dpc_f32_t angle)
{
    return dpc_port_cos_poly_f32(angle);
}
#else
/**
 * @brief 计算正弦。
 * @param[in] angle 角度 [rad]，范围 [-π, π]。
 * @return 正弦值，范围 [-1, 1]。
 * @note 任意上下文，可重入。实时预算依赖目标后端。
 */
dpc_f32_t dpc_port_sin_f32(dpc_f32_t angle);

/**
 * @brief 计算余弦。
 * @param[in] angle 角度 [rad]，范围 [-π, π]。
 * @return 余弦值，范围 [-1, 1]。
 * @note 任意上下文，可重入。实时预算依赖目标后端。
 */
dpc_f32_t dpc_port_cos_f32(dpc_f32_t angle);

/** @brief CPU 标准四象限反正切。
 *  @param[in] y 有限纵轴值，单位任意。
 *  @param[in] x 有限横轴值，与 y 同单位，二者不同时为 0。
 *  @return atan2(y,x) [rad]，范围 [-π,π]。
 *  @note CPU 有界执行，目标后端可能调用 libm；不得直接用于 CLA。
 */
dpc_f32_t dpc_port_atan2_f32(dpc_f32_t y, dpc_f32_t x);

/**
 * @brief 计算平方根。
 * @param[in] value 有限非负值 [-]。
 * @return 非负平方根 [-]。
 * @note 任意上下文，可重入。实时预算依赖目标后端。
 */
dpc_f32_t dpc_port_sqrt_f32(dpc_f32_t value);
#endif

/** @brief 内联热路径正弦分发：TMU/多项式/CLA 零跨文件调用开销。
 *  @param[in] angle 有限角度 [rad]，范围 [-π, π]。
 *  @return 正弦值，范围 [-1, 1]。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_port_sin_fast_f32(dpc_f32_t angle)
{
#if DPC_TARGET_CLA || DPC_CFG_BACKEND_TRIG_POLY
    return dpc_port_sin_poly_f32(angle);
#elif DPC_CFG_BACKEND_TRIG_TMU
    /* MISRA 偏离 DEV-04：直接展开 C28x TMU SINPU 指令，消除跨编译单元调用开销。 */
    return __sinpuf32(angle * 0.15915494309189535f);
#else
    return dpc_port_sin_f32(angle);
#endif
}

/** @brief 内联热路径余弦分发：TMU/多项式/CLA 原生余弦无额外相位折叠。
 *  @param[in] angle 有限角度 [rad]，范围 [-π, π]。
 *  @return 余弦值，范围 [-1, 1]。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_port_cos_fast_f32(dpc_f32_t angle)
{
#if DPC_TARGET_CLA || DPC_CFG_BACKEND_TRIG_POLY
    return dpc_port_cos_poly_f32(angle);
#elif DPC_CFG_BACKEND_TRIG_TMU
    /* MISRA 偏离 DEV-04：直接展开 C28x TMU COSPU 指令，消除 +π/2 相位折叠与函数调用。 */
    return __cospuf32(angle * 0.15915494309189535f);
#else
    return dpc_port_cos_f32(angle);
#endif
}

/** @brief 内联热路径正余弦联合计算。
 *  @param[in] angle 有限角度 [rad]，范围 [-π, π]。
 *  @param[out] sin_out 正弦输出指针，非空。
 *  @param[out] cos_out 余弦输出指针，非空。
 */
DPC_FORCE_INLINE void dpc_port_sincos_fast_f32(dpc_f32_t angle, dpc_f32_t *sin_out, dpc_f32_t *cos_out)
{
#if DPC_TARGET_CLA || DPC_CFG_BACKEND_TRIG_POLY
    dpc_port_sincos_poly_f32(angle, sin_out, cos_out);
#elif DPC_CFG_BACKEND_TRIG_TMU
    const dpc_f32_t pu = angle * 0.15915494309189535f;
    *sin_out           = __sinpuf32(pu);
    *cos_out           = __cospuf32(pu);
#else
    *sin_out = dpc_port_sin_f32(angle);
    *cos_out = dpc_port_cos_f32(angle);
#endif
}

#if !DPC_TARGET_CLA
/** @brief 内联热路径平方根分发：TMU 平台直接展开单指令开方。
 *  @param[in] value 有限非负值 [-]。
 *  @return 非负平方根 [-]。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_port_sqrt_fast_f32(dpc_f32_t value)
{
#if DPC_CFG_BACKEND_TRIG_TMU
    return __sqrt(value);
#else
    return dpc_port_sqrt_f32(value);
#endif
}
#endif

/** @brief 计算正有限值的平方根倒数。
 *  @param[in] value 标准正浮点数 [-]，范围 [FLT_MIN, FLT_MAX]。
 *  @return 平方根的倒数。
 *  @note 快速环，仅饱和分支调用。可重入。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_port_rsqrt_f32(dpc_f32_t value)
{
#if DPC_TARGET_CLA
    /* MISRA 偏离 DEV-04：MEISQRTF32 提供约 8 位种子，两步 Newton 细化。
     * 先算 (x·y)·y，避免 x 很小或很大时 y² 单独溢出或下溢。
     */
    dpc_f32_t estimate = __meisqrtf32(value);
    estimate *= 1.5f - 0.5f * (value * estimate) * estimate;
    return estimate * (1.5f - 0.5f * (value * estimate) * estimate);
#else
    return 1.0f / dpc_port_sqrt_fast_f32(value);
#endif
}

#ifdef __cplusplus
}
#endif
#endif
