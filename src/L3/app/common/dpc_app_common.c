/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_app_common.c
 *  @brief L3 应用层统一生命周期状态机与故障复归实现。
 */
#include "L3/app/common/dpc_app_common.h"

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
    dpc_fault_set(&lc->fault, in->active_faults);

    if (lc->fault.active != 0u)
    {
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
                if (in->stop_done != 0u)
                {
                    lc->state = DPC_APP_STATE_IDLE;
                }
                break;

            default:
                lc->state = DPC_APP_STATE_FAULT;
                break;
        }
    }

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
