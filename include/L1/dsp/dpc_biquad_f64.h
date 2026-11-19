/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_biquad_f32.h。 */
/** @file dpc_biquad_f64.h
 *  @brief 单位分母首项的 DF2T 二阶节。
 */
#ifndef DPC_BIQUAD_F64_H
#define DPC_BIQUAD_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 系数均无量纲且有限，分母为 1 + a1 z⁻¹ + a2 z⁻²。 */
typedef struct
{
    dpc_f64_t b0;             /**< 分子常数项。 */
    dpc_f64_t b1;             /**< 分子 z⁻¹ 项。 */
    dpc_f64_t b2;             /**< 分子 z⁻² 项。 */
    dpc_f64_t a1;             /**< 分母 z⁻¹ 项。 */
    dpc_f64_t a2;             /**< 分母 z⁻² 项。 */
} dpc_biquad_cfg_f64_t;

/** DF2T 状态。各状态单位同信号。 */
typedef struct
{
    dpc_biquad_cfg_f64_t cfg; /**< 已校验的系数。 */
    dpc_f64_t            z1;  /**< 第一延时。 */
    dpc_f64_t            z2;  /**< 第二延时。 */
} dpc_biquad_f64_t;

/** @brief 校验二阶节并清零状态。
 *  @param[out] filter 实例，失败时清零。
 *  @param[in] cfg 有限且满足严格 Schur 稳定性的系数。
 *  @return 状态码。
 *  @note 初始化阶段，可重入。
 */
dpc_status_t dpc_biquad_init_f64(dpc_biquad_f64_t *filter, const dpc_biquad_cfg_f64_t *cfg);

/** @brief 执行一拍二阶节。
 *  @param[in,out] filter 有效实例。
 *  @param[in] input 有限输入，中间计算须可表示。
 *  @return 同单位输出。
 *  @note 快速环，可重入。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_biquad_run_f64(dpc_biquad_f64_t *filter, dpc_f64_t input)
{
    const dpc_f64_t out = filter->cfg.b0 * input + filter->z1;
    filter->z1          = filter->cfg.b1 * input - filter->cfg.a1 * out + filter->z2;
    filter->z2          = filter->cfg.b2 * input - filter->cfg.a2 * out;
    return out;
}

#ifdef __cplusplus
}
#endif
#endif
