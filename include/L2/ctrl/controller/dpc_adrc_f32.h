/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_adrc_f32.h
 *  @brief 线性一阶自抗扰控制器，二阶 LESO。
 */
#ifndef DPC_ADRC_F32_H
#define DPC_ADRC_F32_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f32_t ts;      /**< 采样周期 [1e-6,0.1] s。 */
    dpc_f32_t b0;      /**< 估计的一阶对象输入增益 [0.001,1000]。 */
    dpc_f32_t omega;   /**< 观测器带宽 [0.01,1000] rad/s，omega*ts≤0.2。 */
    dpc_f32_t kp;      /**< 调节增益 [0,1000]，kp*ts≤0.5。 */
    dpc_f32_t out_min; /**< 输出下界 [-1e6,1e6]。 */
    dpc_f32_t out_max; /**< 输出上界，严格大于下界。 */
} dpc_adrc_cfg_f32_t;
typedef struct
{
    dpc_f32_t ts;      /**< 单拍时间 [s]。 */
    dpc_f32_t b0;      /**< 估计对象控制增益。 */
    dpc_f32_t inv_b0;  /**< 控制增益倒数。 */
    dpc_f32_t beta1;   /**< LESO 2*omega。 */
    dpc_f32_t beta2;   /**< LESO omega²。 */
    dpc_f32_t kp;      /**< 反馈增益。 */
    dpc_f32_t out_min; /**< 控制下限。 */
    dpc_f32_t out_max; /**< 控制上限。 */
    dpc_f32_t z1;      /**< 扩张观测器测量估计。 */
    dpc_f32_t z2;      /**< 扩张观测器总扰动估计。 */
    dpc_f32_t applied; /**< 先前实际执行器输出。 */
    dpc_f32_t output;  /**< 新控制命令。 */
} dpc_adrc_f32_t;

/** @brief 初始化 LESO 与反馈；失败清零。
 *  @param[out] adrc 独占状态。
 *  @param[in] cfg 有限、稳定的带宽及输出限制。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note CPU 初始化预计算除法。
 */
dpc_status_t dpc_adrc_init_f32(dpc_adrc_f32_t *adrc, const dpc_adrc_cfg_f32_t *cfg);

/** @brief 重置状态并跟踪当前输出以避免切换脉冲。
 *  @param[in,out] adrc 有效实例。
 *  @param[in] measurement 有限测量，幅值≤1000。
 *  @param[in] applied 上拍实际有限施加输出。
 */
void dpc_adrc_reset_f32(dpc_adrc_f32_t *adrc, dpc_f32_t measurement, dpc_f32_t applied);

/** @brief LESO 预测与闭环输出。
 *  @param[in,out] adrc 有效单写者。
 *  @param[in] reference 有限目标，幅值≤1000。
 *  @param[in] measurement 有限反馈，幅值≤1000。
 *  @return 限幅指令。
 *  @note 常数时间；调度方应在运行后调用 track 反馈真正施加值。
 */
dpc_f32_t dpc_adrc_run_f32(dpc_adrc_f32_t *adrc, dpc_f32_t reference,
                           dpc_f32_t measurement);

/** @brief 提交实际施加值为下一拍观测器输入。
 *  @param[in,out] adrc 有效实例。
 *  @param[in] applied 有限且按控制边界限幅的执行量。
 */
void dpc_adrc_track_f32(dpc_adrc_f32_t *adrc, dpc_f32_t applied);
#ifdef __cplusplus
}
#endif
#endif
