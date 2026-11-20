/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_goertzel_f32.h。 */
/** @file dpc_goertzel_f64.h
 *  @brief 最多 256 点的单频 Goertzel DFT。
 */
#ifndef DPC_GOERTZEL_F64_H
#define DPC_GOERTZEL_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_GOERTZEL_MAX_WINDOW 256u

typedef struct
{
    dpc_f64_t coefficient; /**< 二倍 cos(2πk/N)。 */
    dpc_f64_t cos_omega;   /**< 固定角余弦。 */
    dpc_f64_t sin_omega;   /**< 固定角正弦。 */
    dpc_f64_t q1;          /**< 前一递推状态。 */
    dpc_f64_t q2;          /**< 前二递推状态。 */
    uint16_t  window;      /**< 4..256。 */
    uint16_t  count;       /**< 已采样点数。 */
} dpc_goertzel_f64_t;

/** @brief 绑定窗口与单个 DFT 频率索引。
 *  @param[out] dsp 实例，失败清零。
 *  @param[in] window 总样本数 [4,256]。
 *  @param[in] bin 频点索引 [0,window/2]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 初始化含三角函数。
 */
dpc_status_t dpc_goertzel_init_f64(dpc_goertzel_f64_t *dsp, uint16_t window, uint16_t bin);

/** @brief 消费一个有限样本，最多 window 点。
 *  @param[in,out] dsp 独占状态。
 *  @param[in] sample 有限样本，幅值≤1000。
 *  @return DPC_OK、DPC_ERR_RANGE 或 DPC_ERR_STATE。
 *  @note 单拍常数工作量，缓存结果后显式 reset。
 */
dpc_status_t dpc_goertzel_push_f64(dpc_goertzel_f64_t *dsp, dpc_f64_t sample);

/** @brief 计算相对最新窗口样本的频率复数结果。
 *  @param[in] dsp 已填满窗口。
 *  @param[out] real 未归一化实部。
 *  @param[out] imag 未归一化虚部。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_STATE。
 *  @note CPU 慢速/窗口收尾操作。
 */
dpc_status_t dpc_goertzel_result_f64(const dpc_goertzel_f64_t *dsp,
                                      dpc_f64_t *real, dpc_f64_t *imag);

/** @brief 清零计数与状态以开始新窗口。
 *  @param[in,out] dsp 已初始化实例。
 */
void dpc_goertzel_reset_f64(dpc_goertzel_f64_t *dsp);

#ifdef __cplusplus
}
#endif
#endif
