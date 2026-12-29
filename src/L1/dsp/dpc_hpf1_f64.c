/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_hpf1_f32.c。 */
/** @file dpc_hpf1_f64.c
 *  @brief 两种高通离散化和极小状态清理。
 */
#include "L1/dsp/dpc_hpf1_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <float.h>
#include <stddef.h>

dpc_status_t dpc_hpf1_init_f64(dpc_hpf1_f64_t *filter, dpc_f64_t ts, dpc_f64_t tau,
                                uint16_t method)
{
    if (filter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_hpf1_f64_t empty = {0};
    *filter = empty;
    if ((dpc_isfinite_f64(ts) == 0u) || (dpc_isfinite_f64(tau) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < DBL_MIN) || (tau < DBL_MIN) ||
        ((method != DPC_HPF1_BE) && (method != DPC_HPF1_TUSTIN)))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t effective_ts = (method == DPC_HPF1_TUSTIN) ? 0.5 * ts : ts;
    filter->alpha = (tau >= effective_ts) ?
                    1.0 / (1.0 + effective_ts / tau) :
                    (tau / effective_ts) / (1.0 + tau / effective_ts);
    return (filter->alpha > 0.0) ? DPC_OK : DPC_ERR_RANGE;
}

dpc_f64_t dpc_hpf1_run_f64(dpc_hpf1_f64_t *filter, dpc_f64_t input)
{
    /* 同号采样先去掉直流偏置，避免小状态在与大输入相加时被舍入。
     * 异号采样直接相减可能溢出，保留原来的求值顺序。 */
    const dpc_f64_t sum = ((input < 0.0) == (filter->prev < 0.0)) ?
                          filter->out + (input - filter->prev) :
                          (filter->out + input) - filter->prev;
    const dpc_f64_t result = filter->alpha * sum;
    filter->prev = input;
    filter->out = dpc_flush_tiny_f64(result);
    return filter->out;
}

void dpc_hpf1_reset_f64(dpc_hpf1_f64_t *filter, dpc_f64_t input)
{
    filter->prev = input;
    filter->out = 0.0;
}
