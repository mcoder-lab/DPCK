/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fsm.c
 *  @brief 表驱动有限状态机实现（无函数指针、定长数组扫描，适配 MISRA C 与 TI CLA）。
 *  @details
 *    转移规则按声明顺序做首次匹配（First-Match），命中后清零驻留拍数并输出 action_id；
 *    未命中时驻留拍数饱和自增（UINT32_MAX 上限），便于上层实现状态超时检测。
 */
#include "L3/app/common/dpc_fsm.h"
#include <stddef.h>

/** @brief 初始化表驱动有限状态机并静态校验全部转移规则合法性。
 *  @details 失败时自动清零实例；校验通过后仅保存规则表只读指针，零拷贝、零动态内存。
 *  @param[out] fsm 状态机实例指针（不可为 NULL）。
 *  @param[in]  cfg 状态机配置（含规则表指针、规则数、状态总数与初始态）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_RANGE 状态/规则越界。
 *  @note 初始化阶段调用；rules 指向的常量表必须在实例整个生命周期内有效。
 */
dpc_status_t dpc_fsm_init(dpc_fsm_t *fsm, const dpc_fsm_cfg_t *cfg)
{
    if (fsm == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_fsm_t empty = {0};
    *fsm                         = empty;
    if ((cfg == NULL) || (cfg->rules == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->state_count == 0u) || (cfg->state_count > DPC_FSM_MAX_STATES) || (cfg->rule_count == 0u) ||
        (cfg->rule_count > DPC_FSM_MAX_RULES) || (cfg->initial_state >= cfg->state_count))
    {
        return DPC_ERR_RANGE;
    }
    /* 逐条校验规则起点与目标状态编号，杜绝运行期落入未定义状态。 */
    for (uint16_t i = 0u; i < cfg->rule_count; ++i)
    {
        if ((cfg->rules[i].from_state >= cfg->state_count) || (cfg->rules[i].to_state >= cfg->state_count))
        {
            return DPC_ERR_RANGE;
        }
    }
    fsm->rules       = cfg->rules;
    fsm->rule_count  = cfg->rule_count;
    fsm->state_count = cfg->state_count;
    fsm->state       = cfg->initial_state;
    fsm->prev_state  = cfg->initial_state;
    fsm->ready       = 1u;
    return DPC_OK;
}

/** @brief 将已初始化状态机复位至指定合法状态，并清零动作与计数历史。
 *  @param[in,out] fsm   已初始化的状态机实例。
 *  @param[in]     state 目标状态编号（须小于 state_count）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化；DPC_ERR_RANGE 状态越界。
 *  @note 适用于停机重来或故障完全清除后的状态归位。
 */
dpc_status_t dpc_fsm_reset(dpc_fsm_t *fsm, uint16_t state)
{
    if (fsm == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (fsm->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (state >= fsm->state_count)
    {
        return DPC_ERR_RANGE;
    }
    fsm->state       = state;
    fsm->prev_state  = state;
    fsm->last_action = 0u;
    fsm->transitions = 0u;
    fsm->state_ticks = 0u;
    return DPC_OK;
}

/** @brief 输入单个事件并按首次匹配原则执行一拍状态迁移。
 *  @details
 *    阶段 1：先清零输出结构体，保证任何错误返回均不遗留脏数据；
 *    阶段 2：按规则表声明顺序扫描首条满足 (from_state==当前态 && event==输入事件) 的规则；
 *    阶段 3：命中则切换目标态、清零 state_ticks 并返回 action_id；未命中则饱和自增 state_ticks。
 *  @param[in,out] fsm   已初始化的状态机实例。
 *  @param[in]     event 本拍输入事件编号（无事件可传保留值如 0）。
 *  @param[out]    out   本拍状态、动作编号与是否发生迁移的结果输出。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化。
 *  @note 确定性 O(rule_count) 执行，无函数指针间接跳转，兼容 MISRA 与 CLA。
 */
dpc_status_t dpc_fsm_step(dpc_fsm_t *fsm, uint16_t event, dpc_fsm_step_out_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_fsm_step_out_t empty = {0};
    *out                                  = empty;
    if (fsm == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (fsm->ready == 0u)
    {
        return DPC_ERR_STATE;
    }

    /* 按规则表顺序执行首次匹配（First-Match），高优先级事件规则应排在表前部。 */
    for (uint16_t i = 0u; i < fsm->rule_count; ++i)
    {
        if ((fsm->rules[i].from_state == fsm->state) && (fsm->rules[i].event == event))
        {
            fsm->prev_state  = fsm->state;
            fsm->state       = fsm->rules[i].to_state;
            fsm->last_action = fsm->rules[i].action_id;
            fsm->state_ticks = 0u;
            if (fsm->transitions < UINT32_MAX)
            {
                ++fsm->transitions;
            }
            out->state        = fsm->state;
            out->prev_state   = fsm->prev_state;
            out->action_id    = fsm->last_action;
            out->transitioned = 1u;
            return DPC_OK;
        }
    }

    /* 未触发迁移：当前态驻留拍数饱和自增（上限 UINT32_MAX），便于超时监控。 */
    if (fsm->state_ticks < UINT32_MAX)
    {
        ++fsm->state_ticks;
    }
    out->state        = fsm->state;
    out->prev_state   = fsm->prev_state;
    out->action_id    = 0u;
    out->transitioned = 0u;
    return DPC_OK;
}

/** @brief 绕过转移表将状态机强制切入指定状态（典型用于硬件急停或强制故障态）。
 *  @details 保留 prev_state 供故障溯源，同时清零 state_ticks 与 last_action 并递增迁移计数。
 *  @param[in,out] fsm   已初始化的状态机实例。
 *  @param[in]     state 强制切入的目标状态编号（须小于 state_count）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化；DPC_ERR_RANGE 状态越界。
 *  @note 仅用于紧急异常处理，正常业务流转应通过 dpc_fsm_step() 查表执行。
 */
dpc_status_t dpc_fsm_force(dpc_fsm_t *fsm, uint16_t state)
{
    if (fsm == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (fsm->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (state >= fsm->state_count)
    {
        return DPC_ERR_RANGE;
    }
    fsm->prev_state  = fsm->state;
    fsm->state       = state;
    fsm->last_action = 0u;
    fsm->state_ticks = 0u;
    if (fsm->transitions < UINT32_MAX)
    {
        ++fsm->transitions;
    }
    return DPC_OK;
}
