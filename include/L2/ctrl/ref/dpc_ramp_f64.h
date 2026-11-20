/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ramp_f32.h。 */
/** @file dpc_ramp_f64.h
 *  @brief 分开设置上升和下降速率的斜坡。
 */
#ifndef DPC_RAMP_F64_H
#define DPC_RAMP_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 每拍允许的变化及当前输出，由库维护。 */
typedef struct
{
    dpc_f64_t rise;  /**< 每拍上升量，范围 [0, 1e12]，单位同状态。 */
    dpc_f64_t fall;  /**< 每拍下降量，范围 [0, 1e12]，单位同状态。 */
    dpc_f64_t value; /**< 当前输出，单位同目标。 */
} dpc_ramp_f64_t;

/** @brief 把连续斜坡率转换为离散步幅。
 *  @param[out] ramp 实例，失败清零。
 *  @param[in] rise 向上变化率 [输出单位/s]。
 *  @param[in] fall 向下变化率 [输出单位/s]。
 *  @param[in] ts 采样周期 [s]，范围 (0, 1e6]。
 *  @return 状态码。两变化率均须位于 [0, 1e6]。
 *  @note 初始化阶段。
 */
dpc_status_t dpc_ramp_init_f64(dpc_ramp_f64_t *ramp, dpc_f64_t rise, dpc_f64_t fall, dpc_f64_t ts);

/** @brief 向目标移动一拍，抵达时精确落在目标。
 *  @param[in,out] ramp 独占实例。
 *  @param[in] goal 有限目标，幅值 ≤ 1e20，单位同输出。
 *  @return 当前输出。
 *  @note 快速或慢速环，常数复杂度。
 */
dpc_f64_t dpc_ramp_run_f64(dpc_ramp_f64_t *ramp, dpc_f64_t goal);

/** @brief 预置当前斜坡输出并保留步幅。
 *  @param[in,out] ramp 已配置实例。
 *  @param[in] preset 有限初始参考，幅值≤1e6。
 */
void dpc_ramp_reset_f64(dpc_ramp_f64_t *ramp, dpc_f64_t preset);

/** @brief 更新上升/下降率且保留当前参考，不清状态。
 *  @param[in,out] ramp 有效实例。
 *  @param[in] rise 新上升率 [参考单位/s]，[0,1e6]。
 *  @param[in] fall 新下降率 [参考单位/s]，[0,1e6]。
 *  @param[in] ts 更新周期 [s]，(0,1e6]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 主任务/同步边界调用，不改变历史输出。
 */
dpc_status_t dpc_ramp_set_rate_f64(dpc_ramp_f64_t *ramp, dpc_f64_t rise,
                                    dpc_f64_t fall, dpc_f64_t ts);

#ifdef __cplusplus
}
#endif
#endif
