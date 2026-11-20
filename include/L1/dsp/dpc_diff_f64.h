/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_diff_f32.h。 */
/** @file dpc_diff_f64.h
 *  @brief 预计算采样周期的一阶平滑微分。
 */
#ifndef DPC_DIFF_F64_H
#define DPC_DIFF_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    dpc_f64_t inv_ts;   /**< 周期倒数 [1/s]。 */
    dpc_f64_t alpha;    /**< 后向欧拉低通系数 [0,1]。 */
    dpc_f64_t previous; /**< 上一输入。 */
    dpc_f64_t out;      /**< 最近导数。 */
} dpc_diff_f64_t;

/** @brief 配置平滑微分器。
 *  @param[out] diff 实例，失败归零。
 *  @param[in] ts 正采样时间 [s]。
 *  @param[in] tau 正滤波时间常数 [s]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_diff_init_f64(dpc_diff_f64_t *diff, dpc_f64_t ts, dpc_f64_t tau);

/** @brief 单拍微分，恒定时间。
 *  @param[in,out] diff 已配置的独占实例。
 *  @param[in] input 有限输入且差分可表示。
 *  @return 滤波后的差分 [输入单位/s]。
 */
dpc_f64_t dpc_diff_run_f64(dpc_diff_f64_t *diff, dpc_f64_t input);

/** @brief 新输入平衡点上清零导数。
 *  @param[in,out] diff 有效实例。
 *  @param[in] input 有限初始输入。
 */
void dpc_diff_reset_f64(dpc_diff_f64_t *diff, dpc_f64_t input);

#ifdef __cplusplus
}
#endif
#endif
