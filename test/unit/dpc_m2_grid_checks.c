/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m2_grid_checks.c
 *  @brief M2 电网同步算法的边界、解析波形和数值长跑测试。
 */
#include "dpc_m2_grid_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpck.h"
#include "L0/core/dpc_finite.h"
#include "dpc_m2_grid_vectors.h"

#define DPC_M2_REQUIRE(condition)                                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static uint16_t dpc_m2_close(dpc_f32_t actual, dpc_f32_t target, dpc_f32_t tolerance)
{
    const dpc_f32_t diff = actual - target;
    return (uint16_t)((diff >= -tolerance) && (diff <= tolerance));
}

/** @brief 独立 binary64 参考向量，比对双线性 SOGI 和均值递推。 */
uint32_t dpc_test_m2_grid_golden(void)
{
    const dpc_f32_t             ts      = 1.0e-4f;
    const dpc_srf_pll_cfg_f32_t srf_cfg = {
        ts, 90.0f, 2000.0f, DPC_M_TWO_PI_F32 * 50.0f, DPC_M_TWO_PI_F32 * 40.0f, DPC_M_TWO_PI_F32 * 60.0f};
    const dpc_sogi_pll_cfg_f32_t sogi_cfg = {srf_cfg, 1.41421356f, 1.0f};
    dpc_sogi_pll_f32_t           sogi;
    dpc_power_f32_t              power;
    DPC_M2_REQUIRE(dpc_sogi_pll_init_f32(&sogi, &sogi_cfg) == DPC_OK);
    DPC_M2_REQUIRE(dpc_power_init_f32(&power, ts, 0.004f) == DPC_OK);

    for (uint32_t i = 0u; i < sizeof(dpc_m2_sogi_vectors) / sizeof(dpc_m2_sogi_vectors[0]); ++i)
    {
        const dpc_f32_t *row = dpc_m2_sogi_vectors[i];
        (void)dpc_sogi_pll_run_f32(&sogi, row[0]);
        DPC_M2_REQUIRE(dpc_m2_close(sogi.quadrature.alpha, row[1], 3.0e-5f));
        DPC_M2_REQUIRE(dpc_m2_close(sogi.quadrature.beta, row[2], 3.0e-5f));
    }

    for (uint32_t i = 0u; i < sizeof(dpc_m2_power_vectors) / sizeof(dpc_m2_power_vectors[0]); ++i)
    {
        const dpc_f32_t *row = dpc_m2_power_vectors[i];
        dpc_power_update_f32(&power, row[0], row[1]);
        DPC_M2_REQUIRE(dpc_m2_close(power.p.out, row[2], 2.0e-5f));
        DPC_M2_REQUIRE(dpc_m2_close(power.v2.out, row[3], 2.0e-5f));
        DPC_M2_REQUIRE(dpc_m2_close(power.i2.out, row[4], 2.0e-5f));
    }
    return 0u;
}

uint32_t dpc_test_m2_grid_contracts(void)
{
    dpc_rms_f32_t          rms;
    dpc_power_f32_t        power;
    dpc_power_out_f32_t    out;
    dpc_zcd_f32_t          zcd;
    dpc_srf_pll_f32_t      srf;
    dpc_sogi_pll_f32_t     sogi;
    dpc_srf_pll_cfg_f32_t  srf_cfg  = {1.0e-4f, 90.0f, 2000.0f, 314.15927f, 251.32741f, 376.99112f};
    dpc_sogi_pll_cfg_f32_t sogi_cfg = {0};
    sogi_cfg.srf                    = srf_cfg;
    sogi_cfg.k                      = 1.41421356f;
    sogi_cfg.input_scale            = 1.0f / 325.0f;

    DPC_M2_REQUIRE(dpc_rms_init_f32(NULL, 1.0e-4f, 0.2f) == DPC_ERR_PARAM);
    DPC_M2_REQUIRE(dpc_rms_init_f32(&rms, 0.0f, 0.2f) == DPC_ERR_RANGE);
    DPC_M2_REQUIRE(dpc_rms_init_f32(&rms, DPC_TEST_INF_F32, 0.2f) == DPC_ERR_PARAM);
    DPC_M2_REQUIRE(dpc_rms_init_f32(&rms, 1.0e-4f, 0.2f) == DPC_OK);
    DPC_M2_REQUIRE(dpc_m2_close(dpc_rms_value_f32(&rms), 0.0f, 1.0e-6f));

    DPC_M2_REQUIRE(dpc_power_init_f32(NULL, 1.0e-4f, 0.2f) == DPC_ERR_PARAM);
    DPC_M2_REQUIRE(dpc_power_init_f32(&power, 1.0e-4f, DPC_TEST_NAN_F32) == DPC_ERR_PARAM);
    DPC_M2_REQUIRE(dpc_power_init_f32(&power, 1.0e-4f, 0.2f) == DPC_OK);
    dpc_power_read_f32(&power, &out);
    DPC_M2_REQUIRE(dpc_m2_close(out.power_factor, 0.0f, 1.0e-6f));
    DPC_M2_REQUIRE(dpc_m2_close(out.apparent, 0.0f, 1.0e-6f));

    DPC_M2_REQUIRE(dpc_zcd_init_f32(NULL, 0.1f) == DPC_ERR_PARAM);
    DPC_M2_REQUIRE(dpc_zcd_init_f32(&zcd, DPC_TEST_NAN_F32) == DPC_ERR_PARAM);
    DPC_M2_REQUIRE(dpc_zcd_init_f32(&zcd, 0.0f) == DPC_ERR_RANGE);
    DPC_M2_REQUIRE(dpc_zcd_init_f32(&zcd, 1.0f) == DPC_OK);
    DPC_M2_REQUIRE(dpc_zcd_run_f32(&zcd, 2.0f) == DPC_ZCD_NONE);
    DPC_M2_REQUIRE(dpc_zcd_run_f32(&zcd, -0.8f) == DPC_ZCD_NONE);
    DPC_M2_REQUIRE(dpc_zcd_run_f32(&zcd, -2.0f) == DPC_ZCD_FALLING);
    DPC_M2_REQUIRE(dpc_zcd_run_f32(&zcd, 0.8f) == DPC_ZCD_NONE);
    DPC_M2_REQUIRE(dpc_zcd_run_f32(&zcd, 2.0f) == DPC_ZCD_RISING);
    DPC_M2_REQUIRE(dpc_zcd_run_f32(&zcd, 2.0f) == DPC_ZCD_NONE);

    DPC_M2_REQUIRE(dpc_srf_pll_init_f32(NULL, &srf_cfg) == DPC_ERR_PARAM);
    DPC_M2_REQUIRE(dpc_srf_pll_init_f32(&srf, NULL) == DPC_ERR_PARAM);
    srf_cfg.ts = DPC_TEST_NAN_F32;
    DPC_M2_REQUIRE(dpc_srf_pll_init_f32(&srf, &srf_cfg) == DPC_ERR_PARAM);
    srf_cfg.ts        = 1.0e-4f;
    srf_cfg.omega_min = srf_cfg.omega_nom;
    DPC_M2_REQUIRE(dpc_srf_pll_init_f32(&srf, &srf_cfg) == DPC_ERR_RANGE);
    srf_cfg.omega_min = 251.32741f;
    DPC_M2_REQUIRE(dpc_srf_pll_init_f32(&srf, &srf_cfg) == DPC_OK);
    DPC_M2_REQUIRE(dpc_m2_close(srf.omega, srf_cfg.omega_nom, 1.0e-4f));

    DPC_M2_REQUIRE(dpc_sogi_pll_init_f32(NULL, &sogi_cfg) == DPC_ERR_PARAM);
    DPC_M2_REQUIRE(dpc_sogi_pll_init_f32(&sogi, NULL) == DPC_ERR_PARAM);
    sogi_cfg.input_scale = DPC_TEST_INF_F32;
    DPC_M2_REQUIRE(dpc_sogi_pll_init_f32(&sogi, &sogi_cfg) == DPC_ERR_PARAM);
    sogi_cfg.input_scale = 1.0f / 325.0f;
    sogi_cfg.k           = 0.0f;
    DPC_M2_REQUIRE(dpc_sogi_pll_init_f32(&sogi, &sogi_cfg) == DPC_ERR_RANGE);
    sogi_cfg.k = 1.41421356f;
    DPC_M2_REQUIRE(dpc_sogi_pll_init_f32(&sogi, &sogi_cfg) == DPC_OK);
    return 0u;
}

uint32_t dpc_test_m2_grid_waveforms(void)
{
    const dpc_f32_t             ts           = 1.0e-4f;
    const dpc_f32_t             omega_real   = DPC_M_TWO_PI_F32 * 51.0f;
    const dpc_f32_t             phase_offset = 0.6f;
    const dpc_f32_t             current_lag  = 0.35f;
    const dpc_srf_pll_cfg_f32_t srf_cfg      = {
        ts, 90.0f, 2000.0f, DPC_M_TWO_PI_F32 * 50.0f, DPC_M_TWO_PI_F32 * 40.0f, DPC_M_TWO_PI_F32 * 60.0f};
    const dpc_sogi_pll_cfg_f32_t sogi_cfg = {srf_cfg, 1.41421356f, 1.0f / 325.0f};
    dpc_srf_pll_f32_t            srf;
    dpc_sogi_pll_f32_t           sogi;
    dpc_rms_f32_t                rms;
    dpc_power_f32_t              power;
    dpc_power_out_f32_t          out;
    dpc_zcd_f32_t                zcd;
    uint32_t                     rising  = 0u;
    uint32_t                     falling = 0u;
    dpc_f32_t                    phase   = phase_offset;
    DPC_M2_REQUIRE(dpc_srf_pll_init_f32(&srf, &srf_cfg) == DPC_OK);
    DPC_M2_REQUIRE(dpc_sogi_pll_init_f32(&sogi, &sogi_cfg) == DPC_OK);
    DPC_M2_REQUIRE(dpc_rms_init_f32(&rms, ts, 0.25f) == DPC_OK);
    DPC_M2_REQUIRE(dpc_power_init_f32(&power, ts, 0.25f) == DPC_OK);
    DPC_M2_REQUIRE(dpc_zcd_init_f32(&zcd, 5.0f) == DPC_OK);

    for (uint32_t sample = 0u; sample < 20000u; ++sample)
    {
        dpc_sincos_f32_t trig;
        dpc_sincos_f32_t shifted;
        dpc_trig_sincos_f32(phase, &trig);
        dpc_trig_sincos_f32(dpc_angle_wrap_pm_pi_f32(phase - current_lag), &shifted);
        const dpc_ab_f32_t ab      = {trig.cos, trig.sin};
        const dpc_f32_t    voltage = 325.0f * trig.cos;
        const dpc_f32_t    current = 10.0f * shifted.cos;
        (void)dpc_srf_pll_run_f32(&srf, &ab);
        (void)dpc_sogi_pll_run_f32(&sogi, voltage);
        dpc_rms_update_f32(&rms, voltage);
        dpc_power_update_f32(&power, voltage, current);
        const uint32_t edge = dpc_zcd_run_f32(&zcd, voltage);
        rising += (edge == DPC_ZCD_RISING) ? 1u : 0u;
        falling += (edge == DPC_ZCD_FALLING) ? 1u : 0u;
        phase += omega_real * ts;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
    }

    DPC_M2_REQUIRE(dpc_m2_close(dpc_angle_diff_f32(srf.theta, phase), 0.0f, 0.025f));
    DPC_M2_REQUIRE(dpc_m2_close(srf.omega, omega_real, 0.8f));
    DPC_M2_REQUIRE(dpc_m2_close(dpc_angle_diff_f32(sogi.pll.theta, phase), 0.0f, 0.08f));
    DPC_M2_REQUIRE(dpc_m2_close(sogi.pll.omega, omega_real, 2.0f));
    DPC_M2_REQUIRE(dpc_m2_close(dpc_rms_value_f32(&rms), 325.0f * 0.70710678f, 4.0f));
    dpc_power_read_f32(&power, &out);
    DPC_M2_REQUIRE(dpc_m2_close(out.active, 1625.0f * 0.93937271f, 40.0f));
    DPC_M2_REQUIRE(dpc_m2_close(out.power_factor, 0.93937271f, 0.025f));
    DPC_M2_REQUIRE(dpc_m2_close(out.apparent, 1625.0f, 40.0f));
    DPC_M2_REQUIRE((rising >= 100u) && (rising <= 103u));
    DPC_M2_REQUIRE((falling >= 100u) && (falling <= 103u));
    return 0u;
}

uint32_t dpc_test_m2_grid_long_run(void)
{
    dpc_rms_f32_t   rms;
    dpc_power_f32_t power;
    dpc_zcd_f32_t   zcd;
    DPC_M2_REQUIRE(dpc_rms_init_f32(&rms, 1.0e-4f, 0.1f) == DPC_OK);
    DPC_M2_REQUIRE(dpc_power_init_f32(&power, 1.0e-4f, 0.1f) == DPC_OK);
    DPC_M2_REQUIRE(dpc_zcd_init_f32(&zcd, 0.1f) == DPC_OK);
    for (uint32_t index = 0u; index < 1000000u; ++index)
    {
        const dpc_f32_t sample = (index & 1u) ? 1.0f : -1.0f;
        dpc_rms_update_f32(&rms, sample);
        dpc_power_update_f32(&power, sample, -sample);
        (void)dpc_zcd_run_f32(&zcd, sample);
    }
    dpc_power_out_f32_t out;
    dpc_power_read_f32(&power, &out);
    DPC_M2_REQUIRE(dpc_m2_close(dpc_rms_value_f32(&rms), 1.0f, 0.01f));
    DPC_M2_REQUIRE(dpc_m2_close(out.active, -1.0f, 0.01f));
    DPC_M2_REQUIRE(dpc_m2_close(out.power_factor, -1.0f, 0.01f));
    DPC_M2_REQUIRE(dpc_isfinite_f32(out.apparent) != 0u);
    return 0u;
}
