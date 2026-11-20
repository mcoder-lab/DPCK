/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fsm.c
 *  @brief 表驱动有限状态机实现（无函数指针）。
 */
#include "L3/app/common/dpc_fsm.h"
#include <stddef.h>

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
