/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_symcomp_f32.h。 */
/** @file dpc_symcomp_f64.h
 *  @brief 复数三相对称分量分解。
 */
#ifndef DPC_SYMCOMP_F64_H
#define DPC_SYMCOMP_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    dpc_f64_t re;                       /**< 复数实部。 */
    dpc_f64_t im;                       /**< 复数虚部。 */
} dpc_symcomp_complex_f64_t;

typedef struct
{
    dpc_symcomp_complex_f64_t zero;     /**< 零序。 */
    dpc_symcomp_complex_f64_t positive; /**< 正序。 */
    dpc_symcomp_complex_f64_t negative; /**< 负序。 */
} dpc_symcomp_f64_t;

/** @brief 计算 3 相复数的零/正/负序分量。
 *  @param[in] a A 相有限复数。
 *  @param[in] b B 相有限复数。
 *  @param[in] c C 相有限复数。
 *  @param[out] result 失败清零。
 *  @return DPC_OK 或 DPC_ERR_PARAM。
 *  @note CPU 有界运算，输入幅值约束为每实虚分量≤1e6。
 */
dpc_status_t dpc_symcomp_run_f64(const dpc_symcomp_complex_f64_t *a,
                                  const dpc_symcomp_complex_f64_t *b,
                                  const dpc_symcomp_complex_f64_t *c,
                                  dpc_symcomp_f64_t *result);

#ifdef __cplusplus
}
#endif
#endif
