/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_biquad_f32.h。 */
/** @file dpc_biquad_f64.h
 *  @brief 单位分母首项的 DF2T 二阶节。
 */
#ifndef DPC_BIQUAD_F64_H
#define DPC_BIQUAD_F64_H

#include "L0/core/dpc_assert.h"
#include "L0/core/dpc_types.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 系数均无量纲且有限，分母为 1 + a1 z⁻¹ + a2 z⁻²。 */
typedef struct
{
    dpc_f64_t b0;                                   /**< 分子常数项。 */
    dpc_f64_t b1;                                   /**< 分子 z⁻¹ 项。 */
    dpc_f64_t b2;                                   /**< 分子 z⁻² 项。 */
    dpc_f64_t a1;                                   /**< 分母 z⁻¹ 项。 */
    dpc_f64_t a2;                                   /**< 分母 z⁻² 项。 */
} dpc_biquad_cfg_f64_t;

/** DF2T 状态。各状态单位同信号。 */
typedef struct
{
    dpc_biquad_cfg_f64_t cfg;                       /**< 已校验的系数。 */
    dpc_f64_t            z1;                        /**< 第一延时。 */
    dpc_f64_t            z2;                        /**< 第二延时。 */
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
    DPC_ASSERT(filter != NULL);
    const dpc_f64_t out = filter->cfg.b0 * input + filter->z1;
    filter->z1          = dpc_flush_tiny_f64(filter->cfg.b1 * input - filter->cfg.a1 * out + filter->z2);
    filter->z2          = dpc_flush_tiny_f64(filter->cfg.b2 * input - filter->cfg.a2 * out);
    return out;
}

/** @brief 重设 DF2T 系数并清理延时状态，不保证跨配置连续性。
 *  @param[in,out] filter 现有实例，失败清零。
 *  @param[in] cfg 新稳定系数。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note 只能在停止滤波、同步切换或主循环持有实例时调用。
 */
dpc_status_t dpc_biquad_set_cfg_f64(dpc_biquad_f64_t *filter, const dpc_biquad_cfg_f64_t *cfg);

/** @brief 无扰在线更新 DF2T 系数，保留延时状态 z1/z2。
 *  @param[in,out] filter 现有实例；失败时保持原系数和状态不变。
 *  @param[in] cfg 新的 Schur 稳定系数。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_biquad_update_cfg_f64(dpc_biquad_f64_t *filter, const dpc_biquad_cfg_f64_t *cfg);

/** @brief RBJ 低通系数设计。
 *  @param[out] cfg 成功为 Schur 稳定的系数，失败清零。
 *  @param[in] cutoff 截止频率 [Hz]，严格 (0,0.5/Ts)。
 *  @param[in] ts 正采样时间 [s]。
 *  @param[in] q 品质因数，无量纲，范围 [0.3,10]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 初始化，三角函数和除法，非快环。
 */
dpc_status_t dpc_biquad_design_lowpass_f64(dpc_biquad_cfg_f64_t *cfg, dpc_f64_t cutoff,
                                            dpc_f64_t ts, dpc_f64_t q);

/** DF1 结构独立历史，避免修改原 DF2T ABI。 */
typedef struct
{
    dpc_biquad_cfg_f64_t cfg;                       /**< 二阶节系数。 */
    dpc_f64_t            x1;                        /**< 前一输入。 */
    dpc_f64_t            x2;                        /**< 前二输入。 */
    dpc_f64_t            y1;                        /**< 前一输出。 */
    dpc_f64_t            y2;                        /**< 前二输出。 */
} dpc_biquad_df1_f64_t;

/** @brief 初始化 DF1 二阶节。
 *  @param[out] filter DF1 实例，失败清零。
 *  @param[in] cfg Schur 稳定系数。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_biquad_df1_init_f64(dpc_biquad_df1_f64_t *filter,
                                      const dpc_biquad_cfg_f64_t *cfg);

/** @brief DF1 单拍滤波。
 *  @param[in,out] filter 有效独占状态。
 *  @param[in] input 有限输入、计算中间值可表示。
 *  @return 当前输出。
 */
dpc_f64_t dpc_biquad_df1_run_f64(dpc_biquad_df1_f64_t *filter, dpc_f64_t input);

/** 级联最多四个 DF2T 二阶节。 */
#define DPC_BIQUAD_MAX_STAGES 4u
typedef struct
{
    dpc_biquad_f64_t stages[DPC_BIQUAD_MAX_STAGES]; /**< 有序 DF2T 状态。 */
    uint16_t         count;                         /**< 节数 [1,4]。 */
} dpc_biquad_cascade_f64_t;

/** @brief 校验并初始化串联二阶节。
 *  @param[out] cascade 实例，失败清零。
 *  @param[in] cfg 至少 count 个稳定系数。
 *  @param[in] count 节数 [1,4]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_biquad_cascade_init_f64(dpc_biquad_cascade_f64_t *cascade,
                                          const dpc_biquad_cfg_f64_t *cfg, uint16_t count);

/** @brief 运行所有二阶节，最多四节。
 *  @param[in,out] cascade 有效独占级联。
 *  @param[in] input 有限输入且全部中间量可表示。
 *  @return 级联输出。
 */
dpc_f64_t dpc_biquad_cascade_run_f64(dpc_biquad_cascade_f64_t *cascade, dpc_f64_t input);

#ifdef __cplusplus
}
#endif
#endif
