/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_sdft_f32.h。 */
/** @file dpc_sdft_f64.h
 *  @brief 最多 64 点单频滑动 DFT 与显式重基准。
 */
#ifndef DPC_SDFT_F64_H
#define DPC_SDFT_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_SDFT_MAX_WINDOW 64u

typedef struct
{
    dpc_f64_t ring[DPC_SDFT_MAX_WINDOW]; /**< 最近窗口样本。 */
    dpc_f64_t cos_omega;                 /**< cos(2πk/N)。 */
    dpc_f64_t sin_omega;                 /**< sin(2πk/N)。 */
    dpc_f64_t real;                      /**< 最新样本相位为零的实部。 */
    dpc_f64_t imag;                      /**< 最新样本相位为零的虚部。 */
    uint16_t  window;                    /**< 窗长 4..64。 */
    uint16_t  next;                      /**< 下次写入索引。 */
    uint16_t  filled;                    /**< 已填样本数。 */
} dpc_sdft_f64_t;

/** @brief 配置单频滑动 DFT。
 *  @param[out] sdft 实例，失败清零。
 *  @param[in] window 窗长 [4,64]。
 *  @param[in] bin 频点索引 [0,window/2]。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 初始化，三角函数在此预计算。
 */
dpc_status_t dpc_sdft_init_f64(dpc_sdft_f64_t *sdft, uint16_t window, uint16_t bin);

/** @brief O(1) 滑窗频率更新。
 *  @param[in,out] sdft 已初始化独占状态。
 *  @param[in] sample 有限输入，幅值≤1000。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note 快路径恒定次数，可能数值漂移，需由低频任务调用 rebase。
 */
dpc_status_t dpc_sdft_push_f64(dpc_sdft_f64_t *sdft, dpc_f64_t sample);

/** @brief 最多 64 项窗口慢速重算，消除递推相位和幅值漂移。
 *  @param[in,out] sdft 有效状态。
 *  @return DPC_OK 或 DPC_ERR_PARAM。
 *  @note CPU 后台/窗口边界，运行时间随配置窗口有界变化。
 */
dpc_status_t dpc_sdft_rebase_f64(dpc_sdft_f64_t *sdft);

#ifdef __cplusplus
}
#endif
#endif
