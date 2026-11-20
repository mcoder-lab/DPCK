/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_scurve_f32.h
 *  @brief 限 jerk/加速度/速度的参考值轨迹。
 */
#ifndef DPC_SCURVE_F32_H
#define DPC_SCURVE_F32_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f32_t ts;       /**< 采样时间 [s]，(0,0.1]。 */
    dpc_f32_t v_max;    /**< 速度绝对值限 [0.001,1000] 单位/s。 */
    dpc_f32_t a_max;    /**< 加速度绝对值限 [0.001,1000] 单位/s²。 */
    dpc_f32_t jerk_max; /**< jerk 绝对值限 [0.001,1000] 单位/s³。 */
} dpc_scurve_cfg_f32_t;
typedef struct
{
    dpc_f32_t ts;       /**< 离散周期。 */
    dpc_f32_t inv_ts;   /**< 预计算周期倒数。 */
    dpc_f32_t v_max;    /**< 速度绝对值限。 */
    dpc_f32_t a_max;    /**< 加速度绝对值限。 */
    dpc_f32_t delta_a;  /**< 单拍 jerk 增量上界。 */
    dpc_f32_t position; /**< 当前参考位置。 */
    dpc_f32_t velocity; /**< 当前参考速度。 */
    dpc_f32_t accel;    /**< 当前参考加速度。 */
} dpc_scurve_f32_t;

/** @brief 初始化 jerk 限制参考，失败清零。
 *  @param[out] curve 实例。
 *  @param[in] cfg 有限速率限制。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_scurve_init_f32(dpc_scurve_f32_t *curve, const dpc_scurve_cfg_f32_t *cfg);

/** @brief 从静止的指定位置重置轨迹。
 *  @param[in,out] curve 有效实例。
 *  @param[in] position 有限位置，幅值≤1e6。
 */
void dpc_scurve_reset_f32(dpc_scurve_f32_t *curve, dpc_f32_t position);

/** @brief 单拍 jerk 受限跟踪，越过目标时停在目标。
 *  @param[in,out] curve 单写者实例。
 *  @param[in] target 有限目标位置，幅值≤1e6。
 *  @return 新位置参考。
 *  @note 固定时间；急刹车不保证在终点的 jerk 连续（目标突变时尤甚）。
 */
dpc_f32_t dpc_scurve_run_f32(dpc_scurve_f32_t *curve, dpc_f32_t target);
#ifdef __cplusplus
}
#endif
#endif
