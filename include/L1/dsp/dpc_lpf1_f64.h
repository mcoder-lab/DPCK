/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_lpf1_f32.h。 */
/** @file dpc_lpf1_f64.h
 *  @brief 一阶低通，运行参数预计算。
 */
#ifndef DPC_LPF1_F64_H
#define DPC_LPF1_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 一阶低通状态。 */
typedef struct
{
    dpc_f64_t alpha; /**< 平滑系数 [-]，范围 (0, 1]。 */
    dpc_f64_t out;   /**< 最近输出，单位同输入。 */
} dpc_lpf1_f64_t;

#if !DPC_TARGET_CLA
/** @brief 使用后向欧拉配置低通。
 *  @param[out] filter 实例；失败置零。
 *  @param[in] ts 采样时间 [s]，正有限。
 *  @param[in] tau 时间常数 [s]，正有限。
 *  @return 状态码。
 *  @note 初始化阶段，可重入。
 */
dpc_status_t dpc_lpf1_init_f64(dpc_lpf1_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau);
#endif

/** @brief 执行一拍 y += α·(x-y)。
 *  @param[in,out] filter 已初始化的独占状态。
 *  @param[in] input 有限输入，差值须可表示。
 *  @return 同单位滤波值。
 *  @note 快速环，可重入，仅 CPU 双精度执行。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_lpf1_run_f64(dpc_lpf1_f64_t *filter, dpc_f64_t input)
{
    filter->out += filter->alpha * (input - filter->out);
    return filter->out;
}

#ifdef __cplusplus
}
#endif
#endif
