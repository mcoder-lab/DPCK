/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_basic_f32.h。 */
/** @file dpc_basic_f64.h
 *  @brief 双精度基本数值运算。
 */
#ifndef DPC_BASIC_F64_H
#define DPC_BASIC_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
 * @brief 将有限值限制到闭区间。
 * @param[in] value 有限输入，单位由调用者定义。
 * @param[in] lower 有限下界，单位同输入，必须 ≤ upper。
 * @param[in] upper 有限上界，单位同输入。
 * @return 限幅值，范围 [lower, upper]。
 * @note 任意上下文，执行时间有界，可重入。
 */
    DPC_FORCE_INLINE dpc_f64_t dpc_clamp_f64(dpc_f64_t value, dpc_f64_t lower, dpc_f64_t upper)
    {
        dpc_f64_t bounded = (value > upper) ? upper : value;
        return (bounded < lower) ? lower : bounded;
    }

#ifdef __cplusplus
}
#endif
#endif
