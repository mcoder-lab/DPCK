/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fsm.h
 *  @brief 表驱动有限状态机（无函数指针，适用于 MISRA 与实时中断/CLA）。
 */
#ifndef DPC_FSM_H
#define DPC_FSM_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 状态机最大状态数与最大转移规则数。 */
#define DPC_FSM_MAX_STATES 64u
#define DPC_FSM_MAX_RULES 128u

/** 单条状态转移规则（只读，可放 const Flash）。 */
typedef struct
{
    uint16_t from_state;                 /**< 源状态编号，必须 < state_count。 */
    uint16_t event;                      /**< 触发事件编号，由应用层定义。 */
    uint16_t to_state;                   /**< 目标状态编号，必须 < state_count。 */
    uint16_t action_id;                  /**< 伴随动作编号（0 表示无附加动作）。 */
} dpc_fsm_rule_t;

/** 状态机静态配置。 */
typedef struct
{
    const dpc_fsm_rule_t *rules;         /**< 只读转移规则数组，生命周期须覆盖实例。 */
    uint16_t              rule_count;    /**< 规则条数，范围 [1, DPC_FSM_MAX_RULES]。 */
    uint16_t              state_count;   /**< 状态总数，范围 [1, DPC_FSM_MAX_STATES]。 */
    uint16_t              initial_state; /**< 初始状态编号，必须 < state_count。 */
    uint16_t              reserved;      /**< 保留对齐字段，应置 0。 */
} dpc_fsm_cfg_t;

/** 状态机运行实例（单一写者）。 */
typedef struct
{
    const dpc_fsm_rule_t *rules;         /**< 转移表指针。 */
    uint32_t              transitions;   /**< 累计转移次数，饱和计数。 */
    uint32_t              state_ticks;   /**< 当前状态已停留拍数，饱和计数。 */
    uint16_t              rule_count;    /**< 生效规则数。 */
    uint16_t              state_count;   /**< 生效状态总数。 */
    uint16_t              state;         /**< 当前状态编号。 */
    uint16_t              prev_state;    /**< 上一次状态编号。 */
    uint16_t              last_action;   /**< 最近一次命中的动作编号。 */
    uint16_t              ready;         /**< 初始化成功为 1。 */
} dpc_fsm_t;

/** 单拍推进输出。 */
typedef struct
{
    uint16_t state;                      /**< 推进后的当前状态。 */
    uint16_t prev_state;                 /**< 推进前的上一状态。 */
    uint16_t action_id;                  /**< 本拍命中规则的动作编号，未转移为 0。 */
    uint16_t transitioned;               /**< 发生状态转移为 1，其余为 0。 */
} dpc_fsm_step_out_t;

/** @brief 初始化表驱动状态机，校验全部转移规则；失败清零。
 *  @param[out] fsm 独占实例。
 *  @param[in] cfg 规则表、状态总数与初态配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_fsm_init(dpc_fsm_t *fsm, const dpc_fsm_cfg_t *cfg);

/** @brief 复位状态机至指定合法状态，清零停留拍数与统计。
 *  @param[in,out] fsm 已初始化实例。
 *  @param[in] state 目标状态编号，必须 < state_count。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_fsm_reset(dpc_fsm_t *fsm, uint16_t state);

/** @brief 按事件表顺序匹配首条符合 (state, event) 的转移规则并推进一拍。
 *  @param[in,out] fsm 已初始化独占实例。
 *  @param[in] event 当前事件编号。
 *  @param[out] out 本拍输出，失败时清零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 *  @note 最坏时间与 rule_count 成正比（≤ 128），无函数指针与递归。
 */
dpc_status_t dpc_fsm_step(dpc_fsm_t *fsm, uint16_t event, dpc_fsm_step_out_t *out);

/** @brief 强制跳转至指定状态（如紧急故障态），不查转移表。
 *  @param[in,out] fsm 已初始化独占实例。
 *  @param[in] state 目标状态编号，必须 < state_count。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_fsm_force(dpc_fsm_t *fsm, uint16_t state);

#ifdef __cplusplus
}
#endif
#endif
