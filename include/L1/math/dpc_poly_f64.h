/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_poly_f32.h。 */
/** @file dpc_poly_f64.h
 *  @brief CPU 有界系数多项式，Horner 升幂求值。
 */
#ifndef DPC_POLY_F64_H
#define DPC_POLY_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 多项式最高 15 次，系数总数至多 16。 */
#define DPC_POLY_MAX_COEFF_F64 16u

/** 只读系数实例，p(x)=c[0]+c[1]x+...。 */
typedef struct
{
    const dpc_f64_t *coeff; /**< 有限升幂系数，生命周期由调用者保证。 */
    uint16_t         count; /**< 系数个数 [个]，1 至 16。 */
} dpc_poly_f64_t;

/** @brief 校验并绑定只读系数。
 *  @param[out] poly 实例，非空；失败清零。
 *  @param[in] coeff 升幂系数数组，有限且绝对值不超过 1e6。
 *  @param[in] count 系数个数，1 至 16。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 初始化，最多扫描 16 项。
 */
dpc_status_t dpc_poly_init_f64(dpc_poly_f64_t *poly, const dpc_f64_t *coeff, uint16_t count);

/** @brief Horner 计算升幂多项式。
 *  @param[in] poly 已初始化且系数不再被修改的实例。
 *  @param[in] x 有限求值点，绝对值不超过 1e3。
 *  @param[out] result 结果，失败归零。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 慢速路径，最多 16 次迭代，无动态分配。
 */
dpc_status_t dpc_poly_eval_f64(const dpc_poly_f64_t *poly, dpc_f64_t x, dpc_f64_t *result);

#ifdef __cplusplus
}
#endif
#endif
