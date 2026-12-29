/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_stat_longrun.c
 *  @brief B2 Welford 统计 10^8 步独立长跑，不拉长正常 CTest。
 */
#include "L1/math/dpc_stat_f32.h"
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    /* 两段等长直流信号的均值和总体方差可直接解析计算。 */
    dpc_stat_compensated_f32_t dc;
    if (dpc_stat_compensated_init_f32(&dc) != DPC_OK)
    {
        return 5;
    }
    for (uint32_t i = 0u; i < DPC_STAT_MAX_COUNT_F32; ++i)
    {
        const dpc_f32_t x = (i < DPC_STAT_MAX_COUNT_F32 / 2u) ? 799999.75f : 800000.25f;
        if (dpc_stat_compensated_update_f32(&dc, x) != DPC_OK)
        {
            return 6;
        }
    }
    dpc_f32_t ripple = 0.0f;
    const dpc_f32_t offset = (dc.stats.mean - 800000.0f) + dc.mean_tail;
    if ((dpc_stat_compensated_update_f32(&dc, 0.0f) != DPC_ERR_RANGE) ||
        (dc.stats.count != DPC_STAT_MAX_COUNT_F32) ||
        (dpc_stat_variance_f32(&dc.stats, &ripple) != DPC_OK) ||
        !((offset >= -1.0e-5f) && (offset <= 1.0e-5f) && (ripple >= 0.062499f) && (ripple <= 0.062501f)))
    {
        return 7;
    }
    const uint32_t batches = 100u;
    const uint32_t samples = DPC_STAT_MAX_COUNT_F32;
    for (uint32_t block = 0u; block < batches; ++block)
    {
        dpc_stat_f32_t stat;
        dpc_f32_t variance = 0.0f;
        if (dpc_stat_init_f32(&stat) != DPC_OK)
        {
            return 1;
        }
        for (uint32_t i = 0u; i < samples; ++i)
        {
            const dpc_f32_t value = ((i & 1u) == 0u) ? 1.0f : -1.0f;
            if (dpc_stat_update_f32(&stat, value) != DPC_OK)
            {
                return 2;
            }
        }
        if ((stat.count != samples) || (dpc_stat_variance_f32(&stat, &variance) != DPC_OK))
        {
            return 3;
        }
        if ((stat.mean < -0.005f) || (stat.mean > 0.005f) ||
            (variance < 0.998f) || (variance > 1.002f))
        {
            return 4;
        }
    }
    printf("DPCK B2 long run: 100000000 Welford updates passed\n");
    return 0;
}
