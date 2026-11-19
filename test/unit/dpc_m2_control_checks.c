/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m2_control_checks.c
 *  @brief PR、Notch 和 ATO 的参数、独立黄金向量和波形回归。
 */
#include "dpc_m2_control_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpc_m2_control_vectors.h"
#include "dpck.h"
#include "L0/core/dpc_finite.h"

#define DPC_M2_TEST(test)                                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(test))                                                                                                   \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static uint16_t dpc_m2_near(dpc_f32_t actual, dpc_f32_t target, dpc_f32_t tolerance)
{
    const dpc_f32_t err = actual - target;
    return (uint16_t)((err >= -tolerance) && (err <= tolerance));
}

static const dpc_pr_cfg_f32_t    dpc_pr_good    = {1.0e-4f, 0.4f, 3.0f, 314.15926536f, 20.0f, -4.0f, 4.0f};
static const dpc_notch_cfg_f32_t dpc_notch_good = {1.0e-4f, 50.0f, 0.01f, 0.15f};
static const dpc_ato_cfg_f32_t   dpc_ato_good   = {1.0e-4f, 100.0f, 3000.0f, 400.0f};

uint32_t dpc_test_m2_control_contracts(void)
{
    dpc_pr_f32_t        pr;
    dpc_notch_f32_t     notch;
    dpc_ato_f32_t       ato;
    dpc_pr_cfg_f32_t    pr_cfg    = dpc_pr_good;
    dpc_notch_cfg_f32_t notch_cfg = dpc_notch_good;
    dpc_ato_cfg_f32_t   ato_cfg   = dpc_ato_good;

    DPC_M2_TEST(dpc_pr_init_f32(NULL, &pr_cfg) == DPC_ERR_PARAM);
    DPC_M2_TEST(dpc_pr_init_f32(&pr, NULL) == DPC_ERR_PARAM);
    pr_cfg.omega = DPC_TEST_NAN_F32;
    DPC_M2_TEST(dpc_pr_init_f32(&pr, &pr_cfg) == DPC_ERR_PARAM);
    pr_cfg           = dpc_pr_good;
    pr_cfg.bandwidth = 0.0f;
    DPC_M2_TEST(dpc_pr_init_f32(&pr, &pr_cfg) == DPC_ERR_RANGE);
    pr_cfg       = dpc_pr_good;
    pr_cfg.ts    = 0.001f;
    pr_cfg.omega = 1000.0f;
    DPC_M2_TEST(dpc_pr_init_f32(&pr, &pr_cfg) == DPC_ERR_RANGE);
    DPC_M2_TEST(dpc_pr_init_f32(&pr, &dpc_pr_good) == DPC_OK);

    DPC_M2_TEST(dpc_notch_init_f32(NULL, &notch_cfg) == DPC_ERR_PARAM);
    DPC_M2_TEST(dpc_notch_init_f32(&notch, NULL) == DPC_ERR_PARAM);
    notch_cfg.ts = DPC_TEST_INF_F32;
    DPC_M2_TEST(dpc_notch_init_f32(&notch, &notch_cfg) == DPC_ERR_PARAM);
    notch_cfg              = dpc_notch_good;
    notch_cfg.zero_damping = notch_cfg.pole_damping;
    DPC_M2_TEST(dpc_notch_init_f32(&notch, &notch_cfg) == DPC_ERR_RANGE);
    DPC_M2_TEST(dpc_notch_init_f32(&notch, &dpc_notch_good) == DPC_OK);

    DPC_M2_TEST(dpc_ato_init_f32(NULL, &ato_cfg) == DPC_ERR_PARAM);
    DPC_M2_TEST(dpc_ato_init_f32(&ato, NULL) == DPC_ERR_PARAM);
    ato_cfg.kp = DPC_TEST_NAN_F32;
    DPC_M2_TEST(dpc_ato_init_f32(&ato, &ato_cfg) == DPC_ERR_PARAM);
    ato_cfg             = dpc_ato_good;
    ato_cfg.speed_limit = 0.0f;
    DPC_M2_TEST(dpc_ato_init_f32(&ato, &ato_cfg) == DPC_ERR_RANGE);
    DPC_M2_TEST(dpc_ato_init_f32(&ato, &dpc_ato_good) == DPC_OK);
    return 0u;
}

uint32_t dpc_test_m2_control_golden(void)
{
    dpc_pr_f32_t    pr;
    dpc_notch_f32_t notch;
    DPC_M2_TEST(dpc_pr_init_f32(&pr, &dpc_pr_good) == DPC_OK);
    DPC_M2_TEST(dpc_notch_init_f32(&notch, &dpc_notch_good) == DPC_OK);
    for (uint32_t i = 0u; i < sizeof(dpc_m2_control_vectors) / sizeof(dpc_m2_control_vectors[0]); ++i)
    {
        const dpc_f32_t *row = dpc_m2_control_vectors[i];
        DPC_M2_TEST(dpc_m2_near(dpc_pr_run_f32(&pr, row[0]), row[1], 0.003f));
        DPC_M2_TEST(dpc_m2_near(dpc_notch_run_f32(&notch, row[0]), row[2], 0.003f));
    }
    return 0u;
}

uint32_t dpc_test_m2_control_dynamics(void)
{
    dpc_pr_f32_t    pr;
    dpc_notch_f32_t notch;
    dpc_ato_f32_t   ato;
    DPC_M2_TEST(dpc_pr_init_f32(&pr, &dpc_pr_good) == DPC_OK);
    DPC_M2_TEST(dpc_notch_init_f32(&notch, &dpc_notch_good) == DPC_OK);
    DPC_M2_TEST(dpc_ato_init_f32(&ato, &dpc_ato_good) == DPC_OK);
    dpc_f32_t measured   = 0.8f;
    dpc_f32_t phase      = 0.0f;
    dpc_f32_t attenuated = 0.0f;
    dpc_f32_t original   = 0.0f;
    for (uint32_t i = 0u; i < 15000u; ++i)
    {
        const dpc_f32_t sine     = dpc_port_sin_f32(phase);
        const dpc_f32_t filtered = dpc_notch_run_f32(&notch, sine);
        const dpc_f32_t output   = dpc_pr_run_f32(&pr, (i < 10000u) ? 10.0f : 0.0f);
        DPC_M2_TEST(dpc_isfinite_f32(output) != 0u);
        if (i > 13000u)
        {
            original += sine * sine;
            attenuated += filtered * filtered;
        }
        phase += DPC_M_TWO_PI_F32 * 50.0f * 1.0e-4f;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
        (void)dpc_ato_run_f32(&ato, measured);
        measured += 80.0f * 1.0e-4f;
        if (measured >= DPC_M_TWO_PI_F32)
        {
            measured -= DPC_M_TWO_PI_F32;
        }
    }
    DPC_M2_TEST(attenuated < original * 0.03f);
    DPC_M2_TEST(dpc_m2_near(dpc_angle_diff_f32(ato.theta, measured), 0.0f, 0.04f));
    DPC_M2_TEST(dpc_m2_near(ato.omega, 80.0f, 1.0f));
    return 0u;
}
