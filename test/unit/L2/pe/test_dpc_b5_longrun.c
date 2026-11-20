/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b5_longrun.c
 *  @brief 测量与保护 1e8 次长跑和有限状态检查。
 */
#include "L2/pe/measure/dpc_energy_f32.h"
#include "L2/pe/measure/dpc_rms_f32.h"
#include "L2/pe/protect/dpc_i2t_f32.h"
#include "L2/pe/protect/dpc_plausibility_f32.h"
#include "L0/core/dpc_finite.h"
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    dpc_energy_f32_t energy;
    dpc_rms_window_f32_t rms;
    dpc_i2t_f32_t i2t;
    dpc_plausibility_f32_t check;
    if ((dpc_energy_init_f32(&energy, 0.001f) != DPC_OK) ||
        (dpc_rms_window_init_f32(&rms, 32u) != DPC_OK) ||
        (dpc_i2t_init_f32(&i2t, 2.0f, 0.001f, 1.0f, 0.999f) != DPC_OK) ||
        (dpc_plausibility_init_f32(&check, 1.0f, 0.5f, 2u, 2u) != DPC_OK))
    {
        return 1;
    }
    const uint32_t total = 100000000u;
    for (uint32_t i = 0u; i < total; ++i)
    {
        const dpc_f32_t sample = ((i & 1u) != 0u) ? -1.0f : 1.0f;
        if ((dpc_energy_run_f32(&energy, sample) != DPC_OK) ||
            (dpc_rms_window_push_f32(&rms, sample) != DPC_OK) ||
            (dpc_i2t_run_f32(&i2t, sample) != 0u) ||
            (dpc_plausibility_run_f32(&check, sample, sample) != 0u))
        {
            return 2;
        }
        if ((i & 65535u) == 65535u)
        {
            if ((dpc_isfinite_f32(energy.joule) == 0u) ||
                (dpc_isfinite_f32(rms.square_sum) == 0u) ||
                (rms.square_sum < 0.0f) || (rms.square_sum > 32.1f))
            {
                return 3;
            }
        }
    }
    if ((energy.joule > 0.01f) || (energy.joule < -0.01f) ||
        (rms.count != 32u) || (rms.index != 0u) ||
        (i2t.tripped != 0u) || (check.fault != 0u))
    {
        return 4;
    }
    printf("DPCK B5 100000000 measurement/protection updates passed\n");
    return 0;
}
