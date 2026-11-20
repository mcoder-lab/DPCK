/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_softstart_f32.c
 *  @brief 从零开始的线性软启动参考。
 */
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_softstart_init_f32(dpc_softstart_f32_t *start, dpc_f32_t rate, dpc_f32_t ts)
{
    if (start == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_isfinite_f32(rate) || (rate <= 0.0f))
    {
        const dpc_softstart_f32_t empty = {0};
        *start                          = empty;
        return DPC_ERR_PARAM;
    }
    return dpc_ramp_init_f32(&start->ramp, rate, rate, ts);
}

dpc_f32_t dpc_softstart_run_f32(dpc_softstart_f32_t *start, dpc_f32_t goal, uint32_t enable)
{
    if (enable == 0u)
    {
        start->ramp.value = 0.0f;
        return 0.0f;
    }
    return dpc_ramp_run_f32(&start->ramp, goal);
}
void dpc_softstart_reset_f32(dpc_softstart_f32_t *start, dpc_f32_t preset)
{
    dpc_ramp_reset_f32(&start->ramp, preset);
}

dpc_status_t dpc_softstart_set_rate_f32(dpc_softstart_f32_t *start,
                                        dpc_f32_t rate, dpc_f32_t ts)
{
    if (start == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f32(rate) == 0u) || (rate <= 0.0f))
    {
        return DPC_ERR_PARAM;
    }
    return dpc_ramp_set_rate_f32(&start->ramp, rate, rate, ts);
}
