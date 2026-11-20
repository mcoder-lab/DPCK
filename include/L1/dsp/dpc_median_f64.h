/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_median_f32.h。 */
/** @file dpc_median_f64.h
 *  @brief 3 或 5 点有限窗口中值滤波。
 */
#ifndef DPC_MEDIAN_F64_H
#define DPC_MEDIAN_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    dpc_f64_t history[5]; /**< 固定五元素缓冲，未填部分为零。 */
    uint16_t  window;     /**< 仅支持 3 或 5 [点]。 */
    uint16_t  next;       /**< 写入环形索引。 */
    uint16_t  filled;     /**< 已写元素数。 */
} dpc_median_f64_t;

/** @brief 绑定 3/5 点中值窗口。
 *  @param[out] filter 初始化实例，失败清零。
 *  @param[in] window 只能为 3 或 5。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_median_init_f64(dpc_median_f64_t *filter, uint16_t window);

/** @brief 固定排序网络式插入排序，至多 25 次比较。
 *  @param[in,out] filter 有效实例。
 *  @param[in] input 有限采样值。
 *  @param[out] median 当前窗口中值；尚未填满按当前有效样本计算。
 *  @return DPC_OK 或 DPC_ERR_PARAM。
 *  @note CPU 快速路径工作量恒有界，不分配内存。
 */
dpc_status_t dpc_median_run_f64(dpc_median_f64_t *filter, dpc_f64_t input, dpc_f64_t *median);

#ifdef __cplusplus
}
#endif
#endif
