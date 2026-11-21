/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_fastmath_f32.h。 */
/** @file dpc_fastmath_f64.h
 *  @brief CPU 通用数值函数；sqrt/rsqrt 使用 L0 数学后端。
 */
#ifndef DPC_FASTMATH_F64_H
#define DPC_FASTMATH_F64_H

#include "L0/core/dpc_math_backend_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 非零有限输入的倒数。
 *  @param[in] value 有限非零值，要求 1/value 可表示。
 *  @return 倒数，同单位倒数。
 *  @note CPU 有界慢速路径，调用方校验输入域。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_fastmath_recip_f64(dpc_f64_t value)
{
    return 1.0 / value;
}

/** @brief 有限非负值开方。
 *  @param[in] value 有限非负值。
 *  @return 平方根。
 *  @note CPU 有界执行，周期依赖 L0 后端。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_fastmath_sqrt_f64(dpc_f64_t value)
{
    return dpc_port_sqrt_fast_f64(value);
}

/** @brief 严格正有限值的平方根倒数。
 *  @param[in] value 正有限值，返回值必须可表示。
 *  @return 平方根倒数。
 *  @note CPU 有界执行，周期依赖 L0 后端。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_fastmath_rsqrt_f64(dpc_f64_t value)
{
    return dpc_port_rsqrt_f64(value);
}

/** @brief 稳定计算二维有限向量模长（缩放避免平方溢出）。
 *  @param[in] x 有限输入，同 y 单位。
 *  @param[in] y 有限输入，同 x 单位。
 *  @param[out] magnitude 成功为非负模长，失败归零。
 *  @return DPC_OK、DPC_ERR_PARAM、DPC_ERR_NUMERIC。
 *  @note CPU 慢速路径，执行有界但包含除法与 sqrt；不用于 CLA。
 */
dpc_status_t dpc_fastmath_hypot_f64(dpc_f64_t x, dpc_f64_t y, dpc_f64_t *magnitude);

#ifdef __cplusplus
}
#endif
#endif
