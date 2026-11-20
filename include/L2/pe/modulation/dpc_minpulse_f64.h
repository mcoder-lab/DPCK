/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_minpulse_f32.h。 */
/** @file dpc_minpulse_f64.h
 *  @brief 单相与三相最小脉宽限制及窄脉冲消除。
 */
#ifndef DPC_MINPULSE_F64_H
#define DPC_MINPULSE_F64_H

#include "L1/math/dpc_basic_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 最小脉宽处理策略：钳位到 [d_min, 1-d_min] 或按半阈值吸附到 0/1。 */
#define DPC_MINPULSE_CLAMP 0u
#define DPC_MINPULSE_SNAP 1u

/** 最小脉宽配置。 */
typedef struct
{
    dpc_f64_t min_duty; /**< 最小允许脉宽占空比 [-]，范围 [0, 0.25]。 */
    uint16_t  mode;     /**< DPC_MINPULSE_CLAMP 或 DPC_MINPULSE_SNAP。 */
    uint16_t  reserved; /**< 保留对齐字段，应置 0。 */
} dpc_minpulse_cfg_f64_t;

/** 最小脉宽只读离散状态。 */
typedef struct
{
    dpc_f64_t min_duty; /**< 最小高电平占空比 [-]。 */
    dpc_f64_t max_duty; /**< 最大非满占空比 1 - min_duty [-]。 */
    dpc_f64_t half_min; /**< 窄脉冲吸附半阈值 0.5 * min_duty [-]。 */
    uint16_t  mode;     /**< 生效处理模式。 */
    uint16_t  ready;    /**< 初始化成功为 1。 */
} dpc_minpulse_f64_t;

/** @brief 初始化最小脉宽处理器；失败清零。
 *  @param[out] mp 独占实例。
 *  @param[in] cfg 最小占空比与处理策略。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_minpulse_init_f64(dpc_minpulse_f64_t *mp, const dpc_minpulse_cfg_f64_t *cfg);

/** @brief 对单相占空比执行最小脉宽处理。
 *  @param[in] mp 已初始化实例。
 *  @param[in] duty 输入占空比 [-]，有限且范围 [0, 1]。
 *  @param[out] out 处理后占空比 [-]，失败置 0。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 固定 O(1) 执行；硬件最小死区与防直通由 BSP/驱动芯片保证。
 */
dpc_status_t dpc_minpulse_run_f64(const dpc_minpulse_f64_t *mp, dpc_f64_t duty, dpc_f64_t *out);

/** @brief 对三相占空比执行最小脉宽处理。
 *  @param[in] mp 已初始化实例。
 *  @param[in] duty 三相输入占空比 [-]，各相有限且范围 [0, 1]。
 *  @param[out] out 处理后三相占空比 [-]，失败置 {0, 0, 0}。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_minpulse_run3_f64(const dpc_minpulse_f64_t *mp, const dpc_abc_f64_t *duty, dpc_abc_f64_t *out);

#ifdef __cplusplus
}
#endif
#endif
