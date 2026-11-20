/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_thresh_f32.h。 */
/** @file dpc_thresh_f64.h
 *  @brief 高阈值滞回与连续采样资格判定。
 */
#ifndef DPC_THRESH_F64_H
#define DPC_THRESH_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 阈值监测的独占状态。 */
typedef struct
{
    dpc_f64_t trip;         /**< 触发阈值，单位同输入。 */
    dpc_f64_t release;      /**< 释放阈值，单位同输入，≤ trip。 */
    uint32_t  samples;      /**< 连续越界拍数阈值 [拍]，至少 1。 */
    uint32_t  count;        /**< 当前连续越界拍数 [拍]，最大 samples。 */
    uint32_t  active;       /**< 已触发为 1，正常为 0。 */
} dpc_thresh_f64_t;

/** @brief 配置过高阈值监测。
 *  @param[out] thresh 实例，失败清零。
 *  @param[in] trip 有限触发阈值。
 *  @param[in] release 有限释放阈值，≤ trip。
 *  @param[in] samples 连续越界拍数 [拍]，大于零。
 *  @return 状态码。
 *  @note 初始化。
 */
dpc_status_t dpc_thresh_init_f64(dpc_thresh_f64_t *thresh, dpc_f64_t trip, dpc_f64_t release, uint32_t samples);

/** @brief 对一拍判定阈值状态。
 *  @param[in,out] thresh 独占实例。
 *  @param[in] sample 有限输入。
 *  @return 0 或 1。非有限输入立即触发。
 *  @note 快速环，常数复杂度。
 */
uint32_t dpc_thresh_run_f64(dpc_thresh_f64_t *thresh, dpc_f64_t sample);


#define DPC_THRESH_OK 0u
#define DPC_THRESH_LOW 1u
#define DPC_THRESH_HIGH 2u
#define DPC_THRESH_NUMERIC 3u

/** @brief 独立高/低阈值以及双向恢复的范围保护实例。 */
typedef struct
{
    dpc_f64_t low_trip;     /**< 低限触发门限 [物理单位]。 */
    dpc_f64_t low_release;  /**< 低限退出门限，严格更高。 */
    dpc_f64_t high_release; /**< 高限退出门限。 */
    dpc_f64_t high_trip;    /**< 高限触发门限，严格更高。 */
    uint32_t  trip_need;    /**< 触发去抖 [拍]。 */
    uint32_t  release_need; /**< 恢复去抖 [拍]。 */
    uint32_t  count;        /**< 当前连续资格计数。 */
    uint16_t  state;        /**< 0 正常、1 低、2 高、3 非有限锁存。 */
    uint16_t  pending;      /**< 本次连续计数的低/高方向。 */
} dpc_thresh_window_f64_t;

/** @brief 初始化上下限，失败归零。
 *  @param[out] guard 独占状态。
 *  @param[in] low_trip 低限触发阈值。
 *  @param[in] low_release 低限释放阈值；严格大于 low_trip。
 *  @param[in] high_release 高限释放阈值，严格小于 high_trip。
 *  @param[in] high_trip 高限触发阈值，严格大于 high_release。
 *  @param[in] trip_need 连续触发样本 [1,1e6]。
 *  @param[in] release_need 连续恢复样本 [1,1e6]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_thresh_window_init_f64(dpc_thresh_window_f64_t *guard,
                                         dpc_f64_t low_trip, dpc_f64_t low_release,
                                         dpc_f64_t high_release, dpc_f64_t high_trip,
                                         uint32_t trip_need, uint32_t release_need);

/** @brief 软件双阈值有界判定。
 *  @param[in,out] guard 有效独占实例。
 *  @param[in] sample 物理测量，非有限值锁存 NUMERIC。
 *  @return DPC_THRESH_OK/LOW/HIGH/NUMERIC。
 */
uint16_t dpc_thresh_window_run_f64(dpc_thresh_window_f64_t *guard, dpc_f64_t sample);

/** @brief 完成停机仲裁后重置去抖和状态，不更改门限。
 *  @param[in,out] guard 有效状态。
 */
void dpc_thresh_window_reset_f64(dpc_thresh_window_f64_t *guard);

#ifdef __cplusplus
}
#endif
#endif
