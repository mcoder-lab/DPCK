/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_lpf1_f32.c
 *  @brief 后向欧拉离散一阶低通。
 */
#include "L1/dsp/dpc_lpf1_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_lpf1_init_f32(dpc_lpf1_f32_t *filter, dpc_f32_t ts, dpc_f32_t tau)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    filter->alpha = 0.0f;
    filter->out   = 0.0f;
    if (!dpc_isfinite_f32(ts) || !dpc_isfinite_f32(tau))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < FLT_MIN) || (tau < FLT_MIN))
    {
        return DPC_ERR_RANGE;
    }
    /* 等价于 Ts/(Ts+τ)，分支避免和或比值溢出。 */
    if (ts >= tau)
    {
        filter->alpha = 1.0f / (1.0f + tau / ts);
    }
    else
    {
        const dpc_f32_t ratio = ts / tau;
        filter->alpha         = ratio / (1.0f + ratio);
    }
    return (filter->alpha > 0.0f) ? DPC_OK : DPC_ERR_RANGE;
}
