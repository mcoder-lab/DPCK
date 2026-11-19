/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_hall_f32.h
 *  @brief 三路 120° 霍尔状态转换、边沿测速及扇区内角度预测。
 */
#ifndef DPC_HALL_F32_H
#define DPC_HALL_F32_H

#include "L1/math/dpc_angle_f32.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 霍尔传感器固定配置。 */
typedef struct
{
    dpc_f32_t ts;             /**< 快环采样时间 [s]，范围 [1e-6,1e-3]。 */
    dpc_f32_t offset;         /**< Hall 001 扇区起点相对 d 轴角度 [rad]，范围 [0,2π)。 */
    dpc_f32_t omega_max;      /**< 最大容许电角速度 [rad/s]，范围 (0,1000]。 */
    uint32_t  pole_pairs;     /**< 电机极对数 [1,128]，供外环使用。 */
    uint32_t  min_edge_ticks; /**< 霍尔最短有效相邻过沿间隔 [2,1000]。 */
    uint32_t  timeout_ticks;  /**< 超时停止速度外推，> min_edge_ticks。 */
    int32_t   direction;      /**< 标准 Hall 序列方向校正：+1/-1。 */
} dpc_hall_cfg_f32_t;

/** 扇区及角速度预测状态。 */
typedef struct
{
    dpc_hall_cfg_f32_t cfg;   /**< 已验证配置。 */
    dpc_f32_t          base;  /**< 最近一次扇区边界角度 [rad]。 */
    dpc_f32_t          theta; /**< 当前估计电角度 [rad]。 */
    dpc_f32_t          omega; /**< 估计电角速度 [rad/s]。 */
    uint32_t           code;  /**< 上一次 3 位霍尔码。 */
    uint32_t           ticks; /**< 距最近沿的快环次数。 */
    uint32_t           valid; /**< 已收到至少一个合法霍尔码。 */
} dpc_hall_f32_t;

/** @brief 初始化，失败时清零。
 *  @param[out] hall 独占实例。
 *  @param[in] cfg 霍尔扇区零位和机械电角关系。
 *  @return 状态码。
 */
dpc_status_t dpc_hall_init_f32(dpc_hall_f32_t *hall, const dpc_hall_cfg_f32_t *cfg);

/** @brief 每个 PWM 采样执行一次，校验相邻 Hall 序列及测速。
 *  @param[in,out] hall 独占实例。
 *  @param[in] code 低三位霍尔码，仅允许 1,2,3,4,5,6。
 *  @return DPC_OK 或 DPC_ERR_STATE；非法转换、过快跳变不再输出有效角度。
 *  @note 快环，无动态内存。
 */
dpc_status_t dpc_hall_run_f32(dpc_hall_f32_t *hall, uint32_t code);

/** @brief 读取上次有效扇区内的插值角度。
 *  @param[in] hall 实例。应先检查 run 的返回码和 valid。
 *  @return 估计电角度 [rad]。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_hall_angle_f32(const dpc_hall_f32_t *hall)
{
    return hall->theta;
}

#ifdef __cplusplus
}
#endif
#endif
