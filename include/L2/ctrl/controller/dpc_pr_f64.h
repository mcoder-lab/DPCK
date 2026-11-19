/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_pr_f32.h。 */
/** @file dpc_pr_f64.h
 *  @brief 带有限谐振带宽和两阶段抗饱和的准比例谐振控制器。
 */
#ifndef DPC_PR_F64_H
#define DPC_PR_F64_H

#include "L2/ctrl/controller/dpc_2p2z_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 准 PR 连续域设计参数。 */
typedef struct
{
    dpc_f64_t ts;        /**< 采样时间 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f64_t kp;        /**< 比例增益，非负。 */
    dpc_f64_t kr;        /**< 谐振增益，非负。 */
    dpc_f64_t omega;     /**< 谐振中心角频率 [rad/s]，正且 ≤ 2000。 */
    dpc_f64_t bandwidth; /**< 半带宽 [rad/s]，正且 ≤ omega。 */
    dpc_f64_t out_min;   /**< 输出下限。 */
    dpc_f64_t out_max;   /**< 输出上限。 */
} dpc_pr_cfg_f64_t;

/** Tustin 离散准 PR，与实际执行值反馈的两阶段 2P2Z 相容。 */
typedef struct
{
    dpc_2p2z_f64_t core; /**< 预计算的补偿器及延时状态。 */
} dpc_pr_f64_t;

#if !DPC_TARGET_CLA
/** @brief 连续域 kp+kr*(2*bw*s)/(s²+2*bw*s+omega²) 的 Tustin 离散化。
 *  @param[out] pr 实例，参数错误时清零。
 *  @param[in] cfg 有限参数及有效的输出上下限。
 *  @return 状态码。参数导致不可表示系数时返回 DPC_ERR_RANGE。
 *  @note 初始化阶段有除法；执行前应按系统闭环验证补偿带宽。
 */
dpc_status_t dpc_pr_init_f64(dpc_pr_f64_t *pr, const dpc_pr_cfg_f64_t *cfg);
#endif

/** @brief 更新一拍准 PR；饱和反馈到下一拍状态，避免积分式无限累加。
 *  @param[in,out] pr 已初始化实例，单写者。
 *  @param[in] error 有限反馈误差，中间乘积须可表示。
 *  @return 限幅后的控制输出。
 *  @note 固定时长，快速环/CLA。可用 core 两阶段接口提交 PWM 实际输出。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_pr_run_f64(dpc_pr_f64_t *pr, dpc_f64_t error)
{
    return dpc_2p2z_run_f64(&pr->core, error);
}

#ifdef __cplusplus
}
#endif
#endif
