/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_scope_f32.h
 *  @brief 多通道环形缓冲触发录波器（静态分配，支持预触发与抽取，便于 JTAG/串口导出）。
 */
#ifndef DPC_SCOPE_F32_H
#define DPC_SCOPE_F32_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 录波器最大通道数与单通道最大采样深度。 */
#define DPC_SCOPE_MAX_CHANNELS 4u
#define DPC_SCOPE_MAX_DEPTH 256u

/** 录波器状态。 */
#define DPC_SCOPE_IDLE 0u
#define DPC_SCOPE_ARMED 1u
#define DPC_SCOPE_TRIGGERED 2u
#define DPC_SCOPE_COMPLETE 3u

/** 触发模式：立即触发、上升沿触发、下降沿触发。 */
#define DPC_SCOPE_TRIG_IMMEDIATE 0u
#define DPC_SCOPE_TRIG_RISING 1u
#define DPC_SCOPE_TRIG_FALLING 2u

/** 录波器配置。 */
typedef struct
{
    dpc_f32_t trigger_level;                                       /**< 触发阈值（有限）。 */
    uint32_t  depth;                                               /**< 捕获深度 [4, 256]。 */
    uint32_t  pre_trigger;                                         /**< 预触发点数 [0, depth-1]。 */
    uint32_t  decimation;                                          /**< 抽取因子 [1, 1000]。 */
    uint16_t  channel_count;                                       /**< 通道数 [1, 4]。 */
    uint16_t  trigger_channel;                                     /**< 触发通道 < channel_count。 */
    uint16_t  trigger_mode;                                        /**< 触发模式 0/1/2。 */
    uint16_t  reserved;                                            /**< 对齐保留位，置 0。 */
} dpc_scope_cfg_f32_t;

/** 录波器静态实例（约 4 KB 静态 RAM，无动态分配）。 */
typedef struct
{
    dpc_f32_t buffer[DPC_SCOPE_MAX_CHANNELS][DPC_SCOPE_MAX_DEPTH]; /**< 多通道环形存储区。 */
    dpc_f32_t trigger_level;                                       /**< 触发阈值。 */
    dpc_f32_t prev_trigger;                                        /**< 上一点触发通道样本。 */
    uint32_t  depth;                                               /**< 有效采样深度。 */
    uint32_t  pre_trigger;                                         /**< 预触发样本数。 */
    uint32_t  decimation;                                          /**< 抽取步长。 */
    uint32_t  decim_counter;                                       /**< 当前抽取计数。 */
    uint32_t  write_idx;                                           /**< 下一次写入索引 [0, depth)。 */
    uint32_t  start_idx;                                           /**< 最旧样本起始索引（触发后冻结）。 */
    uint32_t  filled;                                              /**< 已写入有效预触发样本数。 */
    uint32_t  post_remaining;                                      /**< 触发后剩余待采点数。 */
    uint16_t  channel_count;                                       /**< 有效通道数。 */
    uint16_t  trigger_channel;                                     /**< 触发通道索引。 */
    uint16_t  trigger_mode;                                        /**< 触发模式。 */
    uint16_t  has_prev;                                            /**< 已存在上一点用于边沿检测。 */
    uint16_t  state;                                               /**< 当前状态 DPC_SCOPE_*。 */
    uint16_t  ready;                                               /**< 初始化成功为 1。 */
} dpc_scope_f32_t;

/** @brief 初始化多通道录波器并置为 IDLE 态；失败清零。
 *  @param[out] scope 独占实例。
 *  @param[in] cfg 通道、深度、预触发、抽取与触发条件配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_scope_init_f32(dpc_scope_f32_t *scope, const dpc_scope_cfg_f32_t *cfg);

/** @brief 清空缓冲并进入 ARMED 态等待触发（可在捕获完成后重复触发）。
 *  @param[in,out] scope 已初始化实例。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_scope_arm_f32(dpc_scope_f32_t *scope);

/** @brief 在快环/慢环推进一组通道样本，满帧后自动冻结至 COMPLETE 态。
 *  @param[in,out] scope 已初始化实例。
 *  @param[in] samples 长度不少于 channel_count 的有限采样数组。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 *  @note 快环 O(channel_count) 执行（最多 4 通道），无循环搜索与除法。
 */
dpc_status_t dpc_scope_push_f32(dpc_scope_f32_t *scope, const dpc_f32_t *samples);

/** @brief 在 ARMED 态立即强制触发录波（用于长时间未达边沿阈值时的手动抓帧）。
 *  @param[in,out] scope 已处于 ARMED 态的实例。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_scope_force_trigger_f32(dpc_scope_f32_t *scope);

/** @brief 中止当前等待或采集并返回 IDLE 态。
 *  @param[in,out] scope 已初始化实例。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_scope_abort_f32(dpc_scope_f32_t *scope);

/** @brief 按时间先后顺序读取已捕获完成的波形点（0 为最旧预触发点，pre_trigger 为触发点）。
 *  @param[in] scope 已处于 COMPLETE 态的实例。
 *  @param[in] sample_index 时间顺序索引 [0, depth)。
 *  @param[in] channel 通道索引 [0, channel_count)。
 *  @param[out] value 读取到的物理量；失败置 0。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_scope_read_f32(const dpc_scope_f32_t *scope, uint32_t sample_index, uint16_t channel,
                                dpc_f32_t *value);

#ifdef __cplusplus
}
#endif
#endif
