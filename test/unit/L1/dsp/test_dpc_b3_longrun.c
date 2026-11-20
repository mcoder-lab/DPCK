/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b3_longrun.c
 *  @brief B3 滑动平均一亿步漂移/重基准稳定性（独立 Release 测试）。
 */
#include "L1/dsp/dpc_mavg_f32.h"
#include <stdint.h>
#include <stdio.h>

int main(void)
{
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
