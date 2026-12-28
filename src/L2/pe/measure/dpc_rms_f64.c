/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_rms_f32.c。 */
/** @file dpc_rms_f64.c
 *  @brief RMS 滤波器配置与慢速读取。
 */
#include "L2/pe/measure/dpc_rms_f64.h"
#include <stddef.h>

dpc_status_t dpc_rms_init_f64(dpc_rms_f64_t *rms, dpc_f64_t ts, dpc_f64_t tau)
{
    if (rms == NULL)
    {
        return DPC_ERR_PARAM;
    }
    return dpc_lpf1_init_f64(&rms->square, ts, tau);
}

dpc_f64_t dpc_rms_value_f64(const dpc_rms_f64_t *rms)
{
    return dpc_port_sqrt_fast_f64(rms->square.out);
}
#include "L0/core/dpc_finite.h"

dpc_status_t dpc_rms_window_init_f64(dpc_rms_window_f64_t *rms, uint16_t window)
{
    if (rms == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_rms_window_f64_t empty = {0};
    *rms = empty;
    if ((window == 0u) || (window > DPC_RMS_MAX_WINDOW))
    {
        return DPC_ERR_RANGE;
    }
    rms->window = window;
    rms->inv_window = 1.0 / (dpc_f64_t)window;
    return DPC_OK;
}

dpc_status_t dpc_rms_window_push_f64(dpc_rms_window_f64_t *rms, dpc_f64_t sample)
{
    if ((rms == NULL) || (rms->window == 0u) || (rms->window > DPC_RMS_MAX_WINDOW))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(sample) == 0u) || (sample < -1.0e6) || (sample > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    if (rms->index >= rms->window)
    {
        return DPC_ERR_STATE;
    }
    const dpc_f64_t square = sample * sample;
    rms->square_sum = rms->square_sum - rms->ring[rms->index] + square;
    rms->ring[rms->index] = square;
    ++rms->index;
    if (rms->index == rms->window)
    {
        rms->index = 0u;
    }
    if (rms->count < rms->window)
    {
        ++rms->count;
    }
    return DPC_OK;
}

static inline dpc_f64_t dpc_rms_window_sum_f64(const dpc_rms_window_f64_t *rms)
{
    /* 强脉冲移出时滚动和可能已丢失全部弱信号。慢环只对当前窗口的非负平方值求和。 */
    dpc_f64_t a = 0.0;
    dpc_f64_t b = 0.0;
    dpc_f64_t c = 0.0;
    dpc_f64_t d = 0.0;
    unsigned i = 0u;
    for (; i + 3u < rms->window; i += 4u)
    {
        a += rms->ring[i];
        b += rms->ring[i + 1u];
        c += rms->ring[i + 2u];
        d += rms->ring[i + 3u];
    }
    dpc_f64_t sum = (a + b) + (c + d);
    for (; i < rms->window; ++i)
    {
        sum += rms->ring[i];
    }
    return sum;
}

dpc_status_t dpc_rms_window_read_f64(const dpc_rms_window_f64_t *rms, dpc_f64_t *value)
{
    if (value == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *value = 0.0;
    if ((rms == NULL) || (rms->window == 0u) || (rms->window > DPC_RMS_MAX_WINDOW) ||
        (rms->count != rms->window))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f64_t sum = dpc_rms_window_sum_f64(rms);
    /* 直接除以窗长，避免预先舍入倒数导致等幅输入的均值偏移。 */
    const dpc_f64_t mean = sum / (dpc_f64_t)rms->window;
    *value = dpc_port_sqrt_fast_f64((mean > 0.0) ? mean : 0.0);
    return DPC_OK;
}

dpc_status_t dpc_rms_window_crest_f64(const dpc_rms_window_f64_t *rms, dpc_f64_t *factor)
{
    if (factor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *factor = 0.0;
    if ((rms == NULL) || (rms->window == 0u) || (rms->window > DPC_RMS_MAX_WINDOW) ||
        (rms->count != rms->window))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f64_t sum = dpc_rms_window_sum_f64(rms);
    if (sum <= 0.0)
    {
        return DPC_ERR_RANGE;
    }
    /* 四路独立比较，缩短长窗口内最大值的数据依赖链。 */
    dpc_f64_t a = 0.0;
    dpc_f64_t b = 0.0;
    dpc_f64_t c = 0.0;
    dpc_f64_t d = 0.0;
    unsigned i = 0u;
    for (; i + 3u < rms->window; i += 4u)
    {
        a = (rms->ring[i] > a) ? rms->ring[i] : a;
        b = (rms->ring[i + 1u] > b) ? rms->ring[i + 1u] : b;
        c = (rms->ring[i + 2u] > c) ? rms->ring[i + 2u] : c;
        d = (rms->ring[i + 3u] > d) ? rms->ring[i + 3u] : d;
    }
    const dpc_f64_t ab = (a > b) ? a : b;
    const dpc_f64_t cd = (c > d) ? c : d;
    dpc_f64_t peak = (ab > cd) ? ab : cd;
    for (; i < rms->window; ++i)
    {
        peak = (rms->ring[i] > peak) ? rms->ring[i] : peak;
    }
    /* 先取平方比再开方，避免分别开方和微小均方值下溢。 */
    const dpc_f64_t ratio = (peak * (dpc_f64_t)rms->window) / sum;
    *factor = dpc_port_sqrt_fast_f64((ratio < 1.0) ? 1.0 : ratio);
    return DPC_OK;
}

void dpc_rms_window_reset_f64(dpc_rms_window_f64_t *rms)
{
    for (uint16_t i = 0u; i < DPC_RMS_MAX_WINDOW; ++i)
    {
        rms->ring[i] = 0.0;
    }
    rms->count = 0u;
    rms->index = 0u;
    rms->square_sum = 0.0;
}

dpc_status_t dpc_rms_cycle_init_f64(dpc_rms_cycle_f64_t *rms)
{
    if (rms == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_rms_cycle_f64_t empty = {0};
    *rms = empty;
    return DPC_OK;
}

dpc_status_t dpc_rms_cycle_push_f64(dpc_rms_cycle_f64_t *rms, dpc_f64_t sample, uint16_t is_end)
{
    if ((rms == NULL) || (rms->count >= DPC_RMS_MAX_CYCLE))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(sample) == 0u) || (sample < -1.0e6) || (sample > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    if ((is_end != 0u) && (rms->count < 3u))
    {
        return DPC_ERR_RANGE;
    }
    rms->square_sum += sample * sample;
    ++rms->count;
    if (is_end != 0u)
    {
        rms->mean = rms->square_sum / (dpc_f64_t)rms->count;
        rms->ready = 1u;
        rms->square_sum = 0.0;
        rms->count = 0u;
    }
    return DPC_OK;
}

dpc_status_t dpc_rms_cycle_read_f64(const dpc_rms_cycle_f64_t *rms, dpc_f64_t *value)
{
    if (value == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *value = 0.0;
    if ((rms == NULL) || (rms->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    *value = dpc_port_sqrt_fast_f64((rms->mean > 0.0) ? rms->mean : 0.0);
    return DPC_OK;
}
