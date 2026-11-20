/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_ekf_f32.h
 *  @brief 电角度/电角速度二状态周期角度 EKF，明确慢速除法边界。
 */
#ifndef DPC_EKF_F32_H
#define DPC_EKF_F32_H
#include "L1/math/dpc_angle_f32.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f32_t ts;          /**< 采样 [s]，[1e-6,1e-2]。 */
    dpc_f32_t q_theta;     /**< 每拍角度过程方差 [rad²]，正值。 */
    dpc_f32_t q_omega;     /**< 每拍速度过程方差 [(rad/s)²]，正值。 */
    dpc_f32_t r_theta;     /**< 角度测量方差 [rad²]，正值。 */
    dpc_f32_t speed_max;   /**< 最大估计速度 [rad/s]，正值≤1000。 */
} dpc_ekf_cfg_f32_t;
typedef struct
{
    dpc_ekf_cfg_f32_t cfg; /**< 模型和噪声标定快照。 */
    dpc_f32_t theta;       /**< [0,2π) 电角度估计 [rad]。 */
    dpc_f32_t omega;       /**< 限幅速度估计 [rad/s]。 */
    dpc_f32_t p11;         /**< 角度协方差。 */
    dpc_f32_t p12;         /**< 角度与速度协方差。 */
    dpc_f32_t p22;         /**< 速度协方差。 */
    uint16_t ready;        /**< 初始化资格。 */
    uint16_t valid;        /**< 当前测量可用。 */
} dpc_ekf_f32_t;
/** @brief 配置固定速度模型 EKF；失败清零。
 *  @param[out] ekf 独占实例。
 *  @param[in] cfg 所有过程/测量方差必须有限且正。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 本实现是线性动态模型与周期性角度观测，非任意非线性电机 EKF。
 */
dpc_status_t dpc_ekf_init_f32(dpc_ekf_f32_t *ekf, const dpc_ekf_cfg_f32_t *cfg);
/** @brief 以有限测量角进行周期 EKF 更新。
 *  @param[in,out] ekf 独占实例。
 *  @param[in] measured [rad]，范围 [0,2π)。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 一次除法及 2×2 covariance 运算，非 CLA 快路径。
 */
dpc_status_t dpc_ekf_run_f32(dpc_ekf_f32_t *ekf, dpc_f32_t measured);
/** @brief 复位到指定角度和速度，协方差重置到正定初值。
 *  @param[in,out] ekf 已初始化实例。
 *  @param[in] theta 有限绝对角度 [0,2π)。
 *  @param[in] omega 有限电角速度 [-speed_max,speed_max]。
 *  @return DPC_OK / DPC_ERR_RANGE。
 */
dpc_status_t dpc_ekf_reset_f32(dpc_ekf_f32_t *ekf, dpc_f32_t theta, dpc_f32_t omega);
#ifdef __cplusplus
}
#endif
#endif
