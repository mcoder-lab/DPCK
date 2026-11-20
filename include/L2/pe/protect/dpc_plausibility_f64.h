/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_plausibility_f32.h。 */
/** @file dpc_plausibility_f64.h
 *  @brief 冗余传感器差值合理性、去抖和故障恢复资格。
 */
#ifndef DPC_PLAUSIBILITY_F64_H
#define DPC_PLAUSIBILITY_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t tolerance; /**< 正常最大偏差 [输入单位]。 */
    dpc_f64_t release;   /**< 恢复允许偏差，≤ tolerance。 */
    uint32_t  bad_need;  /**< 连续失败资格 [拍]。 */
    uint32_t  good_need; /**< 连续恢复资格 [拍]。 */
    uint32_t  count;     /**< 当前连续资格计数 [拍]。 */
    uint16_t  fault;     /**< 软件故障状态，非有限强制 1。 */
} dpc_plausibility_f64_t;

/** @brief 配置双通道冗余一致性检查。
 *  @param[out] check 失败清零。
 *  @param[in] tolerance 有限上限 [0,1e6]。
 *  @param[in] release 有限复位上限 [0,tolerance]。
 *  @param[in] bad_need 连续坏样本 [1,1e6] 拍。
 *  @param[in] good_need 连续好样本 [1,1e6] 拍。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_plausibility_init_f64(dpc_plausibility_f64_t *check,
                                        dpc_f64_t tolerance, dpc_f64_t release,
                                        uint32_t bad_need, uint32_t good_need);

/** @brief 冗余信号差值检查，NaN/Inf 立即触发。
 *  @param[in,out] check 有效实例。
 *  @param[in] first 第一路有限信号，|first|≤1e6。
 *  @param[in] second 第二路有限信号，|second|≤1e6。
 *  @return 0 正常，1 故障。
 *  @note 固定执行时间，恢复资格不代替设备级停机批准。
 */
uint16_t dpc_plausibility_run_f64(dpc_plausibility_f64_t *check,
                                  dpc_f64_t first, dpc_f64_t second);
#ifdef __cplusplus
}
#endif
#endif
