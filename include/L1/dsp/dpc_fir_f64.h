/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_fir_f32.h。 */
/** @file dpc_fir_f64.h
 *  @brief 最多 32 抽头的固定尺寸 FIR。
 */
#ifndef DPC_FIR_F64_H
#define DPC_FIR_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_FIR_MAX_TAPS 32u

typedef struct
{
    dpc_f64_t taps[DPC_FIR_MAX_TAPS];    /**< 只读复制后系数。 */
    dpc_f64_t history[DPC_FIR_MAX_TAPS]; /**< 环形样本历史。 */
    uint16_t  count;                     /**< 有效抽头数 1..32。 */
    uint16_t  next;                      /**< 下一写入位置。 */
} dpc_fir_f64_t;

/** @brief 复制有限 FIR 抽头。
 *  @param[out] filter 实例，失败清零。
 *  @param[in] taps 已设计的只读系数，有限且各项幅值≤1000。
 *  @param[in] count 系数个数 [1,32]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_fir_init_f64(dpc_fir_f64_t *filter, const dpc_f64_t *taps, uint16_t count);

/** @brief 输入一个样本并计算一拍 FIR。
 *  @param[in,out] filter 有效独占实例。
 *  @param[in] input 有限样本，幅值≤1e6。
 *  @param[out] output 成功为卷积结果，失败清零。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 路径最多 32 次乘加；实际 WCET 需测量。
 */
dpc_status_t dpc_fir_run_f64(dpc_fir_f64_t *filter, dpc_f64_t input, dpc_f64_t *output);

/** @brief 清除样本历史但保留系数。
 *  @param[in,out] filter 已配置实例。
 */
void dpc_fir_reset_f64(dpc_fir_f64_t *filter);

#ifdef __cplusplus
}
#endif
#endif
