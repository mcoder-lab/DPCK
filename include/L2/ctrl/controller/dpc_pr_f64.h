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
    dpc_f64_t ts;                                          /**< 采样时间 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f64_t kp;                                          /**< 比例增益，范围 [0, 1e6]。 */
    dpc_f64_t kr;                                          /**< 谐振增益，范围 [0, 1e6]。 */
    dpc_f64_t omega;                                       /**< 谐振中心角频率 [rad/s]，正且 ≤ 50000。 */
    dpc_f64_t bandwidth;                                   /**< 半带宽 [rad/s]，正且 ≤ omega。 */
    dpc_f64_t out_min;                                     /**< 输出下限。 */
    dpc_f64_t out_max;                                     /**< 输出上限。 */
} dpc_pr_cfg_f64_t;

/** Tustin 离散准 PR，与实际执行值反馈的两阶段 2P2Z 相容。 */
typedef struct
{
    dpc_2p2z_f64_t core;                                   /**< 预计算的补偿器及延时状态。 */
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


/** @brief 多谐波 PR 最多 4 支路，每支路为稳定准谐振节。 */
#define DPC_PR_MAX_HARMONICS 4u

typedef struct
{
    dpc_f64_t kr;                                          /**< 此谐波谐振增益 [0,1000]。 */
    dpc_f64_t bandwidth;                                   /**< 此谐波半带宽 [rad/s]，正且≤中心角频率。 */
    uint16_t  order;                                       /**< 正整数谐波倍频 [1,8]。 */
} dpc_pr_harmonic_f64_t;

typedef struct
{
    dpc_f64_t ts;                                          /**< 调用周期 [1e-6,1e-3] s。 */
    dpc_f64_t kp;                                          /**< 公共比例增益 [0,1000]。 */
    dpc_f64_t fundamental;                                 /**< 基频角速度 (0,2000] rad/s。 */
    dpc_f64_t out_min;                                     /**< 总输出下限 [-1e6,1e6]。 */
    dpc_f64_t out_max;                                     /**< 总输出上限。 */
    dpc_pr_harmonic_f64_t harmonic[DPC_PR_MAX_HARMONICS];  /**< 谐波表。 */
    uint16_t count;                                        /**< 有效谐波数 [1,4]。 */
} dpc_pr_bank_cfg_f64_t;

/** 多谐波状态，与老版单节 dpc_pr_f64_t 共存。 */
typedef struct
{
    dpc_pr_bank_cfg_f64_t cfg;                             /**< 经过验证的配置快照。 */
    dpc_pr_f64_t          resonator[DPC_PR_MAX_HARMONICS]; /**< 独立谐波状态。 */
} dpc_pr_bank_f64_t;

#if !DPC_TARGET_CLA
/** @brief 校验和设计最多四个准 PR 谐波。
 *  @param[out] bank 失败清零。
 *  @param[in] cfg 有限目标、谐波表及总输出边界。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 初始化设计系数；谐波输入频率与带宽均需满足旧 PR 约束。
 */
dpc_status_t dpc_pr_bank_init_f64(dpc_pr_bank_f64_t *bank,
                                   const dpc_pr_bank_cfg_f64_t *cfg);

/** @brief 基频动态重整定；所有谐波状态重置。
 *  @param[in,out] bank 有效实例，参数非法时保留旧状态。
 *  @param[in] fundamental 有限新角速度 [rad/s]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note 是带停环/同步边界要求的切换，不声称无扰。
 */
dpc_status_t dpc_pr_bank_retune_f64(dpc_pr_bank_f64_t *bank, dpc_f64_t fundamental);

/** @brief 运行多谐波 PI+准 PR，并限制总输出。
 *  @param[in,out] bank 有效独占状态。
 *  @param[in] error 有限误差，要求乘加可表示。
 *  @return 限幅总控制输出。
 *  @note 最多四节，CPU 固定上界，不动态分配，不隐式重设计。
 */
dpc_f64_t dpc_pr_bank_run_f64(dpc_pr_bank_f64_t *bank, dpc_f64_t error);

/** @brief 重新配置旧单节 PR 并清零延时状态。
 *  @param[in,out] pr 原实例，失败清零。
 *  @param[in] cfg 新配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_pr_retune_f64(dpc_pr_f64_t *pr, const dpc_pr_cfg_f64_t *cfg);

/** @brief 无扰在线更新单节准 PR 系数与限幅，保留延时状态。
 *  @param[in,out] pr 已初始化实例；失败时保持原系数和状态不变。
 *  @param[in] cfg 新的准 PR 配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_pr_update_cfg_f64(dpc_pr_f64_t *pr, const dpc_pr_cfg_f64_t *cfg);
#endif

#ifdef __cplusplus
}
#endif
#endif
