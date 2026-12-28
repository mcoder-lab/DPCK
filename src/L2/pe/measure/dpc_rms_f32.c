/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_rms_f32.c
 *  @brief RMS 滤波器配置与慢速读取。
 */
#include "L2/pe/measure/dpc_rms_f32.h"
#include "L0/core/dpc_finite.h"
#include <float.h>
#include <math.h>
#include <stddef.h>

dpc_status_t dpc_rms_init_f32(dpc_rms_f32_t *rms, dpc_f32_t ts, dpc_f32_t tau)
{
    if (rms == NULL)
    {
        return DPC_ERR_PARAM;
    }
    return dpc_lpf1_init_f32(&rms->square, ts, tau);
}

dpc_f32_t dpc_rms_value_f32(const dpc_rms_f32_t *rms)
{
    return dpc_port_sqrt_fast_f32(rms->square.out);
}

dpc_status_t dpc_rms_ac_block_f32(const dpc_f32_t *samples, uint16_t count, dpc_f32_t *value)
{
    if (value == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *value = 0.0f;
    if (samples == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((count == 0u) || (count > DPC_RMS_MAX_WINDOW))
    {
        return DPC_ERR_RANGE;
    }
    /* 均值始终用相对首样本的偏移表示，避免加回大直流分量时吞掉小数位。 */
    const dpc_f32_t origin = samples[0];
    dpc_f32_t sum = 0.0f;
    dpc_f32_t peak = 0.0f;
    for (unsigned i = 0u; i < count; ++i)
    {
        const dpc_f32_t x = samples[i];
        if ((dpc_isfinite_f32(x) == 0u) || (fabsf(x) > 1.0e6f))
        {
            return DPC_ERR_RANGE;
        }
        const dpc_f32_t delta = x - origin;
        sum += delta;
        peak = (fabsf(delta) > peak) ? fabsf(delta) : peak;
    }
    if (peak <= 0.0f)
    {
        return DPC_OK;
    }
    /* 极小信号先归一化，限制倒数以免次正规数导致溢出。 */
    const dpc_f32_t scale = (peak < 1.0e-15f) ? ((peak < FLT_MIN) ? FLT_MIN : peak) : 1.0f;
    const dpc_f32_t inv = 1.0f / scale;
    const dpc_f32_t mean = (sum * inv) / (dpc_f32_t)count;
    /* 缩短平方和的累加链，减少舍入和串行依赖。 */
    dpc_f32_t a = 0.0f;
    dpc_f32_t b = 0.0f;
    dpc_f32_t c = 0.0f;
    dpc_f32_t d = 0.0f;
    unsigned i = 0u;
    for (; i + 3u < count; i += 4u)
    {
        const dpc_f32_t x0 = (samples[i] - origin) * inv - mean;
        const dpc_f32_t x1 = (samples[i + 1u] - origin) * inv - mean;
        const dpc_f32_t x2 = (samples[i + 2u] - origin) * inv - mean;
        const dpc_f32_t x3 = (samples[i + 3u] - origin) * inv - mean;
        a += x0 * x0;
        b += x1 * x1;
        c += x2 * x2;
        d += x3 * x3;
    }
    dpc_f32_t squares = (a + b) + (c + d);
    for (; i < count; ++i)
    {
        const dpc_f32_t ac = (samples[i] - origin) * inv - mean;
        squares += ac * ac;
    }
    *value = scale * dpc_port_sqrt_fast_f32(squares / (dpc_f32_t)count);
    return DPC_OK;
}

dpc_status_t dpc_rms_window_init_f32(dpc_rms_window_f32_t *rms, uint16_t window)
{
    if (rms == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_rms_window_f32_t empty = {0};
    *rms = empty;
    if ((window == 0u) || (window > DPC_RMS_MAX_WINDOW))
    {
        return DPC_ERR_RANGE;
    }
    rms->window = window;
    rms->inv_window = 1.0f / (dpc_f32_t)window;
    return DPC_OK;
}

dpc_status_t dpc_rms_window_push_f32(dpc_rms_window_f32_t *rms, dpc_f32_t sample)
{
    if ((rms == NULL) || (rms->window == 0u) || (rms->window > DPC_RMS_MAX_WINDOW))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f32(sample) == 0u) || (sample < -1.0e6f) || (sample > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    if (rms->index >= rms->window)
    {
        return DPC_ERR_STATE;
    }
    const dpc_f32_t square = sample * sample;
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

static inline dpc_f32_t dpc_rms_window_sum_f32(const dpc_rms_window_f32_t *rms)
{
    /* 强脉冲移出时滚动和可能已丢失全部弱信号。慢环只对当前窗口的非负平方值求和。 */
    dpc_f32_t a = 0.0f;
    dpc_f32_t b = 0.0f;
    dpc_f32_t c = 0.0f;
    dpc_f32_t d = 0.0f;
    unsigned i = 0u;
    for (; i + 3u < rms->window; i += 4u)
    {
        a += rms->ring[i];
        b += rms->ring[i + 1u];
        c += rms->ring[i + 2u];
        d += rms->ring[i + 3u];
    }
    dpc_f32_t sum = (a + b) + (c + d);
    for (; i < rms->window; ++i)
    {
        sum += rms->ring[i];
    }
    return sum;
}

dpc_status_t dpc_rms_window_read_f32(const dpc_rms_window_f32_t *rms, dpc_f32_t *value)
{
    if (value == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *value = 0.0f;
    if ((rms == NULL) || (rms->window == 0u) || (rms->window > DPC_RMS_MAX_WINDOW) ||
        (rms->count != rms->window))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f32_t sum = dpc_rms_window_sum_f32(rms);
    /* 直接除以窗长，避免预先舍入倒数导致等幅输入的均值偏移。 */
    const dpc_f32_t mean = sum / (dpc_f32_t)rms->window;
    *value = dpc_port_sqrt_fast_f32((mean > 0.0f) ? mean : 0.0f);
    return DPC_OK;
}

dpc_status_t dpc_rms_window_crest_f32(const dpc_rms_window_f32_t *rms, dpc_f32_t *factor)
{
    if (factor == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *factor = 0.0f;
    if ((rms == NULL) || (rms->window == 0u) || (rms->window > DPC_RMS_MAX_WINDOW) ||
        (rms->count != rms->window))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f32_t sum = dpc_rms_window_sum_f32(rms);
    if (sum <= 0.0f)
    {
        return DPC_ERR_RANGE;
    }
    /* 四路独立比较，缩短长窗口内最大值的数据依赖链。 */
    dpc_f32_t a = 0.0f;
    dpc_f32_t b = 0.0f;
    dpc_f32_t c = 0.0f;
    dpc_f32_t d = 0.0f;
    unsigned i = 0u;
    for (; i + 3u < rms->window; i += 4u)
    {
        a = (rms->ring[i] > a) ? rms->ring[i] : a;
        b = (rms->ring[i + 1u] > b) ? rms->ring[i + 1u] : b;
        c = (rms->ring[i + 2u] > c) ? rms->ring[i + 2u] : c;
        d = (rms->ring[i + 3u] > d) ? rms->ring[i + 3u] : d;
    }
    const dpc_f32_t ab = (a > b) ? a : b;
    const dpc_f32_t cd = (c > d) ? c : d;
    dpc_f32_t peak = (ab > cd) ? ab : cd;
    for (; i < rms->window; ++i)
    {
        peak = (rms->ring[i] > peak) ? rms->ring[i] : peak;
    }
    /* 先取平方比再开方，避免分别开方和微小均方值下溢。 */
    const dpc_f32_t ratio = (peak * (dpc_f32_t)rms->window) / sum;
    *factor = dpc_port_sqrt_fast_f32((ratio < 1.0f) ? 1.0f : ratio);
    return DPC_OK;
}

void dpc_rms_window_reset_f32(dpc_rms_window_f32_t *rms)
{
    for (uint16_t i = 0u; i < DPC_RMS_MAX_WINDOW; ++i)
    {
        rms->ring[i] = 0.0f;
    }
    rms->count = 0u;
    rms->index = 0u;
    rms->square_sum = 0.0f;
}

dpc_status_t dpc_rms_cycle_init_f32(dpc_rms_cycle_f32_t *rms)
{
    if (rms == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_rms_cycle_f32_t empty = {0};
    *rms = empty;
    return DPC_OK;
}

dpc_status_t dpc_rms_cycle_push_f32(dpc_rms_cycle_f32_t *rms, dpc_f32_t sample, uint16_t is_end)
{
    if ((rms == NULL) || (rms->count >= DPC_RMS_MAX_CYCLE))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f32(sample) == 0u) || (sample < -1.0e6f) || (sample > 1.0e6f))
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
        rms->mean = rms->square_sum / (dpc_f32_t)rms->count;
        rms->ready = 1u;
        rms->square_sum = 0.0f;
        rms->count = 0u;
    }
    return DPC_OK;
}

dpc_status_t dpc_rms_cycle_read_f32(const dpc_rms_cycle_f32_t *rms, dpc_f32_t *value)
{
    if (value == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *value = 0.0f;
    if ((rms == NULL) || (rms->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    *value = dpc_port_sqrt_fast_f32((rms->mean > 0.0f) ? rms->mean : 0.0f);
    return DPC_OK;
}
