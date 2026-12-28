/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b3_longrun.c
 *  @brief B3 滑动平均一亿步漂移/重基准稳定性（独立 Release 测试）。
 */
#include "L1/dsp/dpc_mavg_f32.h"
#include <float.h>
#include <stdint.h>
#include <stdio.h>

/* 以 Q20 整数维护独立的精确窗口和，交替注入正负大脉冲，不调用重基准。 */
static int check_mixed_signal(uint16_t window)
{
    dpc_mavg_f32_t filter;
    int64_t ring[DPC_MAVG_MAX_TAPS] = {0};
    int64_t sum = 0;
    uint32_t seed = 123u;
    if (dpc_mavg_init_f32(&filter, window) != DPC_OK)
    {
        return 1;
    }
    for (uint32_t i = 0u; i < 1000000u; ++i)
    {
        seed = UINT32_C(1664525) * seed + UINT32_C(1013904223);
        int64_t sample = (int64_t)(seed >> 12u) - INT64_C(524288);
        if ((i % 199u) == 0u)
        {
            sample = ((i & 1u) == 0u) ? -INT64_C(1048576000000) : INT64_C(1048576000000);
        }
        const uint32_t index = i % window;
        sum += sample - ring[index];
        ring[index] = sample;
        const uint32_t count = (i < window) ? i + 1u : window;
        const float expected = (float)((double)sum / (1048576.0 * (double)count));
        float output = 0.0f;
        if (dpc_mavg_run_f32(&filter, (float)sample / 1048576.0f, &output) != DPC_OK)
        {
            return 2;
        }
        const float magnitude = (expected < 0.0f) ? -expected : expected;
        const float tolerance = FLT_EPSILON * magnitude;
        if (!((output >= expected - tolerance) && (output <= expected + tolerance)))
        {
            printf("MAVG window=%u step=%lu expected=%.9g actual=%.9g\n", (unsigned)window,
                   (unsigned long)i, (double)expected, (double)output);
            return 3;
        }
    }
    return 0;
}

int main(void)
{
    const uint16_t windows[] = {1u, 3u, 8u, 31u, 64u};
    for (size_t k = 0u; k < sizeof(windows) / sizeof(windows[0]); ++k)
    {
        if (check_mixed_signal(windows[k]) != 0)
        {
            return 5;
        }
    }
    dpc_mavg_f32_t filter;
    dpc_f32_t output = 0.0f;
    if (dpc_mavg_init_f32(&filter, 32u) != DPC_OK)
    {
        return 1;
    }
    const uint32_t cycles = 100000000u;
    for (uint32_t i = 0u; i < cycles; ++i)
    {
        const dpc_f32_t sample = ((i & 1u) == 0u) ? 1.0f : -1.0f;
        if (dpc_mavg_run_f32(&filter, sample, &output) != DPC_OK)
        {
            return 2;
        }
        if ((i & 4095u) == 4095u)
        {
            if (dpc_mavg_rebase_f32(&filter) != DPC_OK)
            {
                return 3;
            }
        }
    }
    if ((filter.filled != 32u) || (output < -0.0001f) || (output > 0.0001f))
    {
        return 4;
    }
    printf("DPCK B3 long run: 100000000 MAVG updates + drift rebases passed\n");
    return 0;
}
