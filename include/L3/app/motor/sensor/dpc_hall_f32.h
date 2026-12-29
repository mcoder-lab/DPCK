/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_hall_f32.h
 *  @brief 三路 120° 霍尔状态转换、边沿测速及扇区内角度预测。
 */
#ifndef DPC_HALL_F32_H
#define DPC_HALL_F32_H

#include "L1/math/dpc_angle_f32.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 霍尔传感器固定配置。 */
typedef struct
{
    dpc_f32_t     ts;             /**< 快环采样时间 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t     offset;         /**< 0 号扇区起点相对 d 轴角度 [rad]，范围 [0, 2π)。 */
    dpc_f32_t     omega_max;      /**< 最大容许电角速度 [rad/s]，范围 (0, 100000]。 */
    uint32_t      pole_pairs;     /**< 电机极对数 [1, 128]，供外环换算机械角速度。 */
    uint32_t      min_edge_ticks; /**< 霍尔最短有效相邻过沿间隔 [2, 1000]。 */
    uint32_t      timeout_ticks;  /**< 静止超时拍数，> min_edge_ticks；超时后速度归零并进入重同步态。 */
    int32_t       direction;      /**< 霍尔扇区递增方向校正：+1 或 -1。 */
    uint_least8_t hall_map[8];    /**< 可选霍尔码→扇区[0..5]表（全 0 用默认 1-5-4-6-2-3）。 */
} dpc_hall_cfg_f32_t;

/** 扇区及角速度预测状态。 */
typedef struct
{
    dpc_hall_cfg_f32_t cfg;       /**< 已验证配置与规范化扇区映射表。 */
    dpc_f32_t          base;      /**< 最近一次扇区边界（或初始中心）角度 [rad]。 */
    dpc_f32_t          theta;     /**< 当前插值估计电角度 [rad]，范围 [0, 2π)。 */
    dpc_f32_t          omega;     /**< 估计电角速度 [rad/s]。 */
    uint32_t           code;      /**< 上一次 3 位霍尔码；UINT32_MAX 表示故障锁存。 */
    uint32_t           ticks;     /**< 距最近沿的快环拍数。 */
    uint32_t           valid;     /**< 已收到至少一个合法霍尔码且未故障。 */
    uint32_t           ready;     /**< 初始化成功标记。 */
} dpc_hall_f32_t;

/** @brief 初始化霍尔解码器，失败时清零实例。
 *  @param[out] hall 独占实例。
 *  @param[in] cfg 霍尔扇区零位、超时、量程与可选自定义映射表。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_hall_init_f32(dpc_hall_f32_t *hall, const dpc_hall_cfg_f32_t *cfg);

/** @brief 每个 PWM 采样执行一次，校验相邻 Hall 序列、测速与扇区内插值。
 *  @param[in,out] hall 独占实例。
 *  @param[in] code 低三位霍尔码，仅允许 1..6（且须在映射表中有效）。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 *  @note 静止超过 timeout_ticks 后速度归零；再次起动收到合法相邻沿时自动重同步基准沿（omega=0，返回 DPC_OK），
 *        不触发虚假故障锁死。
 */
dpc_status_t dpc_hall_run_f32(dpc_hall_f32_t *hall, uint32_t code);

/** @brief 复位霍尔运行态（清除故障锁存与历史边沿，保留已验证配置）。
 *  @param[in,out] hall 已初始化实例。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_hall_reset_f32(dpc_hall_f32_t *hall);

/** @brief 读取上次有效扇区内的插值角度。
 *  @param[in] hall 实例。应先检查 run 的返回码和 valid。
 *  @return 估计电角度 [rad]。
 */
DPC_FORCE_INLINE dpc_f32_t dpc_hall_angle_f32(const dpc_hall_f32_t *hall)
{
    return (hall != NULL) ? hall->theta : 0.0f;
}

#ifdef __cplusplus
}
#endif
#endif
