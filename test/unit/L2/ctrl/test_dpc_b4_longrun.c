/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b4_longrun.c
 *  @brief B4 1e8 步 PI 回算与固定周期重复控制漂移验证。
 */
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/controller/dpc_repetitive_f32.h"
#include "L0/core/dpc_finite.h"
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    const dpc_pi_cfg_f32_t pi_cfg = {0.3f, 0.4f, 0.01f, -1.0f, 1.0f};
    const dpc_repetitive_cfg_f32_t rep_cfg = {0.2f, 0.5f, -1.0f, 1.0f, 32u};
    dpc_pi_adv_f32_t pi;
    dpc_repetitive_f32_t rep;
    if ((dpc_pi_adv_init_f32(&pi, &pi_cfg, DPC_PI_AW_BACKCALC, 0.5f) != DPC_OK) ||
        (dpc_repetitive_init_f32(&rep, &rep_cfg) != DPC_OK))
    {
        return 1;
    }
    dpc_f32_t latest = 0.0f;
    const uint32_t total = 100000000u;
    for (uint32_t i = 0u; i < total; ++i)
    {
        const dpc_f32_t error = ((i & 1u) != 0u) ? -0.25f : 0.25f;
        latest = dpc_pi_adv_run_f32(&pi, error) + dpc_repetitive_run_f32(&rep, error);
        if ((i & 65535u) == 65535u)
        {
            if ((dpc_isfinite_f32(latest) == 0u) || (dpc_isfinite_f32(pi.integ) == 0u) ||
                (latest < -2.0f) || (latest > 2.0f))
            {
                return 2;
            }
        }
    }
    if ((rep.index != 0u) || (dpc_isfinite_f32(latest) == 0u) ||
        (pi.out < -1.0f) || (pi.out > 1.0f))
    {
        return 3;
    }
    printf("DPCK B4 100000000 PI/repetitive updates passed\n");
    return 0;
}
