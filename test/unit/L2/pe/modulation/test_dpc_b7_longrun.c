/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b7_longrun.c
 *  @brief B7 有状态调制器（PFM / Burst / Dither 三角波与 PRBS）1e8 拍长期有界与无漂移验收。
 */
#include "L0/core/dpc_finite.h"
#include "L2/pe/modulation/dpc_burst_f32.h"
#include "L2/pe/modulation/dpc_dither_f32.h"
#include "L2/pe/modulation/dpc_pfm_f32.h"
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    const dpc_pfm_cfg_f32_t    pcfg = {1.0e-4f, 120000.0f, 80000.0f, 200000.0f, 5.0e6f};
    const dpc_burst_cfg_f32_t  bcfg = {0.25f, 0.55f, 4u, 4u};
    const dpc_dither_cfg_f32_t tcfg = {100000.0f, 0.05f, 90000.0f, 110000.0f, 5u, 1u, DPC_DITHER_TRIANGLE, 0u};
    const dpc_dither_cfg_f32_t rcfg = {100000.0f, 0.05f, 90000.0f, 110000.0f, 1u, 0x12345678u, DPC_DITHER_PRBS, 0u};
    dpc_pfm_f32_t              pfm;
    dpc_burst_f32_t            burst;
    dpc_dither_f32_t           tri;
    dpc_dither_f32_t           prbs;
    if ((dpc_pfm_init_f32(&pfm, &pcfg) != DPC_OK) || (dpc_burst_init_f32(&burst, &bcfg) != DPC_OK) ||
        (dpc_dither_init_f32(&tri, &tcfg) != DPC_OK) || (dpc_dither_init_f32(&prbs, &rcfg) != DPC_OK))
    {
        return 1;
    }

    const uint32_t total = 100000000u;
    for (uint32_t i = 0u; i < total; ++i)
    {
        const dpc_f32_t req  = ((i & 32u) != 0u) ? 160000.0f : 90000.0f;
        const dpc_f32_t load = ((i & 16u) != 0u) ? 0.7f : 0.1f;
        const dpc_f32_t f    = dpc_pfm_run_f32(&pfm, req);
        const uint32_t  g    = dpc_burst_run_f32(&burst, load, 1u);
        dpc_f32_t       ft   = 0.0f;
        dpc_f32_t       fr   = 0.0f;
        if ((dpc_dither_run_f32(&tri, 1u, &ft) != DPC_OK) || (dpc_dither_run_f32(&prbs, 1u, &fr) != DPC_OK))
        {
            return 2;
        }
        if ((i & 65535u) == 65535u)
        {
            if ((dpc_isfinite_f32(f) == 0u) || (f < 80000.0f) || (f > 200000.0f) || (g > 1u) ||
                (dpc_isfinite_f32(ft) == 0u) || (ft < 90000.0f) || (ft > 110000.0f) ||
                (dpc_isfinite_f32(fr) == 0u) || (fr < 90000.0f) || (fr > 110000.0f) || (prbs.prng == 0u))
            {
                return 3;
            }
        }
    }

    /* 1e8 为周期 10 的整倍数，三角波整数相位无漂移必须精确回零。 */
    if ((tri.step != 0u) || (prbs.prng == 0u))
    {
        return 4;
    }
    printf("DPCK B7 100000000 modulation updates passed\n");
    return 0;
}
