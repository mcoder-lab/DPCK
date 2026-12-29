/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_enc_inc_f32.h
 *  @brief 计数器回绕下的增量编码器电角度和机械测速。
 */
#ifndef DPC_ENC_INC_F32_H
#define DPC_ENC_INC_F32_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 增量编码器固定配置。在机械一圈边界回绕。 */
typedef struct
{
    uint32_t counts_per_rev;             /**< 四倍频后每圈计数 [计数]，范围 [2, 1048576]。 */
    uint32_t zero;                       /**< 已对准磁链的计数零位，范围 [0, counts_per_rev)。 */
    uint32_t pole_pairs;                 /**< 电机极对数，范围 [1, 128]。 */
    int32_t  direction;                  /**< 机械正向对应计数方向，+1 或 -1。 */
} dpc_enc_inc_cfg_f32_t;

/** 编码器实例。角度只读配置与测速状态分离。 */
typedef struct
{
    dpc_enc_inc_cfg_f32_t cfg;           /**< 校验后的计数方向和量程。 */
    dpc_f32_t             rev_per_count; /**< 每计数机械圈数 [turn/count]。 */
    dpc_f32_t             speed_factor;  /**< 相邻慢速样本每计数的转速 [rad/s/count]。 */
    uint32_t              previous;      /**< 上次测速计数。 */
    uint32_t              valid;         /**< 已有上次测速样本为 1。 */
    uint32_t              ready;         /**< 初始化成功为 1。 */
} dpc_enc_inc_f32_t;

/** @brief 初始化计数换算和测速。
 *  @param[out] enc 实例，失败清零。
 *  @param[in] cfg 编码器配置。
 *  @param[in] ts_speed 慢速调用周期 [s]，范围 [1e-6, 1]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 初始化阶段。
 */
dpc_status_t dpc_enc_inc_init_f32(dpc_enc_inc_f32_t *enc, const dpc_enc_inc_cfg_f32_t *cfg, dpc_f32_t ts_speed);

/** @brief 复位测速历史样本（停机回零或故障恢复后调用，保留配置）。
 *  @param[in,out] enc 已初始化实例。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_enc_inc_reset_f32(dpc_enc_inc_f32_t *enc);

/** @brief 只读取编码器配置，由原始计数求电角度。
 *  @param[in] enc 已初始化实例。
 *  @param[in] count 原始计数（若 >= counts_per_rev 自动归约至一圈内，避免无符号下溢）。
 *  @return 电角度 [rad]，范围 [0, 2π)；句柄无效时返回 0。
 *  @note 快速环，不修改测速状态。
 */
dpc_f32_t dpc_enc_inc_angle_f32(const dpc_enc_inc_f32_t *enc, uint32_t count);

/** @brief 由相邻计数差计算机械角速度，首样本建立基线。
 *  @param[in,out] enc 独占实例。
 *  @param[in] count 原始计数（自动归约至 [0, counts_per_rev)）。
 *  @return 机械角速度 [rad/s]；句柄无效或首样本返回 0。实际位移须严格少于机械半圈/拍。
 *  @note 按 ts_speed 运行的慢速环。
 */
dpc_f32_t dpc_enc_inc_run_f32(dpc_enc_inc_f32_t *enc, uint32_t count);

#ifdef __cplusplus
}
#endif
#endif
