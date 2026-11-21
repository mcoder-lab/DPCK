/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_notch_f32.h。 */
/** @file dpc_notch_f64.h
 *  @brief 可设计零点与极点带宽的二阶 Tustin 陷波器。
 */
#ifndef DPC_NOTCH_F64_H
#define DPC_NOTCH_F64_H

#include "L1/dsp/dpc_biquad_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 陷波器设计参数。中心频率以 Hz 给出。 */
typedef struct
{
    dpc_f64_t ts;             /**< 采样周期 [s]，范围 [1e-6,1e-3]。 */
    dpc_f64_t f_center;       /**< 中心频率 [Hz]，正且 ≤ 20000（且 ts*f_center < 0.25）。 */
    dpc_f64_t zero_damping;   /**< 分子阻尼，范围 [0,1)。 */
    dpc_f64_t pole_damping;   /**< 分母阻尼，范围 (zero_damping,1]。 */
} dpc_notch_cfg_f64_t;

/** 二阶 DF2T 状态。 */
typedef struct
{
    dpc_biquad_f64_t section; /**< 经过 Jury 稳定性验证的离散二阶节。 */
} dpc_notch_f64_t;

#if !DPC_TARGET_CLA
/** @brief 对 (s²+2*z0*w*s+w²)/(s²+2*zp*w*s+w²) 执行 Tustin 离散化。
 *  @param[out] notch 实例，失败时清零。
 *  @param[in] cfg 分子/分母阻尼及中心频率。
 *  @return 状态码。
 */
dpc_status_t dpc_notch_init_f64(dpc_notch_f64_t *notch, const dpc_notch_cfg_f64_t *cfg);
#endif

/** @brief 固定延时状态的二阶陷波器单拍。
 *  @param[in,out] notch 已初始化独占实例。
 *  @param[in] input 有限值。
 *  @return 与输入同量纲的滤波结果。
 *  @note 快速环；不分配内存、无除法。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_notch_run_f64(dpc_notch_f64_t *notch, dpc_f64_t input)
{
    return dpc_biquad_run_f64(&notch->section, input);
}

/** @brief 按新中心频率重新设计陷波器并清除历史。
 *  @param[in,out] notch 已初始化实例，失败归零。
 *  @param[in] cfg 完整新设计参数，包括中心频率 [Hz]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 这不是无扰过渡；切换前停环、交叉淡化或由上层仲裁。
 */
dpc_status_t dpc_notch_retune_f64(dpc_notch_f64_t *notch, const dpc_notch_cfg_f64_t *cfg);

/** @brief 频率自适应无扰更新陷波器系数，保留二阶节延时状态。
 *  @param[in,out] notch 已初始化实例；失败时保持原系数和状态不变。
 *  @param[in] cfg 新的中心频率与阻尼配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_notch_update_cfg_f64(dpc_notch_f64_t *notch, const dpc_notch_cfg_f64_t *cfg);

/** @brief 仅清状态但保持陷波器系数。
 *  @param[in,out] notch 已初始化独占实例。
 */
void dpc_notch_reset_f64(dpc_notch_f64_t *notch);

#ifdef __cplusplus
}
#endif
#endif
