/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_ratediv.c
 *  @brief 多速率任务分频器实现。
 */
#include "L3/app/common/dpc_ratediv.h"
#include <stddef.h>

dpc_status_t dpc_ratediv_init(dpc_ratediv_t *div, const dpc_ratediv_cfg_t *cfg)
{
    if (div == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_ratediv_t empty = {0};
    *div                             = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->period == 0u) || (cfg->period > DPC_RATEDIV_MAX_PERIOD) || (cfg->phase >= cfg->period))
    {
        return DPC_ERR_RANGE;
    }
    div->period  = cfg->period;
    div->counter = cfg->phase;
    div->ready   = 1u;
    return DPC_OK;
}

dpc_status_t dpc_ratediv_reset(dpc_ratediv_t *div, uint32_t phase)
{
    if (div == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (div->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (phase >= div->period)
    {
        return DPC_ERR_RANGE;
    }
    div->counter = phase;
    div->ticks   = 0u;
    return DPC_OK;
}

uint32_t dpc_ratediv_step(dpc_ratediv_t *div)
{
    if ((div == NULL) || (div->ready == 0u))
    {
        return 0u;
    }
    ++div->counter;
    if (div->counter >= div->period)
    {
        div->counter = 0u;
        if (div->ticks < UINT32_MAX)
        {
            ++div->ticks;
        }
        return 1u;
    }
    return 0u;
}
