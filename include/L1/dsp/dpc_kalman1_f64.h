/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_kalman1_f32.h。 */
/** @file dpc_kalman1_f64.h
 *  @brief 标量随机游走卡尔曼滤波。
 */
#ifndef DPC_KALMAN1_F64_H
#define DPC_KALMAN1_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    dpc_f64_t estimate; /**< 当前估计，输入单位。 */
    dpc_f64_t variance; /**< 当前估计误差方差。 */
    dpc_f64_t q;        /**< 单步过程方差。 */
    dpc_f64_t r;        /**< 测量方差，严格正数。 */
} dpc_kalman1_f64_t;

/** @brief 初始化 1D 卡尔曼估计器。
 *  @param[out] kalman 实例，失败归零。
 *  @param[in] initial 有限初始估计，幅值≤1e6。
 *  @param[in] variance 有限非负先验方差，≤1e8。
 *  @param[in] q 有限过程方差，0..1e8。
 *  @param[in] r 有限正测量方差，0..1e8。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_kalman1_init_f64(dpc_kalman1_f64_t *kalman, dpc_f64_t initial,
                                   dpc_f64_t variance, dpc_f64_t q, dpc_f64_t r);

/** @brief 更新 x=x+K(z-x)，K=(P+Q)/(P+Q+R)。
 *  @param[in,out] kalman 已初始化独占实例。
 *  @param[in] measurement 有限测量，幅值≤1e6。
 *  @param[out] estimate 当前估计，失败置零。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 慢速路径每拍含除法，不作为 CLA 快环。
 */
dpc_status_t dpc_kalman1_run_f64(dpc_kalman1_f64_t *kalman, dpc_f64_t measurement,
                                  dpc_f64_t *estimate);

#ifdef __cplusplus
}
#endif
#endif
