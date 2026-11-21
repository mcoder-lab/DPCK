/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_lpf1_f32.c。 */
/** @file dpc_lpf1_f64.c
 *  @brief 后向欧拉离散一阶低通。
 */
#include "L1/dsp/dpc_lpf1_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_lpf1_init_f64(dpc_lpf1_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    filter->alpha = 0.0;
    filter->out   = 0.0;
    if (!dpc_isfinite_f64(ts) || !dpc_isfinite_f64(tau))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < DBL_MIN) || (tau < DBL_MIN))
    {
        return DPC_ERR_RANGE;
    }
    /* 等价于 Ts/(Ts+τ)，分支避免和或比值溢出。 */
    if (ts >= tau)
    {
        filter->alpha = 1.0 / (1.0 + tau / ts);
    }
    else
    {
        const dpc_f64_t ratio = ts / tau;
        filter->alpha         = ratio / (1.0 + ratio);
    }
    return (filter->alpha > 0.0) ? DPC_OK : DPC_ERR_RANGE;
}

dpc_status_t dpc_lpf1_update_cfg_f64(dpc_lpf1_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_lpf1_f64_t checked;
    const dpc_status_t status = dpc_lpf1_init_f64(&checked, ts, tau);
    if (status != DPC_OK)
    {
        return status;
    }
    filter->alpha = checked.alpha;
    return DPC_OK;
}
dpc_status_t dpc_lpf1_tustin_init_f64(dpc_lpf1_tustin_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_lpf1_tustin_f64_t empty = {0};
    *filter = empty;
    if ((dpc_isfinite_f64(ts) == 0u) || (dpc_isfinite_f64(tau) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < DBL_MIN) || (tau < DBL_MIN))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t scaled_tau = (tau >= ts) ? ts / tau : tau / ts;
    filter->alpha = (tau >= ts) ?
                    scaled_tau / (2.0 + scaled_tau) :
                    1.0 / (1.0 + 2.0 * scaled_tau);
    return (filter->alpha > 0.0) ? DPC_OK : DPC_ERR_RANGE;
}

dpc_status_t dpc_lpf1_tustin_update_cfg_f64(dpc_lpf1_tustin_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_lpf1_tustin_f64_t checked;
    const dpc_status_t status = dpc_lpf1_tustin_init_f64(&checked, ts, tau);
    if (status != DPC_OK)
    {
        return status;
    }
    filter->alpha = checked.alpha;
    return DPC_OK;
}
