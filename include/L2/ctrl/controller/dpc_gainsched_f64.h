/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_gainsched_f32.h。 */
/** @file dpc_gainsched_f64.h
 *  @brief 两节点线性调度增益，保留原有 PI 参数状态。
 */
#ifndef DPC_GAINSCHED_F64_H
#define DPC_GAINSCHED_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    dpc_f64_t low;               /**< 调度轴下界，有限。 */
    dpc_f64_t high;              /**< 调度轴上界，严格大于 low。 */
    dpc_f64_t kp_low;            /**< 下界比例增益 [0,1000]。 */
    dpc_f64_t kp_high;/**< 上界比例增益 [0,1000]。 */
    dpc_f64_t ki_low;            /**< 下界积分增益 [0,1000]。 */
    dpc_f64_t ki_high;/**< 上界积分增益 [0,1000]。 */
} dpc_gainsched_cfg_f64_t;

typedef struct
{
    dpc_gainsched_cfg_f64_t cfg; /**< 拷贝过的端点与增益。 */
    dpc_f64_t inv_span;          /**< 轴差倒数。 */
} dpc_gainsched_f64_t;

/** @brief 绑定两个增益端点。
 *  @param[out] sched 配置目标，失败清零。
 *  @param[in] cfg 有限端点，轴限 ±1e6，增益范围 [0,1000]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_gainsched_init_f64(dpc_gainsched_f64_t *sched,
                                    const dpc_gainsched_cfg_f64_t *cfg);

/** @brief 按调度量线性插值，边界值外保持最近端点。
 *  @param[in] sched 已配置调度实例。
 *  @param[in] metric 有限调度量。
 *  @param[out] kp 按值输出比例增益。
 *  @param[out] ki 按值输出积分增益。
 *  @note 常数时间，无除法。调用方负责控制器无扰参数交接。
 */
void dpc_gainsched_run_f64(const dpc_gainsched_f64_t *sched, dpc_f64_t metric,
                           dpc_f64_t *kp, dpc_f64_t *ki);

#ifdef __cplusplus
}
#endif
#endif
