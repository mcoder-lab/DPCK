/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_softstart_f32.c。 */
/** @file dpc_softstart_f64.c
 *  @brief 从零开始的线性软启动参考。
 */
#include "L2/ctrl/ref/dpc_softstart_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_softstart_init_f64(dpc_softstart_f64_t *start, dpc_f64_t rate, dpc_f64_t ts)
{
    if (start == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_isfinite_f64(rate) || (rate <= 0.0))
    {
        const dpc_softstart_f64_t empty = {0};
        *start                          = empty;
        return DPC_ERR_PARAM;
    }
    return dpc_ramp_init_f64(&start->ramp, rate, rate, ts);
}

dpc_f64_t dpc_softstart_run_f64(dpc_softstart_f64_t *start, dpc_f64_t goal, uint32_t enable)
{
    if (enable == 0u)
    {
        start->ramp.value = 0.0;
        return 0.0;
    }
    return dpc_ramp_run_f64(&start->ramp, goal);
}
void dpc_softstart_reset_f64(dpc_softstart_f64_t *start, dpc_f64_t preset)
{
    dpc_ramp_reset_f64(&start->ramp, preset);
}

dpc_status_t dpc_softstart_set_rate_f64(dpc_softstart_f64_t *start,
                                        dpc_f64_t rate, dpc_f64_t ts)
{
    if (start == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f64(rate) == 0u) || (rate <= 0.0))
    {
        return DPC_ERR_PARAM;
    }
    return dpc_ramp_set_rate_f64(&start->ramp, rate, rate, ts);
}
