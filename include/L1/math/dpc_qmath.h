/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_qmath.h
 *  @brief Q15/Q31 定点饱和运算、正余弦查表与 Clarke/Park 坐标变换（零 FPU 依赖）。
 *  @details 面向无硬件浮点单元的 MCU 或纯定点快速环，全部采用 C99 可移植饱和算术，
 *           无未定义有符号溢出，兼容 8 位与 16 位最小寻址单元架构。
 */
#ifndef DPC_QMATH_H
#define DPC_QMATH_H

#include "L0/core/dpc_assert.h"
#include "L0/core/dpc_types.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Q15 与 Q31 边界及常用归一化常量。 */
#define DPC_Q15_MAX ((dpc_q15_t)32767)
#define DPC_Q15_MIN ((dpc_q15_t)(-32768))
#define DPC_Q31_MAX ((dpc_q31_t)2147483647L)
#define DPC_Q31_MIN ((dpc_q31_t)(-2147483647L - 1L))
#define DPC_Q15_ONE_HALF ((dpc_q15_t)16384)
#define DPC_Q15_INV_SQRT3 ((dpc_q15_t)18919)
#define DPC_Q15_SQRT3_2 ((dpc_q15_t)28378)

/** Q15 正交三角值，范围 [-32767, 32767] 对应 [-1, 1)。 */
typedef struct
{
    dpc_q15_t sin;   /**< 正弦 Q15。 */
    dpc_q15_t cos;   /**< 余弦 Q15。 */
} dpc_sincos_q15_t;

/** Q15 两相静止坐标系。 */
typedef struct
{
    dpc_q15_t alpha; /**< α 轴分量 Q15。 */
    dpc_q15_t beta;  /**< β 轴分量 Q15。 */
} dpc_ab_q15_t;

/** Q15 两相旋转坐标系。 */
typedef struct
{
    dpc_q15_t d;     /**< d 轴分量 Q15。 */
    dpc_q15_t q;     /**< q 轴分量 Q15。 */
} dpc_dq_q15_t;

/** @brief 将 int32 饱和限幅至 Q15 范围 [-32768, 32767]。
 *  @param[in] value 有符号 32 位中间值。
 *  @return 饱和后的 Q15 值。
 */
DPC_FORCE_INLINE dpc_q15_t dpc_sat_q15(int32_t value)
{
    if (value > (int32_t)DPC_Q15_MAX)
    {
        return DPC_Q15_MAX;
    }
    if (value < (int32_t)DPC_Q15_MIN)
    {
        return DPC_Q15_MIN;
    }
    return (dpc_q15_t)value;
}

/** @brief 将 int64 饱和限幅至 Q31 范围 [-2147483648, 2147483647]。
 *  @param[in] value 有符号 64 位中间值。
 *  @return 饱和后的 Q31 值。
 */
DPC_FORCE_INLINE dpc_q31_t dpc_sat_q31(int64_t value)
{
    if (value > (int64_t)DPC_Q31_MAX)
    {
        return DPC_Q31_MAX;
    }
    if (value < (int64_t)DPC_Q31_MIN)
    {
        return DPC_Q31_MIN;
    }
    return (dpc_q31_t)value;
}

/** @brief Q15 饱和加法。 */
DPC_FORCE_INLINE dpc_q15_t dpc_add_q15(dpc_q15_t a, dpc_q15_t b)
{
    return dpc_sat_q15((int32_t)a + (int32_t)b);
}

/** @brief Q15 饱和减法。 */
DPC_FORCE_INLINE dpc_q15_t dpc_sub_q15(dpc_q15_t a, dpc_q15_t b)
{
    return dpc_sat_q15((int32_t)a - (int32_t)b);
}

/** @brief Q15 舍入饱和乘法（Q15 * Q15 -> Q15）。 */
DPC_FORCE_INLINE dpc_q15_t dpc_mul_q15(dpc_q15_t a, dpc_q15_t b)
{
    const int32_t half    = (int32_t)16384;
    const int32_t scale   = (int32_t)32768L;
    const int32_t prod    = (int32_t)a * (int32_t)b;
    const int32_t rounded = (prod >= 0) ? ((prod + half) / scale) : -((-prod + half) / scale);
    return dpc_sat_q15(rounded);
}

/** @brief Q31 饱和加法。 */
DPC_FORCE_INLINE dpc_q31_t dpc_add_q31(dpc_q31_t a, dpc_q31_t b)
{
    return dpc_sat_q31((int64_t)a + (int64_t)b);
}

/** @brief Q31 饱和减法。 */
DPC_FORCE_INLINE dpc_q31_t dpc_sub_q31(dpc_q31_t a, dpc_q31_t b)
{
    return dpc_sat_q31((int64_t)a - (int64_t)b);
}

/** @brief Q31 舍入饱和乘法（Q31 * Q31 -> Q31）。 */
DPC_FORCE_INLINE dpc_q31_t dpc_mul_q31(dpc_q31_t a, dpc_q31_t b)
{
    const int64_t prod    = (int64_t)a * (int64_t)b;
    const int64_t divisor = (int64_t)1 << 31;
    const int64_t half    = (int64_t)1 << 30;
    const int64_t rounded = (prod >= 0) ? ((prod + half) / divisor) : -((-prod + half) / divisor);
    return dpc_sat_q31(rounded);
}

/** @brief 将标幺浮点 [-1, 1) 饱和转换为 Q15。 */
dpc_q15_t dpc_f32_to_q15(dpc_f32_t value);

/** @brief 将 Q15 转换为标幺浮点 [-1, 1)。 */
DPC_FORCE_INLINE dpc_f32_t dpc_q15_to_f32(dpc_q15_t value)
{
    return (dpc_f32_t)value * (1.0f / 32768.0f);
}

/** @brief 将标幺浮点 [-1, 1) 饱和转换为 Q31。 */
dpc_q31_t dpc_f32_to_q31(dpc_f32_t value);

/** @brief 将 Q31 转换为标幺浮点 [-1, 1)。 */
DPC_FORCE_INLINE dpc_f32_t dpc_q31_to_f32(dpc_q31_t value)
{
    return (dpc_f32_t)value * (1.0f / 2147483648.0f);
}

/** @brief 16 位无符号电角度（0..65535 对应 [0, 2π)）的 Q15 正余弦查表插值。
 *  @param[in] angle_u16 归一化电角度，自然回绕。
 *  @param[out] out 正余弦输出指针，非空。
 *  @note 零浮点、常数周期，65 点四分之一波表线性插值，误差 ≤ 5 LSB。
 */
void dpc_trig_sincos_q15(uint16_t angle_u16, dpc_sincos_q15_t *out);

/** @brief Q15 两相采样式 Clarke 变换（幅值不变）：α = a，β = (a + 2b)/√3。
 *  @param[in] ia A 相标幺电流 Q15。
 *  @param[in] ib B 相标幺电流 Q15。
 *  @param[out] ab α-β 输出指针，非空。
 */
DPC_FORCE_INLINE void dpc_clarke_q15(dpc_q15_t ia, dpc_q15_t ib, dpc_ab_q15_t *ab)
{
    DPC_ASSERT(ab != NULL);
    const int32_t half  = (int32_t)16384;
    const int32_t scale = (int32_t)32768L;
    const int32_t sum   = (int32_t)ia + (int32_t)2 * (int32_t)ib;
    const int32_t prod  = sum * (int32_t)DPC_Q15_INV_SQRT3;
    const int32_t beta  = (prod >= 0) ? ((prod + half) / scale) : -((-prod + half) / scale);
    ab->alpha           = ia;
    ab->beta            = dpc_sat_q15(beta);
}

/** @brief Q15 Park 变换：d = α·cos + β·sin，q = -α·sin + β·cos。
 *  @param[in] ab 静止两相量，非空。
 *  @param[in] sc 旋转角正余弦，非空。
 *  @param[out] dq 旋转两相量，非空。
 */
DPC_FORCE_INLINE void dpc_park_q15(const dpc_ab_q15_t *ab, const dpc_sincos_q15_t *sc, dpc_dq_q15_t *dq)
{
    DPC_ASSERT((ab != NULL) && (sc != NULL) && (dq != NULL));
    const int32_t half  = (int32_t)16384;
    const int32_t scale = (int32_t)32768L;
    const int32_t d_num = (int32_t)ab->alpha * (int32_t)sc->cos + (int32_t)ab->beta * (int32_t)sc->sin;
    const int32_t q_num = -(int32_t)ab->alpha * (int32_t)sc->sin + (int32_t)ab->beta * (int32_t)sc->cos;
    const int32_t d_val = (d_num >= 0) ? ((d_num + half) / scale) : -((-d_num + half) / scale);
    const int32_t q_val = (q_num >= 0) ? ((q_num + half) / scale) : -((-q_num + half) / scale);
    dq->d               = dpc_sat_q15(d_val);
    dq->q               = dpc_sat_q15(q_val);
}

/** @brief Q15 反 Park 变换：α = d·cos - q·sin，β = d·sin + q·cos。
 *  @param[in] dq 旋转两相量，非空。
 *  @param[in] sc 旋转角正余弦，非空。
 *  @param[out] ab 静止两相量，非空。
 */
DPC_FORCE_INLINE void dpc_inv_park_q15(const dpc_dq_q15_t *dq, const dpc_sincos_q15_t *sc, dpc_ab_q15_t *ab)
{
    DPC_ASSERT((dq != NULL) && (sc != NULL) && (ab != NULL));
    const int32_t half  = (int32_t)16384;
    const int32_t scale = (int32_t)32768L;
    const int32_t a_num = (int32_t)dq->d * (int32_t)sc->cos - (int32_t)dq->q * (int32_t)sc->sin;
    const int32_t b_num = (int32_t)dq->d * (int32_t)sc->sin + (int32_t)dq->q * (int32_t)sc->cos;
    const int32_t a_val = (a_num >= 0) ? ((a_num + half) / scale) : -((-a_num + half) / scale);
    const int32_t b_val = (b_num >= 0) ? ((b_num + half) / scale) : -((-b_num + half) / scale);
    ab->alpha           = dpc_sat_q15(a_val);
    ab->beta            = dpc_sat_q15(b_val);
}

#ifdef __cplusplus
}
#endif
#endif
