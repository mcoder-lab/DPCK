/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_b6_guards.c
 *  @brief B6 逐字段有效域、不依赖旧 M3 的异常参数与失效状态压力验证。
 */
#include "dpck.h"
#include "unity.h"
#include "dpc_test_nonfinite_f32.h"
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

/* 各项先从完整有效配置复制，保证只检测指定成员的拒绝路径。 */
#define B6_FIELD(init, object, cfg, source, member, value, expected) \
    do \
    { \
        (cfg) = (source); \
        (cfg).member = (value); \
        TEST_ASSERT_EQUAL_INT((expected), (init)(&(object), &(cfg))); \
    } while (0)

void b6_guard_sogi(void)
{
    const dpc_sogi_cfg_f32_t good = {0.0001f,314.0f,1.0f,1.0f};
    dpc_sogi_cfg_f32_t cfg = good;
    dpc_sogi_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sogi_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sogi_init_f32(&obj, NULL));
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, omega, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, k, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, input_scale, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, ts, 0.01f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, omega, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, omega, 2000.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, k, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, k, 4.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, input_scale, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_init_f32, obj, cfg, good, input_scale, 1.0e7f, DPC_ERR_RANGE);
    cfg = good;
    cfg.ts = 0.001f;
    cfg.omega = 900.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sogi_init_f32(&obj, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_init_f32(&obj, &good));
    dpc_ab_f32_t result;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_sogi_run_f32(NULL,0.0f,&result));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_sogi_run_f32(&obj,0.0f,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_run_f32(&obj,3.0f,&result));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_run_f32(&obj,-3.0f,&result));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_run_f32(&obj,DPC_TEST_INF_F32,&result));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_run_f32(&obj,0.5f,&result));
    dpc_sogi_reset_f32(&obj);
}

void b6_guard_freqmeas(void)
{
    const dpc_freqmeas_cfg_f32_t good = {0.0001f,0.1f,40.0f,60.0f,400u};
    dpc_freqmeas_cfg_f32_t cfg = good;
    dpc_freqmeas_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_freqmeas_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_freqmeas_init_f32(&obj, NULL));
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, hysteresis, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, min_hz, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, max_hz, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, ts, 0.1f, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, hysteresis, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, hysteresis, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, min_hz, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, min_hz, 60.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, max_hz, 1001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, max_hz, 39.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, timeout, 3u, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, timeout, 1000001u, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, timeout, 150u, DPC_ERR_RANGE);
    B6_FIELD(dpc_freqmeas_init_f32, obj, cfg, good, ts, 0.005f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_freqmeas_init_f32(&obj, &good));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_freqmeas_run_f32(NULL,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_freqmeas_run_f32(&obj,DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_freqmeas_run_f32(&obj,-1.0e7f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_freqmeas_run_f32(&obj,1.0e7f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_freqmeas_run_f32(&obj,0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_freqmeas_run_f32(&obj,-0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_freqmeas_run_f32(&obj,0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_freqmeas_run_f32(&obj,0.0f));
    dpc_freqmeas_reset_f32(&obj);
}

void b6_guard_dob(void)
{
    const dpc_dob_cfg_f32_t good = {0.8f,0.2f,0.5f,0.2f,2.0f};
    dpc_dob_cfg_f32_t cfg = good;
    dpc_dob_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_dob_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_dob_init_f32(&obj, NULL));
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, a, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, b, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, l1, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, l2, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, disturbance_max, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, a, -0.1f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, a, 1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, b, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, b, 11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, l1, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, l1, 2.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, l2, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, l2, 2.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, disturbance_max, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dob_init_f32, obj, cfg, good, disturbance_max, 1.0e5f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dob_init_f32(&obj, &good));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_dob_run_f32(NULL,0.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dob_run_f32(&obj,DPC_TEST_NAN_F32,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dob_run_f32(&obj,0.0f,DPC_TEST_INF_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dob_run_f32(&obj,10001.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dob_run_f32(&obj,-10001.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dob_run_f32(&obj,0.0f,10001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dob_run_f32(&obj,0.0f,-10001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dob_run_f32(&obj,10.0f,0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,2.0f,obj.disturbance);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dob_run_f32(&obj,-20.0f,0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,-2.0f,obj.disturbance);
    dpc_dob_reset_f32(&obj);
}

void b6_guard_dsogi_pll(void)
{
    const dpc_dsogi_pll_cfg_f32_t good = {{0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},1.0f,0.1f,0.2f,4u};
    dpc_dsogi_pll_cfg_f32_t cfg = good;
    dpc_dsogi_pll_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_dsogi_pll_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_dsogi_pll_init_f32(&obj, NULL));
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, k, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, min_amplitude, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, q_tolerance, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, k, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, k, 4.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, min_amplitude, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, min_amplitude, 1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, q_tolerance, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, q_tolerance, 1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, confirm_ticks, 3u, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, confirm_ticks, 10001u, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, srf.ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_dsogi_pll_init_f32, obj, cfg, good, srf.omega_nom, 800.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_dsogi_pll_init_f32(&obj, &good));
    const dpc_ab_f32_t in = {0.1f,0.2f};
    const dpc_ab_f32_t low = {0.0f,0.0f};
    const dpc_ab_f32_t bad = {DPC_TEST_NAN_F32,0.0f};
    const dpc_ab_f32_t high = {3.0f,0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_dsogi_pll_run_f32(NULL,&in));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dsogi_pll_run_f32(&obj,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dsogi_pll_run_f32(&obj,&bad));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dsogi_pll_run_f32(&obj,&high));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dsogi_pll_run_f32(&obj,&low));
    TEST_ASSERT_EQUAL_UINT16(0u,obj.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dsogi_pll_run_f32(&obj,&in));
    const dpc_ab_f32_t below = {-3.0f,0.0f};
    const dpc_ab_f32_t hi_beta = {0.0f,3.0f};
    const dpc_ab_f32_t lo_beta = {0.0f,-3.0f};
    const dpc_ab_f32_t bad_beta = {0.0f,DPC_TEST_NAN_F32};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dsogi_pll_run_f32(&obj,&below));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dsogi_pll_run_f32(&obj,&hi_beta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dsogi_pll_run_f32(&obj,&lo_beta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dsogi_pll_run_f32(&obj,&bad_beta));
    dpc_dsogi_pll_reset_f32(&obj);
}

void b6_guard_ddsrf_pll(void)
{
    const dpc_ddsrf_pll_cfg_f32_t good = {{0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},0.001f,0.1f,0.2f,4u};
    dpc_ddsrf_pll_cfg_f32_t cfg = good;
    dpc_ddsrf_pll_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ddsrf_pll_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ddsrf_pll_init_f32(&obj, NULL));
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, tau, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, min_amplitude, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, q_tolerance, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, tau, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, tau, 1.1f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, min_amplitude, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, min_amplitude, 1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, q_tolerance, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, q_tolerance, 1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, confirm_ticks, 3u, DPC_ERR_RANGE);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, confirm_ticks, 10001u, DPC_ERR_RANGE);
    B6_FIELD(dpc_ddsrf_pll_init_f32, obj, cfg, good, srf.ts, 0.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ddsrf_pll_init_f32(&obj, &good));
    const dpc_ab_f32_t in={0.1f,0.2f};
    const dpc_ab_f32_t bad={DPC_TEST_NAN_F32,0.0f};
    const dpc_ab_f32_t high={-3.0f,0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_ddsrf_pll_run_f32(NULL,&in));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ddsrf_pll_run_f32(&obj,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ddsrf_pll_run_f32(&obj,&bad));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ddsrf_pll_run_f32(&obj,&high));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ddsrf_pll_run_f32(&obj,&in));
    dpc_ddsrf_pll_reset_f32(&obj);
}

void b6_guard_sogi_fll(void)
{
    const dpc_sogi_fll_cfg_f32_t good = {0.0001f,314.0f,250.0f,400.0f,1.0f,50.0f,0.1f};
    dpc_sogi_fll_cfg_f32_t cfg = good;
    dpc_sogi_fll_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sogi_fll_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sogi_fll_init_f32(&obj, NULL));
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, omega_nom, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, omega_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, omega_max, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, k, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, gamma, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, min_signal, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, ts, 0.01f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, omega_min, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, omega_min, 314.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, omega_nom, 400.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, omega_max, 314.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, omega_max, 1001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, k, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, k, 4.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, gamma, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, gamma, 1001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, min_signal, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, min_signal, 1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_fll_init_f32, obj, cfg, good, ts, 0.001f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_fll_init_f32(&obj, &good));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_sogi_fll_run_f32(NULL,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_fll_run_f32(&obj,DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_fll_run_f32(&obj,-3.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_fll_run_f32(&obj,3.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_run_f32(&obj,0.0f));
    obj.omega=401.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_run_f32(&obj,0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,400.0f,obj.omega);
    obj.omega=249.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_run_f32(&obj,0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,250.0f,obj.omega);
    dpc_sogi_fll_reset_f32(&obj);
}

void b6_guard_ekf(void)
{
    const dpc_ekf_cfg_f32_t good = {0.0001f,0.001f,50.0f,0.01f,1000.0f};
    dpc_ekf_cfg_f32_t cfg = good;
    dpc_ekf_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ekf_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ekf_init_f32(&obj, NULL));
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, q_theta, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, q_omega, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, r_theta, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, speed_max, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, ts, 0.02f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, q_theta, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, q_theta, 2.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, q_omega, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, q_omega, 1001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, r_theta, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, r_theta, 2.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, speed_max, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ekf_init_f32, obj, cfg, good, speed_max, 100001.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ekf_init_f32(&obj, &good));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_ekf_run_f32(NULL,0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_run_f32(&obj,DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_run_f32(&obj,-0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_run_f32(&obj,6.3f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_reset_f32(&obj,DPC_TEST_NAN_F32,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_reset_f32(&obj,0.1f,DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_reset_f32(&obj,-0.1f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_reset_f32(&obj,6.3f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_reset_f32(&obj,0.1f,1001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ekf_reset_f32(&obj,0.1f,-1001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_reset_f32(&obj,6.2f,500.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_run_f32(&obj,0.1f));
    TEST_ASSERT_TRUE(obj.theta < DPC_M_TWO_PI_F32);
}

void b6_guard_luenberger(void)
{
    const dpc_luenberger_cfg_f32_t good = {0.9f,0.0f,0.0f,0.8f,0.1f,0.1f,1.0f,0.0f,0.5f,0.0f};
    dpc_luenberger_cfg_f32_t cfg = good;
    dpc_luenberger_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_luenberger_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_luenberger_init_f32(&obj, NULL));
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, a11, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, a12, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, a21, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, a22, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, b1, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, b2, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, c1, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, c2, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, l1, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, l2, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, a11, -11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, a12, 11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, a21, 11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, a22, -11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, b1, 11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, b2, -11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, c1, 11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, c2, -11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, l1, 11.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_luenberger_init_f32, obj, cfg, good, l2, -11.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_luenberger_init_f32(&obj, &good));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_luenberger_run_f32(NULL,0.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,DPC_TEST_NAN_F32,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,0.0f,DPC_TEST_INF_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,10001.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,-10001.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,0.0f,10001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,0.0f,-10001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_luenberger_run_f32(&obj,0.0f,0.0f));
    dpc_luenberger_reset_f32(&obj);
}

void b6_guard_relay_tune(void)
{
    const dpc_relay_tune_cfg_f32_t good = {0.001f,0.1f,0.05f,2u,4u};
    dpc_relay_tune_cfg_f32_t cfg = good;
    dpc_relay_tune_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_relay_tune_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_relay_tune_init_f32(&obj, NULL));
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, amplitude, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, hysteresis, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, ts, 0.2f, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, amplitude, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, amplitude, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, hysteresis, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, hysteresis, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, cycles, 1u, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, cycles, 33u, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, min_dwell, 3u, DPC_ERR_RANGE);
    B6_FIELD(dpc_relay_tune_init_f32, obj, cfg, good, min_dwell, 4097u, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_relay_tune_init_f32(&obj, &good));
    dpc_f32_t command=5.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_relay_tune_run_f32(&obj,0.0f,0.0f,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_relay_tune_run_f32(NULL,0.0f,0.0f,&command));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_relay_tune_run_f32(&obj,DPC_TEST_NAN_F32,0.0f,&command));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_relay_tune_run_f32(&obj,0.0f,0.0f,&command));
    dpc_relay_tune_reset_f32(&obj);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_relay_tune_run_f32(&obj,0.0f,-0.1f,&command));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_relay_tune_run_f32(&obj,10001.0f,0.0f,&command));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,0.0f,command);
    dpc_relay_tune_reset_f32(&obj);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_relay_tune_run_f32(&obj,-10001.0f,0.0f,&command));
    dpc_relay_tune_reset_f32(&obj);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_relay_tune_run_f32(&obj,0.0f,10001.0f,&command));
    dpc_relay_tune_reset_f32(&obj);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_relay_tune_run_f32(&obj,0.0f,-10001.0f,&command));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,0.0f,command);
}

void b6_guard_srf_pll(void)
{
    const dpc_srf_pll_cfg_f32_t good = {0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f};
    dpc_srf_pll_cfg_f32_t cfg = good;
    dpc_srf_pll_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_srf_pll_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_srf_pll_init_f32(&obj, NULL));
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, kp, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, ki, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, omega_nom, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, omega_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, omega_max, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, ts, 0.01f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, kp, -1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, kp, 100001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, ki, -1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, ki, 1000001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, omega_min, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, omega_nom, 199.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, omega_nom, 500.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_srf_pll_init_f32, obj, cfg, good, omega_max, 1001.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_srf_pll_init_f32(&obj, &good));
    dpc_srf_pll_guard_f32_t guard;
    const dpc_ab_f32_t ab={0.5f,0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_srf_pll_guard_init_f32(NULL,&good,0.1f,0.1f,4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_srf_pll_guard_init_f32(&guard,&good,DPC_TEST_NAN_F32,0.1f,4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_srf_pll_guard_init_f32(&guard,&good,0.1f,DPC_TEST_NAN_F32,4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_srf_pll_guard_init_f32(&guard,&good,0.0f,0.1f,4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_srf_pll_guard_init_f32(&guard,&good,1.0f,0.1f,4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_srf_pll_guard_init_f32(&guard,&good,0.1f,0.0f,4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_srf_pll_guard_init_f32(&guard,&good,0.1f,1.0f,4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_srf_pll_guard_init_f32(&guard,&good,0.1f,0.1f,3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_srf_pll_guard_init_f32(&guard,&good,0.1f,0.1f,10001u));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_srf_pll_guard_init_f32(&guard,&good,0.1f,0.1f,4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_srf_pll_guard_run_f32(NULL,&ab));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_srf_pll_guard_run_f32(&guard,NULL));
    const dpc_ab_f32_t invalid={DPC_TEST_NAN_F32,0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_srf_pll_guard_run_f32(&guard,&invalid));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_srf_pll_guard_run_f32(&guard,&ab));
    dpc_srf_pll_guard_reset_f32(&guard);
}

void b6_guard_sogi_pll(void)
{
    const dpc_sogi_pll_cfg_f32_t good = {{0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},1.0f,1.0f};
    dpc_sogi_pll_cfg_f32_t cfg = good;
    dpc_sogi_pll_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sogi_pll_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sogi_pll_init_f32(&obj, NULL));
    B6_FIELD(dpc_sogi_pll_init_f32, obj, cfg, good, k, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_pll_init_f32, obj, cfg, good, input_scale, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_sogi_pll_init_f32, obj, cfg, good, k, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_pll_init_f32, obj, cfg, good, k, 4.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_pll_init_f32, obj, cfg, good, input_scale, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_pll_init_f32, obj, cfg, good, input_scale, 1.0e7f, DPC_ERR_RANGE);
    B6_FIELD(dpc_sogi_pll_init_f32, obj, cfg, good, srf.ts, 0.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sogi_pll_init_f32(&obj, &good));
    dpc_f32_t theta=5.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_sogi_pll_run_checked_f32(&obj,0.0f,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_sogi_pll_run_checked_f32(NULL,0.0f,&theta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_pll_run_checked_f32(&obj,DPC_TEST_NAN_F32,&theta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_pll_run_checked_f32(&obj,3.0f,&theta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_sogi_pll_run_checked_f32(&obj,-3.0f,&theta));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_pll_run_checked_f32(&obj,0.1f,&theta));
    dpc_sogi_pll_reset_f32(&obj);
}

void b6_guard_ato(void)
{
    const dpc_ato_cfg_f32_t good = {0.0001f,100.0f,1000.0f,500.0f};
    dpc_ato_cfg_f32_t cfg = good;
    dpc_ato_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ato_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ato_init_f32(&obj, NULL));
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, kp, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, ki, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, speed_limit, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, ts, 0.01f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, kp, -1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, kp, 100001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, ki, -1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, ki, 1000001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, speed_limit, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_ato_init_f32, obj, cfg, good, speed_limit, 100001.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ato_init_f32(&obj, &good));
    dpc_f32_t theta=3.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_ato_reset_f32(NULL,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ato_reset_f32(&obj,DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ato_reset_f32(&obj,-0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ato_reset_f32(&obj,6.3f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_ato_run_checked_f32(&obj,0.0f,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_ato_run_checked_f32(NULL,0.0f,&theta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ato_run_checked_f32(&obj,DPC_TEST_NAN_F32,&theta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ato_run_checked_f32(&obj,-0.1f,&theta));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_ato_run_checked_f32(&obj,6.3f,&theta));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ato_run_checked_f32(&obj,0.1f,&theta));
}

void b6_guard_smo(void)
{
    const dpc_smo_cfg_f32_t good = {{0.0001f,30.0f,1000.0f,314.15926536f,200.0f,500.0f},1.0f,
        0.001f,1.0f,1.0f,0.001f,0.01f,0.1f,0.2f,10u};
    dpc_smo_cfg_f32_t cfg = good;
    dpc_smo_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smo_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smo_init_f32(&obj, NULL));
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, rs, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, ls, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, slide_gain, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, boundary, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_tau, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_scale, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, q_tolerance, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, rs, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, rs, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, ls, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, ls, 0.2f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, slide_gain, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, slide_gain, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, boundary, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, boundary, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_tau, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_tau, 0.2f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_scale, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_scale, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_min, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, emf_min, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, q_tolerance, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, q_tolerance, 1.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, confirm_ticks, 9u, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, confirm_ticks, 10001u, DPC_ERR_RANGE);
    B6_FIELD(dpc_smo_init_f32, obj, cfg, good, pll.ts, 0.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_smo_init_f32(&obj, &good));
    const dpc_ab_f32_t zero={0.0f,0.0f};
    const dpc_ab_f32_t invalid={DPC_TEST_NAN_F32,0.0f};
    const dpc_ab_f32_t huge={1001.0f,0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_smo_run_checked_f32(NULL,&zero,&zero));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_smo_run_checked_f32(&obj,NULL,&zero));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_smo_run_checked_f32(&obj,&zero,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_smo_run_checked_f32(&obj,&invalid,&zero));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_smo_run_checked_f32(&obj,&huge,&zero));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_smo_run_checked_f32(&obj,&zero,&zero));
    dpc_smo_reset_f32(&obj);
}

void b6_guard_flux(void)
{
    const dpc_flux_cfg_f32_t good = {0.0001f,1.0f,0.001f,0.001f,0.01f,20.0f,1.0f};
    dpc_flux_cfg_f32_t cfg = good;
    dpc_flux_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_flux_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_flux_init_f32(&obj, NULL));
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, rs, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, ld, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, lq, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, tau, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, omega_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, flux_max, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, ts, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, ts, 0.02f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, rs, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, rs, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, ld, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, ld, 2.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, lq, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, lq, 2.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, tau, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, tau, 101.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, omega_min, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, omega_min, 10001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, flux_max, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_flux_init_f32, obj, cfg, good, flux_max, 11.0f, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_flux_init_f32(&obj, &good));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_flux_run_f32(NULL,0.0f,0.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obj,DPC_TEST_NAN_F32,0.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obj,0.0f,DPC_TEST_NAN_F32,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obj,0.0f,0.0f,DPC_TEST_NAN_F32,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obj,0.0f,0.0f,0.0f,DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_flux_run_f32(&obj,0.0f,0.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_flux_run_f32(&obj,0.0f,0.0f,0.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_flux_run_f32(&obj,-100.0f,0.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_flux_run_f32(&obj,5.0f,0.0f,0.0f,50.0f));
    dpc_flux_reset_f32(&obj);
}

void b6_guard_fra(void)
{
    const dpc_fra_cfg_f32_t good = {1.0f,32u,2u};
    dpc_fra_cfg_f32_t cfg = good;
    dpc_fra_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fra_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fra_init_f32(&obj, NULL));
    B6_FIELD(dpc_fra_init_f32, obj, cfg, good, amplitude, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    B6_FIELD(dpc_fra_init_f32, obj, cfg, good, amplitude, 0.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_fra_init_f32, obj, cfg, good, amplitude, 10001.0f, DPC_ERR_RANGE);
    B6_FIELD(dpc_fra_init_f32, obj, cfg, good, samples_per_cycle, 15u, DPC_ERR_RANGE);
    B6_FIELD(dpc_fra_init_f32, obj, cfg, good, samples_per_cycle, 4097u, DPC_ERR_RANGE);
    B6_FIELD(dpc_fra_init_f32, obj, cfg, good, cycles, 0u, DPC_ERR_RANGE);
    B6_FIELD(dpc_fra_init_f32, obj, cfg, good, cycles, 257u, DPC_ERR_RANGE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fra_init_f32(&obj, &good));
    uint16_t done=5u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_fra_sample_checked_f32(&obj,0.0f,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_fra_sample_checked_f32(NULL,0.0f,&done));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_fra_sample_checked_f32(&obj,DPC_TEST_NAN_F32,&done));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_fra_sample_checked_f32(&obj,-10001.0f,&done));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_fra_sample_checked_f32(&obj,10001.0f,&done));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_fra_sample_checked_f32(&obj,0.0f,&done));
    dpc_fra_reset_f32(&obj);
}
