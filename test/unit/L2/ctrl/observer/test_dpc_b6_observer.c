/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b6_observer.c
 *  @brief B6 同步、观测和辨识完整黄金/失锁/输入边界测试。
 */
#include "L2/ctrl/observer/dpc_sogi_f32.h"
#include "L2/ctrl/observer/dpc_dsogi_pll_f32.h"
#include "L2/ctrl/observer/dpc_freqmeas_f32.h"
#include "L2/ctrl/observer/dpc_dob_f32.h"
#include "L2/ctrl/observer/dpc_ddsrf_pll_f32.h"
#include "L2/ctrl/observer/dpc_sogi_fll_f32.h"
#include "L2/ctrl/observer/dpc_ekf_f32.h"
#include "L2/ctrl/observer/dpc_luenberger_f32.h"
#include "L2/ctrl/observer/dpc_relay_tune_f32.h"
#include "L2/ctrl/observer/dpc_srf_pll_f32.h"
#include "L2/ctrl/observer/dpc_sogi_pll_f32.h"
#include "L2/ctrl/observer/dpc_ato_f32.h"
#include "L2/ctrl/observer/dpc_smo_f32.h"
#include "L2/ctrl/observer/dpc_flux_f32.h"
#include "L2/ctrl/observer/dpc_fra_f32.h"
#if DPC_CFG_ENABLE_F64
#include "L2/ctrl/observer/dpc_sogi_f64.h"
#include "L2/ctrl/observer/dpc_dsogi_pll_f64.h"
#include "L2/ctrl/observer/dpc_freqmeas_f64.h"
#include "L2/ctrl/observer/dpc_dob_f64.h"
#include "L2/ctrl/observer/dpc_ddsrf_pll_f64.h"
#include "L2/ctrl/observer/dpc_sogi_fll_f64.h"
#include "L2/ctrl/observer/dpc_ekf_f64.h"
#include "L2/ctrl/observer/dpc_luenberger_f64.h"
#include "L2/ctrl/observer/dpc_relay_tune_f64.h"
#include "L2/ctrl/observer/dpc_srf_pll_f64.h"
#include "L2/ctrl/observer/dpc_sogi_pll_f64.h"
#include "L2/ctrl/observer/dpc_ato_f64.h"
#include "L2/ctrl/observer/dpc_smo_f64.h"
#include "L2/ctrl/observer/dpc_flux_f64.h"
#include "L2/ctrl/observer/dpc_fra_f64.h"
#endif
#include "dpc_b6_vectors.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpc_test_fp.h"
#include "unity.h"
#include <stddef.h>

void b6_guard_sogi(void);
void b6_guard_freqmeas(void);
void b6_guard_dob(void);
void b6_guard_dsogi_pll(void);
void b6_guard_ddsrf_pll(void);
void b6_guard_sogi_fll(void);
void b6_guard_ekf(void);
void b6_guard_luenberger(void);
void b6_guard_relay_tune(void);
void b6_guard_srf_pll(void);
void b6_guard_sogi_pll(void);
void b6_guard_ato(void);
void b6_guard_smo(void);
void b6_guard_flux(void);
void b6_guard_fra(void);
void b6_state_srf_pll(void);
void b6_state_flux(void);
void b6_state_fra(void);
void b6_state_dsogi_pll(void);
void b6_state_dob(void);
void b6_state_ekf(void);
void b6_state_luenberger(void);
void b6_state_relay_tune(void);
void b6_state_sogi_fll(void);
void setUp(void)
{
}
void tearDown(void)
{
}

static const dpc_srf_pll_cfg_f32_t grid_cfg =
    {0.0001f, 30.0f, 1000.0f, 314.15926536f, 200.0f, 500.0f};
static const dpc_sogi_cfg_f32_t sogi_cfg = {0.0001f, 314.0f, 1.0f, 1.0f};

static void test_b6_sogi_python_bilinear_and_recovery(void)
{
    dpc_sogi_f32_t sogi;
    dpc_ab_f32_t out = {1.0f, 1.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_init_f32(&sogi, &sogi_cfg));
    for (uint16_t i = 0u; i < 32u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_run_f32(&sogi, dpc_b6_input_f32[i], &out));
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, dpc_b6_sogi_alpha_f32[i], out.alpha);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, dpc_b6_sogi_beta_f32[i], out.beta);
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sogi_run_f32(&sogi, DPC_TEST_NAN_F32, &out));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, sogi.out.alpha);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, sogi.out.beta);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_run_f32(&sogi, 0.5f, &out));
    dpc_sogi_reset_f32(&sogi);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, sogi.previous);
}
static void test_b6_dob_python_plant(void)
{
    const dpc_dob_cfg_f32_t cfg = {0.8f, 0.2f, 0.5f, 0.2f, 2.0f};
    dpc_dob_f32_t obs;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dob_init_f32(&obs, &cfg));
    for (uint16_t i = 0u; i < 32u; ++i)
    {
        const dpc_f32_t applied = (i >= 16u) ? 0.2f : 0.0f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dob_run_f32(&obs,
                              dpc_b6_dob_measured_f32[i], applied));
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, dpc_b6_dob_xhat_f32[i], obs.xhat);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, dpc_b6_dob_disturbance_f32[i], obs.disturbance);
    }
    TEST_ASSERT_EQUAL_UINT16(1u, obs.valid);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_dob_run_f32(&obs, DPC_TEST_NAN_F32, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, obs.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, obs.disturbance);
}
static void test_b6_luenberger_python_oracle(void)
{
    const dpc_luenberger_cfg_f32_t cfg =
        {0.9f, 0.0f, 0.0f, 0.8f, 0.1f, 0.1f, 1.0f, 0.0f, 0.5f, 0.0f};
    dpc_luenberger_f32_t obs;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_luenberger_init_f32(&obs, &cfg));
    for (uint16_t i = 0u; i < 32u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_luenberger_run_f32(&obs, 0.1f,
                              dpc_b6_luenberger_input_f32[i]));
        TEST_ASSERT_FLOAT_WITHIN(0.0002f, dpc_b6_luenberger_x1_f32[i], obs.x1);
        TEST_ASSERT_FLOAT_WITHIN(0.0002f, dpc_b6_luenberger_x2_f32[i], obs.x2);
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_luenberger_run_f32(&obs, 0.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, obs.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, obs.x1);
}
static void test_b6_ekf_python_angle_covariance(void)
{
    const dpc_ekf_cfg_f32_t cfg = {0.0001f, 0.001f, 50.0f, 0.01f, 1000.0f};
    dpc_ekf_f32_t ekf;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ekf_init_f32(&ekf, &cfg));
    for (uint16_t i = 0u; i < 32u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ekf_run_f32(&ekf, dpc_b6_ekf_measured_f32[i]));
        TEST_ASSERT_FLOAT_WITHIN(0.0004f, dpc_b6_ekf_theta_f32[i], ekf.theta);
        TEST_ASSERT_FLOAT_WITHIN(0.0004f, dpc_b6_ekf_omega_f32[i], ekf.omega);
    }
    TEST_ASSERT_TRUE(ekf.p11 > 0.0f);
    TEST_ASSERT_TRUE(ekf.p22 > 0.0f);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ekf_run_f32(&ekf, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, ekf.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ekf_reset_f32(&ekf, 6.2f, -40.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ekf_run_f32(&ekf, 0.1f));
    TEST_ASSERT_TRUE(ekf.theta >= 0.0f);
    TEST_ASSERT_TRUE(ekf.theta < DPC_M_TWO_PI_F32);
}

static void test_b6_freqmeas_full_cycle_and_timeout(void)
{
    const dpc_freqmeas_cfg_f32_t cfg = {0.0001f, 0.1f, 40.0f, 60.0f, 400u};
    dpc_freqmeas_f32_t freq;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_freqmeas_init_f32(&freq, &cfg));
    dpc_f32_t phase = 0.0f;
    for (uint16_t i = 0u; i < 900u; ++i)
    {
        const dpc_f32_t sample = dpc_trig_sin_f32(phase);
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_freqmeas_run_f32(&freq, sample));
        phase += 0.03141592653589793f;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
    }
    TEST_ASSERT_EQUAL_UINT16(1u, freq.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.26f, 50.0f, freq.hz);
    for (uint16_t i = 0u; i < 500u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_freqmeas_run_f32(&freq, 0.0f));
    }
    TEST_ASSERT_EQUAL_UINT16(0u, freq.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, freq.hz);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_freqmeas_run_f32(&freq, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, freq.started);
}
static void test_b6_synchronization_positive_negative_and_unlock(void)
{
    const dpc_dsogi_pll_cfg_f32_t dc = { {0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},
                                       1.0f, 0.1f, 0.2f, 4u };
    const dpc_ddsrf_pll_cfg_f32_t ec = { {0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},
                                       0.001f,0.1f,0.2f,4u };
    dpc_dsogi_pll_f32_t dsogi;
    dpc_ddsrf_pll_f32_t ddsrf;
    dpc_srf_pll_guard_f32_t guard;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dsogi_pll_init_f32(&dsogi, &dc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ddsrf_pll_init_f32(&ddsrf, &ec));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_srf_pll_guard_init_f32(&guard, &grid_cfg,
                          0.1f, 0.2f, 4u));
    dpc_f32_t phase = 0.0f;
    dpc_ab_f32_t input;
    for (uint32_t i = 0u; i < 3500u; ++i)
    {
        dpc_sincos_f32_t sc;
        dpc_trig_sincos_f32(phase, &sc);
        input.alpha = sc.cos;
        input.beta = sc.sin;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dsogi_pll_run_f32(&dsogi, &input));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ddsrf_pll_run_f32(&ddsrf, &input));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_srf_pll_guard_run_f32(&guard, &input));
        phase += 0.03141592653589793f;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
    }
    TEST_ASSERT_TRUE(dsogi.positive.alpha*dsogi.positive.alpha +
                     dsogi.positive.beta*dsogi.positive.beta > 0.25f);
    TEST_ASSERT_TRUE(dsogi.negative.alpha*dsogi.negative.alpha +
                     dsogi.negative.beta*dsogi.negative.beta < 0.06f);
    TEST_ASSERT_EQUAL_UINT16(1u, dsogi.valid);
    TEST_ASSERT_EQUAL_UINT16(1u, ddsrf.valid);
    TEST_ASSERT_EQUAL_UINT16(1u, guard.valid);
    const dpc_ab_f32_t low = {0.0f, 0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dsogi_pll_run_f32(&dsogi, &low));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_srf_pll_guard_run_f32(&guard, &low));
    TEST_ASSERT_EQUAL_UINT16(0u, guard.valid);
    input.alpha = DPC_TEST_NAN_F32;
    input.beta = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_dsogi_pll_run_f32(&dsogi, &input));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ddsrf_pll_run_f32(&ddsrf, &input));
    TEST_ASSERT_EQUAL_UINT16(0u, dsogi.valid);
    TEST_ASSERT_EQUAL_UINT16(0u, ddsrf.valid);
}

static void test_b6_sogi_fll_frequency_limit_and_reset(void)
{
    const dpc_sogi_fll_cfg_f32_t cfg = {0.0001f, 314.0f, 250.0f, 400.0f, 1.0f, 50.0f, 0.1f};
    dpc_sogi_fll_f32_t fll;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_fll_init_f32(&fll, &cfg));
    dpc_f32_t phase = 0.0f;
    for (uint32_t i = 0u; i < 3000u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_fll_run_f32(&fll, dpc_trig_sin_f32(phase)));
        phase += 0.03141592653589793f;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
    }
    TEST_ASSERT_EQUAL_UINT16(1u, fll.valid);
    TEST_ASSERT_TRUE(fll.omega >= cfg.omega_min);
    TEST_ASSERT_TRUE(fll.omega <= cfg.omega_max);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sogi_fll_run_f32(&fll, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, fll.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, cfg.omega_nom, fll.omega);
}
static void test_b6_relay_tune_ku_tu_and_safety(void)
{
    const dpc_relay_tune_cfg_f32_t cfg = {0.001f,0.1f,0.05f,2u,4u};
    dpc_relay_tune_f32_t relay;
    dpc_f32_t command = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_relay_tune_init_f32(&relay, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_relay_tune_finish_f32(&relay));
    for (uint16_t i = 0u; i < 65u; ++i)
    {
        const dpc_f32_t measured = (((i/10u) & 1u) != 0u) ? -0.5f : 0.5f;
        const dpc_status_t status = dpc_relay_tune_run_f32(&relay, 0.0f, measured, &command);
        if (relay.done != 0u)
        {
            TEST_ASSERT_EQUAL_INT(DPC_OK, status);
            TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, command);
            break;
        }
        TEST_ASSERT_EQUAL_INT(DPC_OK, status);
    }
    TEST_ASSERT_EQUAL_UINT16(1u, relay.done);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_relay_tune_finish_f32(&relay));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.2546479f, relay.ku);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.02f, relay.tu);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_relay_tune_run_f32(&relay, 0.0f, 0.0f, &command));
    dpc_relay_tune_reset_f32(&relay);
    TEST_ASSERT_EQUAL_UINT16(0u, relay.done);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_relay_tune_run_f32(&relay,
                          DPC_TEST_NAN_F32, 0.0f, &command));
    TEST_ASSERT_EQUAL_UINT16(1u, relay.done);
}
static void test_b6_legacy_ato_sogi_smo_flux_fra(void)
{
    dpc_ato_f32_t ato;
    const dpc_ato_cfg_f32_t ac = {0.0001f, 100.0f, 1000.0f, 500.0f};
    dpc_sogi_pll_f32_t sp;
    const dpc_sogi_pll_cfg_f32_t sc = {{0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},
                                      1.0f, 1.0f};
    dpc_smo_f32_t smo;
    const dpc_smo_cfg_f32_t smoc = {
        {0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},
        1.0f,0.001f,1.0f,1.0f,0.001f,0.01f,0.1f,0.2f,10u
    };
    dpc_flux_f32_t flux;
    const dpc_flux_cfg_f32_t fc = {0.0001f,1.0f,0.001f,0.001f,0.01f,20.0f,1.0f};
    dpc_fra_f32_t fra;
    const dpc_fra_cfg_f32_t frac = {1.0f,32u,2u};
    dpc_ab_f32_t zero = {0.0f,0.0f};
    dpc_f32_t theta = 0.0f;
    uint16_t done = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ato_init_f32(&ato, &ac));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ato_reset_f32(&ato, 3.14159265f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 3.14159265f, ato.theta);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ato_run_checked_f32(&ato, 3.14f, &theta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ato_run_checked_f32(&ato,
                          DPC_TEST_NAN_F32, &theta));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_pll_init_f32(&sp, &sc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_pll_run_checked_f32(&sp, 0.1f, &theta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sogi_pll_run_checked_f32(&sp,
                          DPC_TEST_NAN_F32, &theta));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_smo_init_f32(&smo, &smoc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_smo_run_checked_f32(&smo, &zero, &zero));
    TEST_ASSERT_EQUAL_UINT32(0u, smo.valid);
    zero.alpha = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smo_run_checked_f32(&smo, &zero, &zero));
    TEST_ASSERT_EQUAL_UINT32(0u, smo.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_flux_init_f32(&flux, &fc));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_flux_run_f32(&flux, 31.4f, 0.0f, 0.0f, 314.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_flux_run_f32(&flux, 31.4f, 0.0f, 0.0f, 314.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.1f, flux.flux);
    dpc_flux_reset_f32(&flux);
    TEST_ASSERT_EQUAL_UINT32(0u, flux.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fra_init_f32(&fra, &frac));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fra_sample_checked_f32(&fra,
                          DPC_TEST_NAN_F32, &done));
    for (uint16_t i = 0u; i < 64u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fra_sample_checked_f32(&fra,
                              2.0f*dpc_fra_injection_f32(&fra), &done));
    }
    TEST_ASSERT_EQUAL_UINT16(1u, done);
    dpc_fra_result_f32_t result;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fra_finish_f32(&fra, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.02f, 2.0f, result.real);
    dpc_fra_reset_f32(&fra);
    TEST_ASSERT_EQUAL_UINT32(0u, fra.count);
}

static void test_b6_fll_tracks_non_nominal_45_55_hz(void)
{
    const dpc_sogi_fll_cfg_f32_t cfg = {0.0001f,314.0f,250.0f,400.0f,1.0f,1000.0f,0.1f};
    dpc_sogi_fll_f32_t fll;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_init_f32(&fll,&cfg));
    dpc_f32_t phase=0.0f;
    for (uint32_t i=0u;i<30000u;++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_run_f32(&fll,dpc_trig_sin_f32(phase)));
        phase += 0.03455751918f;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
    }
    TEST_ASSERT_EQUAL_UINT16(1u,fll.valid);
    TEST_ASSERT_FLOAT_WITHIN(2.0f,345.5752f,fll.omega);
    dpc_sogi_fll_reset_f32(&fll);
    phase=0.0f;
    for (uint32_t i=0u;i<30000u;++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_run_f32(&fll,dpc_trig_sin_f32(phase)));
        phase += 0.028274334f;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
    }
    TEST_ASSERT_EQUAL_UINT16(1u,fll.valid);
    TEST_ASSERT_FLOAT_WITHIN(2.0f,282.7433f,fll.omega);
}

static void test_b6_negative_sequence_decoupling(void)
{
    const dpc_dsogi_pll_cfg_f32_t dc = {
        {0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},1.0f,0.1f,0.2f,4u
    };
    const dpc_ddsrf_pll_cfg_f32_t ec = {
        {0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},0.001f,0.1f,0.2f,4u
    };
    dpc_dsogi_pll_f32_t dsogi;
    dpc_ddsrf_pll_f32_t ddsrf;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dsogi_pll_init_f32(&dsogi,&dc));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ddsrf_pll_init_f32(&ddsrf,&ec));
    dpc_f32_t phase=0.0f;
    for (uint32_t i=0u;i<6000u;++i)
    {
        dpc_sincos_f32_t positive;
        dpc_sincos_f32_t negative;
        dpc_trig_sincos_f32(phase,&positive);
        dpc_f32_t neg_phase=phase+0.5f;
        if (neg_phase >= DPC_M_TWO_PI_F32)
        {
            neg_phase -= DPC_M_TWO_PI_F32;
        }
        dpc_trig_sincos_f32(neg_phase,&negative);
        const dpc_ab_f32_t ab = {
            positive.cos + 0.25f*negative.cos,
            positive.sin - 0.25f*negative.sin
        };
        TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dsogi_pll_run_f32(&dsogi,&ab));
        TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ddsrf_pll_run_f32(&ddsrf,&ab));
        phase += 0.03141592653589793f;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
    }
    const dpc_f32_t dsogi_pos2=dsogi.positive.alpha*dsogi.positive.alpha +
                               dsogi.positive.beta*dsogi.positive.beta;
    const dpc_f32_t dsogi_neg2=dsogi.negative.alpha*dsogi.negative.alpha +
                               dsogi.negative.beta*dsogi.negative.beta;
    const dpc_f32_t ddsrf_neg2=ddsrf.neg.d*ddsrf.neg.d+ddsrf.neg.q*ddsrf.neg.q;
    TEST_ASSERT_TRUE(dsogi_pos2 > 0.8f && dsogi_pos2 < 1.2f);
    TEST_ASSERT_TRUE(dsogi_neg2 > 0.03f && dsogi_neg2 < 0.09f);
    TEST_ASSERT_TRUE(ddsrf.pos.d > 0.85f);
    TEST_ASSERT_TRUE(ddsrf_neg2 > 0.03f && ddsrf_neg2 < 0.09f);
    TEST_ASSERT_EQUAL_UINT16(1u,dsogi.valid);
    TEST_ASSERT_EQUAL_UINT16(1u,ddsrf.valid);
}
#if DPC_CFG_ENABLE_F64
static void test_b6_f64_golden_vectors(void)
{
    const dpc_sogi_cfg_f64_t sc = {0.0001,314.0,1.0,1.0};
    const dpc_dob_cfg_f64_t dc = {0.8,0.2,0.5,0.2,2.0};
    const dpc_luenberger_cfg_f64_t lc = {0.9,0.0,0.0,0.8,0.1,0.1,1.0,0.0,0.5,0.0};
    const dpc_ekf_cfg_f64_t ec = {0.0001,0.001,50.0,0.01,1000.0};
    dpc_sogi_f64_t sogi;
    dpc_ab_f64_t quadrature;
    dpc_dob_f64_t dob;
    dpc_luenberger_f64_t luenberger;
    dpc_ekf_f64_t ekf;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_init_f64(&sogi, &sc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dob_init_f64(&dob, &dc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_luenberger_init_f64(&luenberger, &lc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ekf_init_f64(&ekf, &ec));
    for (uint16_t i = 0u; i < 32u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_run_f64(&sogi, dpc_b6_input_f64[i], &quadrature));
        TEST_ASSERT_DOUBLE_WITHIN(0.0000001, dpc_b6_sogi_alpha_f64[i], quadrature.alpha);
        TEST_ASSERT_DOUBLE_WITHIN(0.0000001, dpc_b6_sogi_beta_f64[i], quadrature.beta);
        const dpc_f64_t applied = (i >= 16u) ? 0.2 : 0.0;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dob_run_f64(&dob,dpc_b6_dob_measured_f64[i],applied));
        TEST_ASSERT_DOUBLE_WITHIN(0.0000001, dpc_b6_dob_disturbance_f64[i], dob.disturbance);
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_luenberger_run_f64(&luenberger,0.1,
                              dpc_b6_luenberger_input_f64[i]));
        TEST_ASSERT_DOUBLE_WITHIN(0.0000001, dpc_b6_luenberger_x1_f64[i], luenberger.x1);
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ekf_run_f64(&ekf,dpc_b6_ekf_measured_f64[i]));
        TEST_ASSERT_DOUBLE_WITHIN(0.0000001, dpc_b6_ekf_theta_f64[i], ekf.theta);
        TEST_ASSERT_DOUBLE_WITHIN(0.0000001, dpc_b6_ekf_omega_f64[i], ekf.omega);
    }
}
#endif
int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_b6_sogi_python_bilinear_and_recovery);
    RUN_TEST(test_b6_dob_python_plant);
    RUN_TEST(test_b6_luenberger_python_oracle);
    RUN_TEST(test_b6_ekf_python_angle_covariance);
    RUN_TEST(test_b6_freqmeas_full_cycle_and_timeout);
    RUN_TEST(test_b6_synchronization_positive_negative_and_unlock);
    RUN_TEST(test_b6_sogi_fll_frequency_limit_and_reset);
    RUN_TEST(test_b6_fll_tracks_non_nominal_45_55_hz);
    RUN_TEST(test_b6_negative_sequence_decoupling);
    RUN_TEST(test_b6_relay_tune_ku_tu_and_safety);
    RUN_TEST(test_b6_legacy_ato_sogi_smo_flux_fra);
    RUN_TEST(b6_guard_sogi);
    RUN_TEST(b6_guard_freqmeas);
    RUN_TEST(b6_guard_dob);
    RUN_TEST(b6_guard_dsogi_pll);
    RUN_TEST(b6_guard_ddsrf_pll);
    RUN_TEST(b6_guard_sogi_fll);
    RUN_TEST(b6_guard_ekf);
    RUN_TEST(b6_guard_luenberger);
    RUN_TEST(b6_guard_relay_tune);
    RUN_TEST(b6_guard_srf_pll);
    RUN_TEST(b6_guard_sogi_pll);
    RUN_TEST(b6_guard_ato);
    RUN_TEST(b6_guard_smo);
    RUN_TEST(b6_guard_flux);
    RUN_TEST(b6_guard_fra);
    RUN_TEST(b6_state_srf_pll);
    RUN_TEST(b6_state_flux);
    RUN_TEST(b6_state_fra);
    RUN_TEST(b6_state_dsogi_pll);
    RUN_TEST(b6_state_dob);
    RUN_TEST(b6_state_ekf);
    RUN_TEST(b6_state_luenberger);
    RUN_TEST(b6_state_relay_tune);
    RUN_TEST(b6_state_sogi_fll);


#if DPC_CFG_ENABLE_F64
    RUN_TEST(test_b6_f64_golden_vectors);
#endif
    return UNITY_END();
}
