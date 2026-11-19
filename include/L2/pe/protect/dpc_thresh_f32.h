/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_thresh_f32.h
 *  @brief 高阈值滞回与连续采样资格判定。
 */
#ifndef DPC_THRESH_F32_H
#define DPC_THRESH_F32_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /** 阈值监测的独占状态。 */
    typedef struct
    {
        dpc_f32_t trip;    /**< 触发阈值，单位同输入。 */
        dpc_f32_t release; /**< 释放阈值，单位同输入，≤ trip。 */
        uint32_t  samples; /**< 连续越界拍数阈值 [拍]，至少 1。 */
        uint32_t  count;   /**< 当前连续越界拍数 [拍]，最大 samples。 */
        uint32_t  active;  /**< 已触发为 1，正常为 0。 */
    } dpc_thresh_f32_t;

    /** @brief 配置过高阈值监测。
 *  @param[out] thresh 实例，失败清零。
 *  @param[in] trip 有限触发阈值。
 *  @param[in] release 有限释放阈值，≤ trip。
 *  @param[in] samples 连续越界拍数 [拍]，大于零。
 *  @return 状态码。
 *  @note 初始化。
 */
    dpc_status_t dpc_thresh_init_f32(dpc_thresh_f32_t *thresh, dpc_f32_t trip, dpc_f32_t release,
                                     uint32_t samples);

    /** @brief 对一拍判定阈值状态。
 *  @param[in,out] thresh 独占实例。
 *  @param[in] sample 有限输入。
 *  @return 0 或 1。非有限输入立即触发。
 *  @note 快速环，常数复杂度。
 */
    uint32_t dpc_thresh_run_f32(dpc_thresh_f32_t *thresh, dpc_f32_t sample);

#ifdef __cplusplus
}
#endif
#endif
