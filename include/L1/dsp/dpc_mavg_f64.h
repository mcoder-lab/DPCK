/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_mavg_f32.h。 */
/** @file dpc_mavg_f64.h
 *  @brief 64 点以内递推移动平均，独占定长环形缓冲。
 */
#ifndef DPC_MAVG_F64_H
#define DPC_MAVG_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_MAVG_MAX_TAPS 64u

typedef struct
{
    dpc_f64_t ring[DPC_MAVG_MAX_TAPS]; /**< 样本历史，未用元素为零。 */
    dpc_f64_t sum;                     /**< 滑动总和。 */
    dpc_f64_t compensation;            /**< TwoSum 舍入补偿，扩展总和为 sum - compensation。 */
    uint16_t  window;                  /**< 窗长 1..64。 */
    uint16_t  index;                   /**< 下一写入索引。 */
    uint16_t  filled;                  /**< 已写入样本数。 */
} dpc_mavg_f64_t;

/** @brief 初始化固定窗口。
 *  @param[out] filter 失败时清零。
 *  @param[in] window 窗口点数 1..64。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_mavg_init_f64(dpc_mavg_f64_t *filter, uint16_t window);

/** @brief O(1) 滑窗平均，样本不足时除以实际已填点数。
 *  @param[in,out] filter 已初始化实例。
 *  @param[in] input 有限输入，|input| <= 1e6。
 *  @param[out] value 成功输出当前窗口均值；失败归零。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 路径有界、无窗口重算；分母为固定预定义整数。
 */
dpc_status_t dpc_mavg_run_f64(dpc_mavg_f64_t *filter, dpc_f64_t input, dpc_f64_t *value);

/** @brief 低频重新汇总窗口并重建补偿，用于长期抑制数值漂移。
 *  @param[in,out] filter 已初始化实例。
 *  @return DPC_OK 或 DPC_ERR_PARAM。
 *  @note CPU 维护路径，最多 64 次累加，不属于快环。
 */
dpc_status_t dpc_mavg_rebase_f64(dpc_mavg_f64_t *filter);

#ifdef __cplusplus
}
#endif
#endif
