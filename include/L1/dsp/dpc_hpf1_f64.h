/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_hpf1_f32.h。 */
/** @file dpc_hpf1_f64.h
 *  @brief 一阶高通，后向欧拉或 Tustin 预计算。
 */
#ifndef DPC_HPF1_F64_H
#define DPC_HPF1_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 高通的两个离散方法。 */
#define DPC_HPF1_BE 0u
#define DPC_HPF1_TUSTIN 1u

/** 独占高通状态。 */
typedef struct
{
    dpc_f64_t alpha; /**< 一阶衰减系数 [0,1]。 */
    dpc_f64_t prev;  /**< 上一输入。 */
    dpc_f64_t out;   /**< 上一输出。 */
} dpc_hpf1_f64_t;

/** @brief 初始化高通。
 *  @param[out] filter 失败时清零。
 *  @param[in] ts 正有限采样周期 [s]。
 *  @param[in] tau 正有限时间常数 [s]。
 *  @param[in] method DPC_HPF1_BE 或 DPC_HPF1_TUSTIN。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 初始化，使用除法；不进入 CLA 快速环。
 */
dpc_status_t dpc_hpf1_init_f64(dpc_hpf1_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau,
                                uint16_t method);

/** @brief 执行 y[n] = alpha * (y[n-1] + x[n] - x[n-1])。
 *  @param[in,out] filter 有效独占实例。
 *  @param[in] input 有限输入，中间表达式可表示。
 *  @return 高通输出，单位同输入。
 *  @note 同号输入先求相邻样本之差，异号输入先累加历史输出。恒定工作量，允许快速环。
 */
dpc_f64_t dpc_hpf1_run_f64(dpc_hpf1_f64_t *filter, dpc_f64_t input);

/** @brief 清除高通历史，但保留离散系数。
 *  @param[in,out] filter 有效实例。
 *  @param[in] input 新输入平衡点，有限。
 */
void dpc_hpf1_reset_f64(dpc_hpf1_f64_t *filter, dpc_f64_t input);

#ifdef __cplusplus
}
#endif
#endif
