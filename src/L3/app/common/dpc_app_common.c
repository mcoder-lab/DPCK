/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_app_common.c
 *  @brief L3 应用层统一生命周期状态机与故障复归实现。
 *  @details
 *    状态流转：IDLE -> INIT(预充/校准,禁发PWM) -> SOFTSTART -> RUN -> STOPPING -> IDLE。
 *    任意状态只要检测到活跃故障即锁存进入 FAULT 并封波；仅在 FAULT 态且
 *    enable==0、clear_fault==1、当前无活跃故障时才允许清除故障回到 IDLE。
 */
#include "L3/app/common/dpc_app_common.h"

/* ============================================================================
 * 1. 生命周期实例初始化
 * ============================================================================ */

dpc_status_t dpc_app_lifecycle_init(dpc_app_lifecycle_t *lc)
{
    if (lc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_app_lifecycle_t empty = {0};
    *lc                             = empty;
    lc->state                       = DPC_APP_STATE_IDLE;
    lc->ready                       = 1u;
    return DPC_OK;
}

/* ============================================================================
 * 2. 单拍状态机迁移与故障安全复归
 * ============================================================================ */

dpc_status_t dpc_app_lifecycle_step(dpc_app_lifecycle_t *lc, const dpc_app_lifecycle_in_t *in)
{
    if ((lc == NULL) || (in == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if (lc->ready == 0u)
    {
        return DPC_ERR_STATE;
    }

    const uint16_t prev_state = lc->state;
    /* 本拍所有活跃故障位按位或锁存，确保瞬态过流/硬件封波不被后续清零掩盖。 */
    dpc_fault_set(&lc->fault, in->active_faults);

    if (lc->fault.active != 0u)
    {
        /* 仅当已处于 FAULT、运行使能撤除、故障源已消失且显式请求清故障时才允许复归 IDLE。 */
        if ((lc->state == DPC_APP_STATE_FAULT) && (in->enable == 0u) && (in->clear_fault != 0u) &&
            (in->active_faults == 0u))
        {
            dpc_fault_clear(&lc->fault, lc->fault.active);
            if (lc->fault.active == 0u)
            {
                lc->state = DPC_APP_STATE_IDLE;
            }
        }
        else
        {
            lc->state = DPC_APP_STATE_FAULT;
        }
    }
    else
    {
        switch (lc->state)
        {
            case DPC_APP_STATE_IDLE:
                /* 收到使能后先进入 INIT（预充/零偏校准，禁止发 PWM）；若已就绪可直接进软启。 */
                if (in->enable != 0u)
                {
                    lc->state = (in->init_done != 0u) ? DPC_APP_STATE_SOFTSTART : DPC_APP_STATE_INIT;
                }
                break;

            case DPC_APP_STATE_INIT:
                if (in->enable == 0u)
                {
                    lc->state = DPC_APP_STATE_IDLE;
                }
                else if (in->init_done != 0u)
                {
                    lc->state = DPC_APP_STATE_SOFTSTART;
                }
                break;

            case DPC_APP_STATE_SOFTSTART:
                if (in->enable == 0u)
                {
                    lc->state = (in->stop_done != 0u) ? DPC_APP_STATE_IDLE : DPC_APP_STATE_STOPPING;
                }
                else if (in->softstart_done != 0u)
                {
                    lc->state = DPC_APP_STATE_RUN;
                }
                break;

            case DPC_APP_STATE_RUN:
                if (in->enable == 0u)
                {
                    lc->state = (in->stop_done != 0u) ? DPC_APP_STATE_IDLE : DPC_APP_STATE_STOPPING;
                }
                break;

            case DPC_APP_STATE_STOPPING:
                /* 受控停机阶段维持停机退磁/卸荷，直到 stop_done==1 后返回 IDLE。 */
                if (in->stop_done != 0u)
                {
                    lc->state = DPC_APP_STATE_IDLE;
                }
                break;

            default:
                /* 防御内存翻转导致的非法状态值：强制落入 FAULT 封锁 PWM。 */
                lc->state = DPC_APP_STATE_FAULT;
                break;
        }
    }

    /* 状态切换时清零驻留计数器；同态停留采用饱和自增，避免 32 位回绕。 */
    if (lc->state != prev_state)
    {
        lc->ticks_in_state = 0u;
    }
    else if (lc->ticks_in_state < 0xFFFFFFFFuL)
    {
        ++lc->ticks_in_state;
    }
    return DPC_OK;
}

/* ============================================================================
 * 3. 状态可读名称映射（供日志与上位机遥测使用）
 * ============================================================================ */

const char *dpc_app_state_name(uint16_t state)
{
    switch (state)
    {
        case DPC_APP_STATE_IDLE:
            return "IDLE";
        case DPC_APP_STATE_INIT:
            return "INIT";
        case DPC_APP_STATE_SOFTSTART:
            return "SOFTSTART";
        case DPC_APP_STATE_RUN:
            return "RUN";
        case DPC_APP_STATE_STOPPING:
            return "STOPPING";
        case DPC_APP_STATE_FAULT:
            return "FAULT";
        default:
            return "UNKNOWN";
    }
}
