/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_thd_f32.h。 */
/** @file dpc_thd_f64.h
 *  @brief 同步整周期窗 Goertzel 谐波总畸变率，最大 8 次。
 */
#ifndef DPC_THD_F64_H
#define DPC_THD_F64_H
#include "L1/dsp/dpc_goertzel_f64.h"
#ifdef __cplusplus
extern "C" {
#endif
#define DPC_THD_MAX_HARMONICS 8u
typedef struct
{
    dpc_goertzel_f64_t harmonic[DPC_THD_MAX_HARMONICS];/**< 1..8 次谐波频谱。 */
    uint16_t  count;  /**< 有效窗口读入数。 */
    uint16_t  window; /**< 采样窗口 [32,256]。 */
    uint16_t  order;  /**< 测量最高谐波 [2,8]。 */
} dpc_thd_f64_t;

/** @brief 初始化 1–order 号整周期 Goertzel 窗口。
 *  @param[out] thd 失败清零。
 *  @param[in] window 采样总点数 [32,256]。
 *  @param[in] order 最大谐波 [2,8]，严格小于 window/2。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 仅支持已同步基频采样，一窗口含准确一个周期。
 */
dpc_status_t dpc_thd_init_f64(dpc_thd_f64_t *thd, uint16_t window, uint16_t order);

/** @brief 消费每一拍有限样本，所有通道 O(8) 有界运行。
 *  @param[in,out] thd 独占窗口。
 *  @param[in] sample 有限输入幅值≤1000。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 必须先收满 window 再读取及重置。
 */
dpc_status_t dpc_thd_push_f64(dpc_thd_f64_t *thd, dpc_f64_t sample);

/** @brief 慢速收尾计算 THD = sqrt(sum(Ah²))/A1。
 *  @param[in] thd 满整周期窗。
 *  @param[out] ratio THD 非负比值，失败归零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_NUMERIC。
 *  @note 基波幅值为零时拒绝，包含 sqrt/div，不用于硬快环。
 */
dpc_status_t dpc_thd_read_f64(const dpc_thd_f64_t *thd, dpc_f64_t *ratio);

/** @brief 清窗口状态，保留频点参数。
 *  @param[in,out] thd 有效状态。
 */
void dpc_thd_reset_f64(dpc_thd_f64_t *thd);
#ifdef __cplusplus
}
#endif
#endif
