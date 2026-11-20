/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_sogi_pll_f32.h
 *  @brief 固定标称频率的双线性 SOGI 正交生成及 SRF-PLL。
 */
#ifndef DPC_SOGI_PLL_F32_H
#define DPC_SOGI_PLL_F32_H

#include "L2/ctrl/observer/dpc_srf_pll_f32.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 单相 SOGI-PLL 配置。 */
typedef struct
{
    dpc_srf_pll_cfg_f32_t srf;         /**< 同步环的采样率和频率约束。 */
    dpc_f32_t             k;           /**< SOGI 阻尼系数，范围 (0, 3]。 */
    dpc_f32_t             input_scale; /**< 电网输入换算为标幺值的倍率，正有限。 */
} dpc_sogi_pll_cfg_f32_t;

/** SOGI 双线性积分状态和锁相环。 */
typedef struct
{
    dpc_srf_pll_f32_t pll;             /**< 正交 αβ 输入下的 SRF 环。 */
    dpc_f32_t         aa;              /**< 固定双线性更新系数。 */
    dpc_f32_t         ab;              /**< 固定双线性更新系数。 */
    dpc_f32_t         ba;              /**< 固定双线性更新系数。 */
    dpc_f32_t         bb;              /**< 固定双线性更新系数。 */
    dpc_f32_t         au;              /**< 输入和到 α 状态的系数。 */
    dpc_f32_t         bu;              /**< 输入和到 β 状态的系数。 */
    dpc_f32_t         scale;           /**< 电网值到标幺值的缩放系数。 */
    dpc_f32_t         previous;        /**< 上一拍标幺输入。 */
    dpc_ab_f32_t      quadrature;      /**< 双线性 SOGI 输出，单位标幺。 */
} dpc_sogi_pll_f32_t;

#if !DPC_TARGET_CLA
/** @brief 验证样本率、SOGI 阻尼和同步环参数，预计算六个系数。
 *  @param[out] sogi 实例，失败时清零。
 *  @param[in] cfg 采样率必须满足 Ts*omega_nom <= 0.5。
 *  @return 状态码。
 *  @note 仅初始化阶段进行除法。
 */
dpc_status_t dpc_sogi_pll_init_f32(dpc_sogi_pll_f32_t *sogi, const dpc_sogi_pll_cfg_f32_t *cfg);
#endif

/** @brief 单相输入的一拍 SOGI 与同步环计算。
 *  @param[in,out] sogi 独占实例。
 *  @param[in] sample 有限单相采样值，经 scale 归一化后绝对值不大于 2。
 *  @return 估计相位角 [rad]。
 *  @note SOGI 中心频率固定为 omega_nom，频率偏移将引入可测的静态相位误差。
 *        快速环无除法和动态分配，支持 CLA；异常采样由调用方保护。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_sogi_pll_run_f32(dpc_sogi_pll_f32_t *sogi, dpc_f32_t sample)
{
    const dpc_f32_t input  = sample * sogi->scale;
    const dpc_f32_t summed = sogi->previous + input;
    const dpc_f32_t alpha  = sogi->quadrature.alpha;
    const dpc_f32_t beta   = sogi->quadrature.beta;
    sogi->quadrature.alpha = sogi->aa * alpha + sogi->ab * beta + sogi->au * summed;
    sogi->quadrature.beta  = sogi->ba * alpha + sogi->bb * beta + sogi->bu * summed;
    sogi->previous         = input;
    return dpc_srf_pll_run_f32(&sogi->pll, &sogi->quadrature);
}


/** @brief 保留原 SOGI-PLL 系数，显式复位双线性和 PI 历史。
 *  @param[in,out] sogi 原实例。
 */
void dpc_sogi_pll_reset_f32(dpc_sogi_pll_f32_t *sogi);
/** @brief 有限值防护包装；不改旧运行接口。
 *  @param[in,out] sogi 有效独占实例。
 *  @param[in] sample 归一化后必须在 [-2,2] [pu]。
 *  @param[out] theta 估计角度 [rad]，错误归零。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE / DPC_ERR_PARAM。
 */
dpc_status_t dpc_sogi_pll_run_checked_f32(dpc_sogi_pll_f32_t *sogi,
                                           dpc_f32_t sample, dpc_f32_t *theta);
#ifdef __cplusplus
}
#endif
#endif
