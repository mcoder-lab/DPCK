/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b6_longrun.c
 *  @brief B6 数值状态一亿拍稳定性验证，不依赖板级硬件。
 */
#include "L2/ctrl/observer/dpc_sogi_f32.h"
#include "L2/ctrl/observer/dpc_sogi_fll_f32.h"
#include "L2/ctrl/observer/dpc_dob_f32.h"
#include "L2/ctrl/observer/dpc_luenberger_f32.h"
#include "L0/core/dpc_finite.h"
#include <stdint.h>
#include <stdio.h>
int main(void)
{
    dpc_sogi_f32_t sogi;
    dpc_sogi_fll_f32_t fll;
    dpc_dob_f32_t dob;
    dpc_luenberger_f32_t obs;
    dpc_ab_f32_t ab;
    const dpc_sogi_cfg_f32_t s = {0.0001f,314.0f,1.0f,1.0f};
    const dpc_sogi_fll_cfg_f32_t f = {0.0001f,314.0f,250.0f,400.0f,1.0f,50.0f,0.1f};
    const dpc_dob_cfg_f32_t d = {0.8f,0.2f,0.5f,0.2f,10.0f};
    const dpc_luenberger_cfg_f32_t l =
        {0.9f,0.0f,0.0f,0.8f,0.1f,0.1f,1.0f,0.0f,0.5f,0.0f};
    if ((dpc_sogi_init_f32(&sogi,&s) != DPC_OK) ||
        (dpc_sogi_fll_init_f32(&fll,&f) != DPC_OK) ||
        (dpc_dob_init_f32(&dob,&d) != DPC_OK) ||
        (dpc_luenberger_init_f32(&obs,&l) != DPC_OK))
    {
        return 1;
    }
    for (uint32_t i = 0u; i < 100000000u; ++i)
    {
        const dpc_f32_t sample = ((i & 1u) != 0u) ? 0.1f : -0.1f;
        if ((dpc_sogi_run_f32(&sogi, sample, &ab) != DPC_OK) ||
            (dpc_sogi_fll_run_f32(&fll, sample) != DPC_OK) ||
            (dpc_dob_run_f32(&dob, 0.0f, 0.0f) != DPC_OK) ||
            (dpc_luenberger_run_f32(&obs, 0.1f, 0.1f) != DPC_OK))
        {
            return 2;
        }
        if ((i & UINT32_C(65535)) == UINT32_C(65535))
        {
            if ((dpc_isfinite_f32(ab.alpha) == 0u) ||
                (dpc_isfinite_f32(ab.beta) == 0u) ||
                (dpc_isfinite_f32(fll.omega) == 0u) ||
                (dpc_isfinite_f32(dob.disturbance) == 0u) ||
                (dpc_isfinite_f32(obs.x1) == 0u) ||
                (fll.omega < 250.0f) || (fll.omega > 400.0f) ||
                (ab.alpha < -2.0f) || (ab.alpha > 2.0f))
            {
                return 3;
            }
        }
    }
    printf("DPCK B6 100000000 stable observer updates passed\n");
    return 0;
}
