/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m2_f64_checks.c
 *  @brief M2 生成双精度 API 的数值精度、同步及分支校验。
 */
#include "dpc_m2_f64_checks.h"
#include "dpck.h"
#include "L0/core/dpc_finite.h"

#define DPC_F64_CHECK(condition)                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static uint16_t dpc_f64_near(dpc_f64_t value, dpc_f64_t expected, dpc_f64_t tolerance)
{
    const dpc_f64_t err = value - expected;
    return (uint16_t)((err >= -tolerance) && (err <= tolerance));
}

uint32_t dpc_test_m2_f64_numeric(void)
{
    dpc_sincos_f64_t trig;
    dpc_trig_sincos_f64(DPC_M_PI_F64 / 3.0, &trig);
    DPC_F64_CHECK(dpc_f64_near(trig.sin, 0.86602540378443864676, 1.0e-13));
    DPC_F64_CHECK(dpc_f64_near(trig.cos, 0.5, 1.0e-13));
    DPC_F64_CHECK(dpc_f64_near(dpc_clamp_f64(1.5, -1.0, 1.0), 1.0, 1.0e-14));

    dpc_pi_f64_t           pi;
    const dpc_pi_cfg_f64_t pi_cfg = {0.5, 1.0, 0.125, -1.0, 1.0};
    DPC_F64_CHECK(dpc_pi_init_f64(&pi, &pi_cfg) == DPC_OK);
    DPC_F64_CHECK(dpc_f64_near(dpc_pi_run_f64(&pi, 0.5), 0.3125, 1.0e-14));

    dpc_biquad_f64_t           biquad;
    const dpc_biquad_cfg_f64_t lowpass = {0.125, 0.25, 0.125, -0.5, 0.125};
    DPC_F64_CHECK(dpc_biquad_init_f64(&biquad, &lowpass) == DPC_OK);
    DPC_F64_CHECK(dpc_f64_near(dpc_biquad_run_f64(&biquad, 1.0), 0.125, 1.0e-14));
    dpc_2p2z_f64_t           second;
    const dpc_2p2z_cfg_f64_t simple = {{1.0, 0.0, 0.0}, {0.0, 0.0}, -1.0, 1.0};
    DPC_F64_CHECK(dpc_2p2z_init_f64(&second, &simple) == DPC_OK);
    DPC_F64_CHECK(dpc_f64_near(dpc_2p2z_run_f64(&second, 0.2), 0.2, 1.0e-14));

    dpc_pr_f64_t           pr;
    const dpc_pr_cfg_f64_t pr_cfg = {0.0001, 0.4, 3.0, 314.15926535898, 20.0, -4.0, 4.0};
    DPC_F64_CHECK(dpc_pr_init_f64(&pr, &pr_cfg) == DPC_OK);
    for (uint32_t i = 0u; i < 100u; ++i)
    {
        const dpc_f64_t output = dpc_pr_run_f64(&pr, 1.5);
        DPC_F64_CHECK(dpc_isfinite_f64(output) != 0u);
        DPC_F64_CHECK(output >= -4.0 && output <= 4.0);
    }

    dpc_notch_f64_t           notch;
    const dpc_notch_cfg_f64_t notch_cfg = {0.0001, 50.0, 0.01, 0.15};
    DPC_F64_CHECK(dpc_notch_init_f64(&notch, &notch_cfg) == DPC_OK);
    DPC_F64_CHECK(dpc_isfinite_f64(dpc_notch_run_f64(&notch, 3.0)) != 0u);

    dpc_rms_f64_t       rms;
    dpc_power_f64_t     power;
    dpc_power_out_f64_t output;
    DPC_F64_CHECK(dpc_rms_init_f64(&rms, 0.0001, 0.025) == DPC_OK);
    DPC_F64_CHECK(dpc_power_init_f64(&power, 0.0001, 0.025) == DPC_OK);
    for (uint32_t i = 0u; i < 4000u; ++i)
    {
        dpc_rms_update_f64(&rms, 5.0);
        dpc_power_update_f64(&power, 100.0, -2.0);
    }
    DPC_F64_CHECK(dpc_f64_near(dpc_rms_value_f64(&rms), 5.0, 2.0e-6));
    dpc_power_read_f64(&power, &output);
    DPC_F64_CHECK(dpc_f64_near(output.active, -200.0, 2.0e-4));
    DPC_F64_CHECK(dpc_f64_near(output.power_factor, -1.0, 1.0e-13));

    dpc_zcd_f64_t zcd;
    DPC_F64_CHECK(dpc_zcd_init_f64(&zcd, 0.01) == DPC_OK);
    DPC_F64_CHECK(dpc_zcd_run_f64(&zcd, 0.1) == DPC_ZCD_NONE);
    DPC_F64_CHECK(dpc_zcd_run_f64(&zcd, -0.1) == DPC_ZCD_FALLING);
    DPC_F64_CHECK(dpc_zcd_run_f64(&zcd, 0.1) == DPC_ZCD_RISING);
    return 0u;
}

uint32_t dpc_test_m2_f64_observers(void)
{
    const dpc_f64_t             ts      = 0.0001;
    const dpc_srf_pll_cfg_f64_t srf_cfg = {
        ts, 90.0, 2000.0, DPC_M_TWO_PI_F64 * 50.0, DPC_M_TWO_PI_F64 * 40.0, DPC_M_TWO_PI_F64 * 60.0};
    const dpc_sogi_pll_cfg_f64_t sogi_cfg = {srf_cfg, 1.4142135623730951, 1.0};
    dpc_sogi_pll_f64_t           sogi;
    DPC_F64_CHECK(dpc_sogi_pll_init_f64(&sogi, &sogi_cfg) == DPC_OK);
    dpc_f64_t phase = 0.6;
    for (uint32_t i = 0u; i < 12000u; ++i)
    {
        dpc_sincos_f64_t trig;
        dpc_trig_sincos_f64(phase, &trig);
        (void)dpc_sogi_pll_run_f64(&sogi, trig.cos);
        phase += DPC_M_TWO_PI_F64 * 51.0 * ts;
        if (phase >= DPC_M_TWO_PI_F64)
        {
            phase -= DPC_M_TWO_PI_F64;
        }
    }
    const dpc_f64_t angle_error = dpc_angle_diff_f64(sogi.pll.theta, phase);
    DPC_F64_CHECK(dpc_f64_near(angle_error, 0.0, 0.08));
    DPC_F64_CHECK(dpc_f64_near(sogi.pll.omega, DPC_M_TWO_PI_F64 * 51.0, 2.0));

    dpc_ato_f64_t           ato;
    const dpc_ato_cfg_f64_t ato_cfg = {ts, 120.0, 3400.0, 400.0};
    DPC_F64_CHECK(dpc_ato_init_f64(&ato, &ato_cfg) == DPC_OK);
    dpc_f64_t actual = 0.4;
    for (uint32_t i = 0u; i < 5000u; ++i)
    {
        (void)dpc_ato_run_f64(&ato, actual);
        actual += 220.0 * ts;
        if (actual >= DPC_M_TWO_PI_F64)
        {
            actual -= DPC_M_TWO_PI_F64;
        }
    }
    DPC_F64_CHECK(dpc_f64_near(dpc_angle_diff_f64(ato.theta, actual), 0.0, 0.03));
    DPC_F64_CHECK(dpc_f64_near(ato.omega, 220.0, 1.0));

    dpc_smo_cfg_f64_t config = {0};
    config.pll.ts            = ts;
    config.pll.kp            = 120.0;
    config.pll.ki            = 3400.0;
    config.pll.omega_nom     = 220.0;
    config.pll.omega_min     = 20.0;
    config.pll.omega_max     = 500.0;
    config.rs                = 0.3;
    config.ls                = 0.00225;
    config.slide_gain        = 12.0;
    config.boundary          = 0.8;
    config.emf_tau           = 0.0006;
    config.emf_scale         = 0.12;
    config.emf_min           = 1.8;
    config.q_tolerance       = 0.38;
    config.confirm_ticks     = 100u;
    dpc_smo_f64_t smo;
    DPC_F64_CHECK(dpc_smo_init_f64(&smo, &config) == DPC_OK);
    const dpc_ab_f64_t zero = {0.0, 0.0};
    for (uint32_t i = 0u; i < 1000u; ++i)
    {
        dpc_smo_run_f64(&smo, &zero, &zero);
        DPC_F64_CHECK(smo.valid == 0u);
    }
    return 0u;
}
