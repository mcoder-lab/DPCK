/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_softstart_f32.h。 */
/** @file dpc_softstart_f64.h
 *  @brief 从零开始的线性软启动参考。
 */
#ifndef DPC_SOFTSTART_F64_H
#define DPC_SOFTSTART_F64_H

#include "L2/ctrl/ref/dpc_ramp_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 软启动的独占运行状态。 */
typedef struct
{
    dpc_ramp_f64_t ramp; /**< 每拍斜坡。 */
} dpc_softstart_f64_t;

/** @brief 为启动和降低参考配置对称变化率。
 *  @param[out] start 软启动实例。
 *  @param[in] rate 变化率 [参考单位/s]，范围 (0, 1e6]。
 *  @param[in] ts 运行周期 [s]，范围 (0, 1e6]。
 *  @return 状态码。
 *  @note 初始化阶段。
 */
dpc_status_t dpc_softstart_init_f64(dpc_softstart_f64_t *start, dpc_f64_t rate, dpc_f64_t ts);

/** @brief 执行一拍软启动，关闭命令时清零参考。
 *  @param[in,out] start 独占实例。
 *  @param[in] goal 非负、有限目标，幅值 ≤ 1e20。
 *  @param[in] enable 0 为关闭，其余为允许启动。
 *  @return 当前参考，单位同 goal。
 *  @note 控制环，常数复杂度。
 */
dpc_f64_t dpc_softstart_run_f64(dpc_softstart_f64_t *start, dpc_f64_t goal, uint32_t enable);

#ifdef __cplusplus
}
#endif
#endif
