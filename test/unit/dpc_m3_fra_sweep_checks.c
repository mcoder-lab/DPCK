/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m3_fra_sweep_checks.c
 *  @brief FRA 多频点实际离散一阶模型扫描，对照独立解析波特图。
 */
#include "dpc_m3_full_checks.h"
#include "L2/ctrl/observer/dpc_fra_f32.h"
#include "L0/core/dpc_finite.h"

#define DPC_M3_CHECK(cond)                                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

typedef struct
{
    uint32_t  samples_per_cycle;
    dpc_f32_t real;
    dpc_f32_t imag;
} dpc_m3_bode_case_t;

/** H(z)=(1-0.85)/(z-0.85)，独立计算的角频率复数标杆。 */
static const dpc_m3_bode_case_t dpc_m3_bode[] = {
    {16u, 0.07295313f, -0.37788481f},  {32u, 0.35562012f, -0.53047287f},  {64u, 0.70969609f, -0.47913016f},
    {128u, 0.90922148f, -0.29983028f}, {256u, 0.97578719f, -0.15996797f}, {512u, 0.99384384f, -0.08134745f},
};

uint32_t dpc_test_m3_fra_sweep(void)
{
    for (uint32_t case_index = 0u; case_index < 6u; ++case_index)
    {
        dpc_fra_cfg_f32_t    cfg = {1.0f, dpc_m3_bode[case_index].samples_per_cycle, 128u};
        dpc_fra_f32_t        fra;
        dpc_fra_result_f32_t result;
        DPC_M3_CHECK(dpc_fra_init_f32(&fra, &cfg) == DPC_OK);
        dpc_f32_t      y     = 0.0f;
        dpc_f32_t      old_x = 0.0f;
        const uint32_t total = cfg.samples_per_cycle * cfg.cycles;
        for (uint32_t n = 0u; n < total; ++n)
        {
            const dpc_f32_t x = dpc_fra_injection_f32(&fra);
            y                 = 0.85f * y + 0.15f * old_x;
            old_x             = x;
            (void)dpc_fra_sample_f32(&fra, y);
        }
        DPC_M3_CHECK(dpc_fra_finish_f32(&fra, &result) == DPC_OK);
        const dpc_f32_t delta_re = result.real - dpc_m3_bode[case_index].real;
        const dpc_f32_t delta_im = result.imag - dpc_m3_bode[case_index].imag;
        DPC_M3_CHECK(delta_re > -0.015f && delta_re < 0.015f);
        DPC_M3_CHECK(delta_im > -0.015f && delta_im < 0.015f);
        DPC_M3_CHECK(dpc_isfinite_f32(result.real) && dpc_isfinite_f32(result.imag));
    }
    return 0u;
}
