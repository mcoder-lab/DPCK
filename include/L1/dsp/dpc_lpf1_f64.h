/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_lpf1_f32.h。 */
/** @file dpc_lpf1_f64.h
 *  @brief 一阶低通，运行参数预计算。
 */
#ifndef DPC_LPF1_F64_H
#define DPC_LPF1_F64_H

#include "L0/core/dpc_assert.h"
#include "L0/core/dpc_types.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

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

/** @brief 无扰在线更新一阶低通时间常数，保留当前输出状态。
 *  @param[in,out] filter 已初始化实例；失败时保持原参数与状态不变。
 *  @param[in] ts 采样时间 [s]，正有限。
 *  @param[in] tau 新时间常数 [s]，正有限。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_lpf1_update_cfg_f64(dpc_lpf1_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau);
#endif

/** @brief 执行一拍 y += α·(x-y)。
 *  @param[in,out] filter 已初始化的独占状态。
 *  @param[in] input 有限输入，差值须可表示。
 *  @return 同单位滤波值。
 *  @note 快速环，可重入，仅 CPU 双精度执行。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_lpf1_run_f64(dpc_lpf1_f64_t *filter, dpc_f64_t input)
{
    DPC_ASSERT(filter != NULL);
    filter->out = dpc_flush_tiny_f64(filter->out + filter->alpha * (input - filter->out));
    return filter->out;
}

/** @brief 在新输入平衡点复位输出（保留滤波系数）。
 *  @param[in,out] filter 有效实例。
 *  @param[in] output 有限安全初始输出。
 *  @note 任何上下文恒定时间，可由主任务在同步边界调用。
 */
DPC_FORCE_INLINE void dpc_lpf1_reset_f64(dpc_lpf1_f64_t *filter, dpc_f64_t output)
{
    filter->out = output;
}

/** 双线性 Tustin 一阶低通独立状态，原 BE 状态布局保持不变。 */
typedef struct
{
    dpc_f64_t alpha; /**< Ts/(2*tau+Ts)，范围 (0,1)。 */
    dpc_f64_t prev;  /**< 上次输入。 */
    dpc_f64_t out;   /**< 上次输出。 */
} dpc_lpf1_tustin_f64_t;

/** @brief 预计算 Tustin 低通系数。
 *  @param[out] filter 初始化失败归零。
 *  @param[in] ts 有限正采样周期 [s]。
 *  @param[in] tau 有限正时间常数 [s]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 初始化；保留原 dpc_lpf1_init_f64 后向欧拉默认行为。
 */
dpc_status_t dpc_lpf1_tustin_init_f64(dpc_lpf1_tustin_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau);

/** @brief 无扰在线更新 Tustin 一阶低通时间常数，保留 prev/out 状态。
 *  @param[in,out] filter 已初始化实例；失败时保持原参数与状态不变。
 *  @param[in] ts 采样时间 [s]，正有限。
 *  @param[in] tau 新时间常数 [s]，正有限。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_lpf1_tustin_update_cfg_f64(dpc_lpf1_tustin_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau);

/** @brief 双线性一阶低通 y+=a*(x[n]+x[n-1]-2*y)。
 *  @param[in,out] filter 已初始化独占状态。
 *  @param[in] input 有限且运算结果可表示。
 *  @return 当前滤波输出。
 *  @note 快环有界。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_lpf1_tustin_run_f64(dpc_lpf1_tustin_f64_t *filter, dpc_f64_t input)
{
    filter->out = dpc_flush_tiny_f64(filter->out +
                                     filter->alpha * (input + filter->prev - 2.0 * filter->out));
    filter->prev = input;
    return filter->out;
}

/** @brief Tustin 状态复位，保留系数。
 *  @param[in,out] filter 有效实例。
 *  @param[in] input 有限重启平衡值。
 */
DPC_FORCE_INLINE void dpc_lpf1_tustin_reset_f64(dpc_lpf1_tustin_f64_t *filter, dpc_f64_t input)
{
    filter->prev = input;
    filter->out = input;
}

#ifdef __cplusplus
}
#endif
#endif
