/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m1_checks.c
 *  @brief M1 组件黄金向量、跨零、保护和极端值测试。
 */
#include "dpc_m1_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpc_m1_fixture.h"
#include "dpc_m1_vectors.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

#define DPC_CHECK(condition)                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static uint16_t dpc_close_f32(dpc_f32_t actual, dpc_f32_t expected, dpc_f32_t tolerance)
{
    const dpc_f32_t diff = actual - expected;
    return (uint16_t)((diff <= tolerance) && (diff >= -tolerance));
}

static uint32_t dpc_test_trig_transform(void)
{
    for (uint32_t index = 0u; index < sizeof(dpc_m1_trig_vectors) / sizeof(dpc_m1_trig_vectors[0]); ++index)
    {
        const dpc_f32_t *row = dpc_m1_trig_vectors[index];
        dpc_sincos_f32_t trig;
        dpc_trig_sincos_f32(row[0], &trig);
        DPC_CHECK(dpc_close_f32(trig.sin, row[1], 3.0e-6f));
        DPC_CHECK(dpc_close_f32(trig.cos, row[2], 3.0e-6f));
        DPC_CHECK(dpc_close_f32(dpc_port_sin_poly_f32(dpc_angle_wrap_pm_pi_f32(row[0])), row[1], 3.0e-6f));
        const dpc_abc_f32_t phase = {2.0f, -0.5f, -1.5f};
        dpc_abc_f32_t       recovered;
        dpc_ab_f32_t        ab;
        dpc_ab_f32_t        inverse;
        dpc_dq_f32_t        dq;
        dpc_clarke_f32(&phase, &ab);
        DPC_CHECK(dpc_close_f32(ab.alpha, 2.0f, 1.0e-6f));
        DPC_CHECK(dpc_close_f32(ab.beta, 0.577350269f, 1.0e-6f));
        dpc_park_f32(&ab, &trig, &dq);
        dpc_park_inv_f32(&dq, &trig, &inverse);
        dpc_clarke_inv_f32(&inverse, &recovered);
        DPC_CHECK(dpc_close_f32(recovered.a, phase.a, 1.0e-5f));
        DPC_CHECK(dpc_close_f32(recovered.b, phase.b, 1.0e-5f));
        DPC_CHECK(dpc_close_f32(recovered.c, phase.c, 1.0e-5f));
    }
    DPC_CHECK(dpc_close_f32(dpc_angle_wrap_pm_pi_f32(DPC_M_PI_F32), -DPC_M_PI_F32, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_angle_diff_f32(0.1f, DPC_M_TWO_PI_F32 - 0.1f), 0.2f, 1.0e-6f));
    return 0u;
}

static uint32_t dpc_test_filters(void)
{
    const dpc_biquad_cfg_f32_t good     = {0.125f, 0.25f, 0.125f, -0.5f, 0.125f};
    const dpc_biquad_cfg_f32_t unstable = {1.0f, 0.0f, 0.0f, -2.0f, 0.0f};
    const dpc_2p2z_cfg_f32_t   cfg2     = {{0.4f, 0.15f, -0.05f}, {-0.4f, 0.15f}, -0.6f, 0.65f};
    const dpc_3p3z_cfg_f32_t   cfg3     = {{0.2f, 0.1f, -0.03f, 0.025f}, {-0.45f, 0.21f, -0.08f}, -0.45f, 0.4f};
    dpc_lpf1_f32_t             lpf;
    dpc_biquad_f32_t           biquad;
    dpc_2p2z_f32_t             second;
    dpc_3p3z_f32_t             third;

    DPC_CHECK(dpc_lpf1_init_f32(NULL, 1.0f, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_lpf1_init_f32(&lpf, DPC_TEST_INF_F32, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_lpf1_init_f32(&lpf, 1.0f, 0.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_lpf1_init_f32(&lpf, 3.0f, 1.0f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(lpf.alpha, 0.75f, 1.0e-6f));
    DPC_CHECK(dpc_lpf1_init_f32(&lpf, 1.0f, 3.0f) == DPC_OK);
    DPC_CHECK(dpc_biquad_init_f32(&biquad, &unstable) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_biquad_init_f32(&biquad, &good) == DPC_OK);
    DPC_CHECK(dpc_2p2z_init_f32(&second, &cfg2) == DPC_OK);
    DPC_CHECK(dpc_3p3z_init_f32(&third, &cfg3) == DPC_OK);

    for (uint32_t index = 0u; index < sizeof(dpc_m1_filter_vectors) / sizeof(dpc_m1_filter_vectors[0]); ++index)
    {
        const dpc_f32_t *row = dpc_m1_filter_vectors[index];
        DPC_CHECK(dpc_close_f32(dpc_lpf1_run_f32(&lpf, row[0]), row[1], 1.0e-6f));
        DPC_CHECK(dpc_close_f32(dpc_biquad_run_f32(&biquad, row[0]), row[2], 1.0e-6f));
        const dpc_f32_t next = dpc_2p2z_run_immediate_f32(&second, row[0]);
        DPC_CHECK(dpc_close_f32(next, row[3], 1.0e-6f));
        dpc_2p2z_precompute_f32(&second, row[0], next);
        DPC_CHECK(dpc_close_f32(dpc_3p3z_run_f32(&third, row[0]), row[4], 1.0e-6f));
    }

    const dpc_2p2z_cfg_f32_t limited = {{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f}, -2.0f, 2.0f};
    DPC_CHECK(dpc_2p2z_init_f32(&second, &limited) == DPC_OK);
    dpc_2p2z_precompute_f32(&second, 1.0f, 0.4f);
    DPC_CHECK(dpc_close_f32(dpc_2p2z_run_immediate_f32(&second, 0.0f), 0.4f, 1.0e-6f));
    return 0u;
}

static uint32_t dpc_test_filter_init_errors(void)
{
    dpc_lpf1_f32_t             lpf;
    dpc_biquad_f32_t           biquad;
    const dpc_biquad_cfg_f32_t bad[] = {
        {0.1f, 0.2f, 0.1f, DPC_TEST_NAN_F32, 0.0f}, {0.1f, 0.2f, 0.1f, 0.0f, DPC_TEST_NAN_F32},
        {DPC_TEST_NAN_F32, 0.2f, 0.1f, 0.0f, 0.0f}, {0.1f, DPC_TEST_NAN_F32, 0.1f, 0.0f, 0.0f},
        {0.1f, 0.2f, DPC_TEST_NAN_F32, 0.0f, 0.0f},
    };
    DPC_CHECK(dpc_lpf1_init_f32(&lpf, 1.0f, DPC_TEST_INF_F32) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_lpf1_init_f32(&lpf, 0.0f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_lpf1_init_f32(&lpf, FLT_MIN, FLT_MAX) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_biquad_init_f32(NULL, &bad[0]) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_biquad_init_f32(&biquad, NULL) == DPC_ERR_PARAM);
    for (uint32_t i = 0u; i < sizeof(bad) / sizeof(bad[0]); ++i)
    {
        DPC_CHECK(dpc_biquad_init_f32(&biquad, &bad[i]) == DPC_ERR_PARAM);
    }
    dpc_biquad_cfg_f32_t edge = {1.0f, 0.0f, 0.0f, 0.0f, -1.0f};
    DPC_CHECK(dpc_biquad_init_f32(&biquad, &edge) == DPC_ERR_RANGE);
    edge.a2 = 1.0f;
    DPC_CHECK(dpc_biquad_init_f32(&biquad, &edge) == DPC_ERR_RANGE);
    edge.a2 = 0.0f;
    edge.a1 = 1.0f;
    DPC_CHECK(dpc_biquad_init_f32(&biquad, &edge) == DPC_ERR_RANGE);
    return 0u;
}

static uint32_t dpc_test_compensator_init_errors(void)
{
    dpc_2p2z_cfg_f32_t cfg2 = {{0.0f}, {0.0f}, -1.0f, 1.0f};
    dpc_3p3z_cfg_f32_t cfg3 = {{0.0f}, {0.0f}, -1.0f, 1.0f};
    dpc_2p2z_f32_t     c2;
    dpc_3p3z_f32_t     c3;
    DPC_CHECK(dpc_2p2z_init_f32(NULL, &cfg2) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_3p3z_init_f32(NULL, &cfg3) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_2p2z_init_f32(&c2, NULL) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_3p3z_init_f32(&c3, NULL) == DPC_ERR_PARAM);
    cfg2.out_min = DPC_TEST_NAN_F32;
    cfg3.out_min = DPC_TEST_NAN_F32;
    DPC_CHECK(dpc_2p2z_init_f32(&c2, &cfg2) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_3p3z_init_f32(&c3, &cfg3) == DPC_ERR_PARAM);
    cfg2.out_min = -1.0f;
    cfg3.out_min = -1.0f;
    cfg2.out_max = DPC_TEST_INF_F32;
    cfg3.out_max = DPC_TEST_INF_F32;
    DPC_CHECK(dpc_2p2z_init_f32(&c2, &cfg2) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_3p3z_init_f32(&c3, &cfg3) == DPC_ERR_PARAM);
    cfg2.out_max = -1.0f;
    cfg3.out_max = -1.0f;
    DPC_CHECK(dpc_2p2z_init_f32(&c2, &cfg2) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_3p3z_init_f32(&c3, &cfg3) == DPC_ERR_RANGE);
    cfg2.out_max = 1.0f;
    cfg3.out_max = 1.0f;
    cfg2.a[0]    = DPC_TEST_NAN_F32;
    cfg3.a[0]    = DPC_TEST_NAN_F32;
    DPC_CHECK(dpc_2p2z_init_f32(&c2, &cfg2) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_3p3z_init_f32(&c3, &cfg3) == DPC_ERR_RANGE);
    cfg2.a[0] = 0.0f;
    cfg3.a[0] = 0.0f;
    cfg2.b[0] = -1.1e6f;
    cfg3.b[0] = -1.1e6f;
    DPC_CHECK(dpc_2p2z_init_f32(&c2, &cfg2) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_3p3z_init_f32(&c3, &cfg3) == DPC_ERR_RANGE);
    cfg2.b[0] = 0.0f;
    cfg3.b[0] = 0.0f;
    cfg2.b[2] = 1.1e6f;
    cfg3.b[3] = 1.1e6f;
    DPC_CHECK(dpc_2p2z_init_f32(&c2, &cfg2) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_3p3z_init_f32(&c3, &cfg3) == DPC_ERR_RANGE);
    return 0u;
}

static uint32_t dpc_test_interp_init_errors(void)
{
    const dpc_f32_t    good[]      = {-1.0f, 0.0f, 1.0f};
    const dpc_f32_t    nonfinite[] = {DPC_TEST_NAN_F32, 0.0f};
    const dpc_f32_t    high[]      = {FLT_MAX, 0.0f};
    const dpc_f32_t    low[]       = {-FLT_MAX, 0.0f};
    dpc_interp1d_f32_t table;
    DPC_CHECK(dpc_interp1d_init_f32(NULL, good, 3u, 0.0f, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_interp1d_init_f32(&table, NULL, 3u, 0.0f, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 3u, DPC_TEST_NAN_F32, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 3u, 0.0f, DPC_TEST_NAN_F32) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 65537u, 0.0f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 3u, 0.0f, 0.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 3u, FLT_MAX, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 3u, -FLT_MAX, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 3u, 0.0f, FLT_MAX) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 3u, 1.0e20f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, nonfinite, 2u, 0.0f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, high, 2u, 0.0f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, low, 2u, 0.0f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, good, 3u, -1.0f, 1.0f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(dpc_interp1d_run_f32(&table, 0.99999994f), 1.0f, 1.0e-6f));
    return 0u;
}

static uint32_t dpc_test_component_init_errors(void)
{
    dpc_ramp_f32_t          ramp;
    dpc_softstart_f32_t     start;
    dpc_adc_cal_f32_t       adc;
    dpc_deadtime_comp_f32_t comp;
    dpc_thresh_f32_t        limit;
    DPC_CHECK(dpc_ramp_init_f32(NULL, 1.0f, 1.0f, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, DPC_TEST_NAN_F32, 1.0f, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, 1.0f, DPC_TEST_NAN_F32, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, 1.0f, 1.0f, DPC_TEST_NAN_F32) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, 1.0f, -1.0f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, 1.0f, 1.0f, 0.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, 1.1e6f, 1.0f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, 1.0f, 1.1e6f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, 1.0f, 1.0f, 1.1e6f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_softstart_init_f32(NULL, 1.0f, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_softstart_init_f32(&start, DPC_TEST_NAN_F32, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_adc_cal_init_f32(NULL, 1.0f, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_adc_cal_init_f32(&adc, DPC_TEST_NAN_F32, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_adc_cal_init_f32(&adc, 1.0f, DPC_TEST_NAN_F32) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_deadtime_comp_init_f32(NULL, 0.02f, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_deadtime_comp_init_f32(&comp, DPC_TEST_NAN_F32, 1.0f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_deadtime_comp_init_f32(&comp, 0.02f, DPC_TEST_NAN_F32) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_deadtime_comp_init_f32(&comp, -0.02f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_deadtime_comp_init_f32(&comp, 0.11f, 1.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_deadtime_comp_init_f32(&comp, 0.02f, 0.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_deadtime_comp_init_f32(&comp, 0.02f, 1.1e6f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_thresh_init_f32(NULL, 1.0f, 0.0f, 1u) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_thresh_init_f32(&limit, DPC_TEST_NAN_F32, 0.0f, 1u) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_thresh_init_f32(&limit, 1.0f, DPC_TEST_NAN_F32, 1u) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_thresh_init_f32(&limit, 1.0f, 1.5f, 1u) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_thresh_init_f32(&limit, 1.0f, 0.0f, 0u) == DPC_ERR_RANGE);
    return 0u;
}

static uint32_t dpc_test_reference(void)
{
    static const dpc_f32_t values[] = {-1.0f, 1.0f, 2.0f};
    dpc_interp1d_f32_t     table;
    dpc_ramp_f32_t         ramp;
    dpc_softstart_f32_t    start;
    dpc_adc_cal_f32_t      adc;

    DPC_CHECK(dpc_interp1d_init_f32(&table, values, 1u, -2.0f, 2.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_interp1d_init_f32(&table, values, 3u, -2.0f, 2.0f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(dpc_interp1d_run_f32(&table, -1.0f), 0.0f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_interp1d_run_f32(&table, -10.0f), -1.0f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_interp1d_run_f32(&table, 10.0f), 2.0f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_interp1d_run_f32(&table, DPC_TEST_NAN_F32), -1.0f, 1.0e-6f));
    DPC_CHECK(dpc_ramp_init_f32(&ramp, -1.0f, 2.0f, 0.1f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_ramp_init_f32(&ramp, 1.0f, 2.0f, 0.1f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(dpc_ramp_run_f32(&ramp, 1.0f), 0.1f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_ramp_run_f32(&ramp, -1.0f), -0.1f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_ramp_run_f32(&ramp, -0.12f), -0.12f, 1.0e-6f));
    DPC_CHECK(dpc_softstart_init_f32(&start, 0.0f, 0.1f) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_softstart_init_f32(&start, 2.0f, 0.1f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(dpc_softstart_run_f32(&start, 4.0f, 1u), 0.2f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_softstart_run_f32(&start, 4.0f, 0u), 0.0f, 1.0e-6f));
    DPC_CHECK(dpc_adc_cal_init_f32(&adc, 0.0f, 50.0f) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_adc_cal_init_f32(&adc, -0.25f, 1024.0f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(dpc_adc_cal_run_f32(&adc, 1028.0f), -1.0f, 1.0e-6f));
    return 0u;
}

static uint32_t dpc_test_modulation_protection(void)
{
    dpc_thresh_f32_t        limit;
    dpc_fault_t             fault = {0};
    dpc_deadtime_comp_f32_t comp;
    dpc_abc_f32_t           duty;
    const dpc_ab_f32_t      vector = {0.2f, -0.1f};
    dpc_svpwm_run_f32(&vector, 0.02f, &duty);
    DPC_CHECK(dpc_close_f32(duty.a, 0.69330127f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(duty.b, 0.30669873f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(duty.c, 0.47990382f, 1.0e-6f));
    DPC_CHECK(dpc_deadtime_comp_init_f32(&comp, 0.02f, 0.5f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(dpc_deadtime_comp_run_f32(&comp, 0.5f, 0.25f, 0.02f), 0.51f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_deadtime_comp_run_f32(&comp, 0.03f, -5.0f, 0.02f), 0.02f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_deadtime_comp_run_f32(&comp, 0.97f, 5.0f, 0.02f), 0.98f, 1.0e-6f));

    DPC_CHECK(dpc_thresh_init_f32(&limit, 3.0f, 2.0f, 2u) == DPC_OK);
    DPC_CHECK(dpc_thresh_run_f32(&limit, 3.0f) == 0u);
    DPC_CHECK(dpc_thresh_run_f32(&limit, 2.5f) == 0u);
    DPC_CHECK(dpc_thresh_run_f32(&limit, 3.0f) == 0u);
    DPC_CHECK(dpc_thresh_run_f32(&limit, 3.0f) == 1u);
    DPC_CHECK(dpc_thresh_run_f32(&limit, 2.5f) == 1u);
    DPC_CHECK(dpc_thresh_run_f32(&limit, 2.0f) == 0u);
    DPC_CHECK(dpc_thresh_run_f32(&limit, DPC_TEST_NAN_F32) == 1u);
    dpc_fault_set(&fault, DPC_FAULT_OVERCURRENT | DPC_FAULT_ENCODER);
    dpc_fault_clear(&fault, DPC_FAULT_ENCODER);
    DPC_CHECK(fault.active == DPC_FAULT_OVERCURRENT);
    return 0u;
}

static uint32_t dpc_test_encoder(void)
{
    dpc_enc_inc_f32_t     enc;
    dpc_enc_inc_cfg_f32_t cfg = {1000u, 10u, 4u, 1};
    DPC_CHECK(dpc_enc_inc_init_f32(&enc, &cfg, 0.001f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(dpc_enc_inc_angle_f32(&enc, 135u), DPC_M_PI_F32, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_enc_inc_angle_f32(&enc, 9u), 6.25805257f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_enc_inc_run_f32(&enc, 999u), 0.0f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_enc_inc_run_f32(&enc, 2u), 18.849556f, 5.0e-5f));
    DPC_CHECK(dpc_close_f32(dpc_enc_inc_run_f32(&enc, 999u), -18.849556f, 5.0e-5f));
    cfg.direction = -1;
    DPC_CHECK(dpc_enc_inc_init_f32(&enc, &cfg, 0.001f) == DPC_OK);
    DPC_CHECK(dpc_close_f32(dpc_enc_inc_angle_f32(&enc, 9u), 0.025132741f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(dpc_enc_inc_angle_f32(&enc, 10u), 0.0f, 1.0e-6f));
    cfg.pole_pairs = 0u;
    DPC_CHECK(dpc_enc_inc_init_f32(&enc, &cfg, 0.001f) == DPC_ERR_RANGE);
    return 0u;
}

uint32_t dpc_test_m1_components(void)
{
    const uint32_t status[] = {
        dpc_test_trig_transform(),
        dpc_test_filters(),
        dpc_test_filter_init_errors(),
        dpc_test_compensator_init_errors(),
        dpc_test_interp_init_errors(),
        dpc_test_component_init_errors(),
        dpc_test_reference(),
        dpc_test_modulation_protection(),
        dpc_test_encoder(),
    };
    for (uint32_t index = 0u; index < sizeof(status) / sizeof(status[0]); ++index)
    {
        if (status[index] != 0u)
        {
            return status[index];
        }
    }
    return 0u;
}

static uint32_t dpc_test_motor_limits(void)
{
    static dpc_mc_foc_f32_t motor;
    dpc_mc_foc_out_f32_t    out;
    dpc_mc_foc_in_f32_t     in = {{0.0f, 0.0f, 0.0f}, 48.0f, 0u, 1u, 1u};
    DPC_CHECK(dpc_mc_foc_init_f32(&motor, &dpc_test_motor_config) == DPC_OK);
    dpc_mc_foc_slow_step_f32(&motor, 0u, 100.0f, 1u);
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK((out.pwm_enable == 1u) && (out.faults == 0u));
    in.currents.b = 15.0f;
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK((out.pwm_enable == 0u) && ((out.faults & DPC_FAULT_OVERCURRENT) != 0u));
    DPC_CHECK(dpc_mc_foc_clear_f32(&motor) == DPC_ERR_STATE);
    in.enable = 0u;
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK(dpc_mc_foc_clear_f32(&motor) == DPC_OK);
    in.enable        = 1u;
    in.currents.b    = 0.0f;
    in.encoder_count = 4096u;
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK((out.pwm_enable == 0u) && (out.faults == DPC_FAULT_ENCODER));
    in.enable = 0u;
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK(dpc_mc_foc_clear_f32(&motor) == DPC_OK);
    in.enable        = 1u;
    in.encoder_count = 0u;
    in.bus           = DPC_TEST_NAN_F32;
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK((out.pwm_enable == 0u) && (out.faults == DPC_FAULT_INPUT));
    return 0u;
}

static uint32_t dpc_test_foc_golden(void)
{
    dpc_foc_current_f32_t loop;
    DPC_CHECK(dpc_foc_current_init_f32(&loop, &dpc_test_motor_config.current) == DPC_OK);
    for (uint32_t index = 0u; index < sizeof(dpc_m1_foc_vectors) / sizeof(dpc_m1_foc_vectors[0]); ++index)
    {
        const dpc_f32_t *              row = dpc_m1_foc_vectors[index];
        const dpc_foc_current_in_f32_t in  = {
            {row[0], row[1], row[2]}, {row[3], row[4]}, row[5], row[6], row[7], 1.0f / row[7]};
        dpc_foc_current_out_f32_t out;
        dpc_foc_current_run_f32(&loop, &in, &out);
        DPC_CHECK(dpc_close_f32(out.current.d, row[8], 1.0e-5f));
        DPC_CHECK(dpc_close_f32(out.current.q, row[9], 1.0e-5f));
        DPC_CHECK(dpc_close_f32(out.voltage.d, row[10], 1.0e-4f));
        DPC_CHECK(dpc_close_f32(out.voltage.q, row[11], 1.0e-4f));
        DPC_CHECK(dpc_close_f32(out.duty.a, row[12], 1.0e-5f));
        DPC_CHECK(dpc_close_f32(out.duty.b, row[13], 1.0e-5f));
        DPC_CHECK(dpc_close_f32(out.duty.c, row[14], 1.0e-5f));
        DPC_CHECK(dpc_close_f32((dpc_f32_t)out.saturated, row[15], 1.0e-6f));
    }
    return 0u;
}

static uint32_t dpc_test_foc_saturation(void)
{
    dpc_foc_current_f32_t          loop;
    dpc_foc_current_out_f32_t      out;
    const dpc_foc_current_in_f32_t in = {{0.0f, 0.0f, 0.0f}, {20.0f, 20.0f}, 0.2f, 100.0f, 20.0f, 0.05f};
    DPC_CHECK(dpc_foc_current_init_f32(&loop, &dpc_test_motor_config.current) == DPC_OK);
    dpc_foc_current_run_f32(&loop, &in, &out);
    const dpc_f32_t radius = loop.radius_ratio * in.vdc;
    DPC_CHECK(out.saturated == 1u);
    DPC_CHECK(dpc_close_f32(out.voltage.d * out.voltage.d + out.voltage.q * out.voltage.q, radius * radius, 1.0e-4f));
    DPC_CHECK(dpc_close_f32(loop.d.integ, 0.0f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(loop.q.integ, 0.0f, 1.0e-6f));
    /* 强解耦前馈和误差反向时，电压虽饱和，积分仍允许朝退出方向变化。 */
    const dpc_foc_current_in_f32_t unwind = {
        {0.0f, 0.866025404f, -0.866025404f}, {-0.5f, 1.5f}, 0.0f, -4000.0f, 20.0f, 0.05f};
    dpc_foc_current_run_f32(&loop, &unwind, &out);
    DPC_CHECK(out.saturated == 1u);
    DPC_CHECK((loop.d.integ < 0.0f) && (loop.q.integ > 0.0f));
    return 0u;
}

static uint32_t dpc_test_motor_rejections(void)
{
    static dpc_mc_foc_f32_t     motor;
    static dpc_mc_foc_cfg_f32_t cfg;
    dpc_mc_foc_out_f32_t        out;
    cfg = dpc_test_motor_config;
    DPC_CHECK(dpc_mc_foc_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_mc_foc_init_f32(&motor, NULL) == DPC_ERR_PARAM);
    cfg.bus_max = cfg.bus_min;
    DPC_CHECK(dpc_mc_foc_init_f32(&motor, &cfg) == DPC_ERR_RANGE);
    cfg            = dpc_test_motor_config;
    cfg.current.ld = -0.002f;
    DPC_CHECK(dpc_mc_foc_init_f32(&motor, &cfg) == DPC_ERR_RANGE);
    cfg = dpc_test_motor_config;
    cfg.current.d.ts *= 2.0f;
    DPC_CHECK(dpc_mc_foc_init_f32(&motor, &cfg) == DPC_ERR_RANGE);
    DPC_CHECK(dpc_mc_foc_init_f32(&motor, &dpc_test_motor_config) == DPC_OK);
    dpc_mc_foc_fast_step_f32(NULL, NULL, &out);
    DPC_CHECK((out.faults == DPC_FAULT_INPUT) && (out.pwm_enable == 0u));
    dpc_mc_foc_fast_step_f32(&motor, NULL, &out);
    DPC_CHECK(out.faults == DPC_FAULT_INPUT);
    /* v2.0.0 L3-01: 空输入保持 armed=1，须显式观测 enable=0 后才允许清故障。 */
    DPC_CHECK(dpc_mc_foc_clear_f32(NULL) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_mc_foc_clear_f32(&motor) == DPC_ERR_STATE);
    dpc_mc_foc_in_f32_t in = {{0.0f, 0.0f, 0.0f}, 5.0f, 0u, 1u, 0u};
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK(dpc_mc_foc_clear_f32(&motor) == DPC_OK);
    in.enable = 1u;
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK(out.faults == DPC_FAULT_BUS);
    in.enable = 0u;
    dpc_mc_foc_fast_step_f32(&motor, &in, &out);
    DPC_CHECK(dpc_mc_foc_clear_f32(&motor) == DPC_OK);
    dpc_mc_foc_slow_step_f32(&motor, 0u, 20.0f, 1u);
    dpc_mc_foc_slow_step_f32(&motor, 1024u, 20.0f, 1u);
    DPC_CHECK(motor.fault.active == DPC_FAULT_OVERSPEED);
    DPC_CHECK(dpc_mc_foc_clear_f32(&motor) == DPC_OK);
    dpc_mc_foc_slow_step_f32(&motor, 0u, DPC_TEST_INF_F32, 1u);
    DPC_CHECK(motor.fault.active == DPC_FAULT_INPUT);
    return 0u;
}

static uint32_t dpc_test_buck_limits(void)
{
    static dpc_buck_f32_t buck;
    dpc_buck_out_f32_t    out;
    dpc_buck_in_f32_t     in = {24.0f, 0.0f, 0.0f, 12.0f, 1u, 1u};
    DPC_CHECK(dpc_buck_init_f32(&buck, &dpc_test_buck_config) == DPC_OK);
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK((out.pwm_enable == 1u) && (out.faults == 0u) && (out.ramp_ref > 0.0f));
    in.vout = 15.0f;
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK((out.pwm_enable == 0u) && (out.faults == DPC_FAULT_OVERVOLTAGE));
    DPC_CHECK(dpc_buck_clear_f32(&buck) == DPC_ERR_STATE);
    in.vout = 0.0f;
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK(out.pwm_enable == 0u);
    in.enable = 0u;
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK(dpc_buck_clear_f32(&buck) == DPC_OK);
    in.enable = 1u;
    in.vin    = 5.0f;
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK((out.pwm_enable == 0u) && (out.faults == DPC_FAULT_BUS));
    return 0u;
}

static uint32_t dpc_test_buck_rejections(void)
{
    static dpc_buck_f32_t     buck;
    static dpc_buck_cfg_f32_t cfg;
    dpc_buck_out_f32_t        out;
    cfg = dpc_test_buck_config;
    DPC_CHECK(dpc_buck_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_CHECK(dpc_buck_init_f32(&buck, NULL) == DPC_ERR_PARAM);
    cfg.mode = 2u;
    DPC_CHECK(dpc_buck_init_f32(&buck, &cfg) == DPC_ERR_PARAM);
    cfg.mode            = DPC_BUCK_VOLTAGE_MODE;
    cfg.voltage.out_max = 1.1f;
    DPC_CHECK(dpc_buck_init_f32(&buck, &cfg) == DPC_ERR_RANGE);
    cfg      = dpc_test_buck_config;
    cfg.mode = DPC_BUCK_CURRENT_MODE;
    cfg.inner.ts *= 2.0f;
    DPC_CHECK(dpc_buck_init_f32(&buck, &cfg) == DPC_ERR_RANGE);
    cfg.inner.ts = cfg.ts;
    cfg.slew     = 0.0f;
    DPC_CHECK(dpc_buck_init_f32(&buck, &cfg) == DPC_ERR_RANGE);
    cfg.slew = dpc_test_buck_config.slew;
    DPC_CHECK(dpc_buck_init_f32(&buck, &cfg) == DPC_OK);
    dpc_buck_fast_step_f32(NULL, NULL, &out);
    DPC_CHECK((out.faults == DPC_FAULT_INPUT) && (out.pwm_enable == 0u));
    dpc_buck_in_f32_t in = {24.0f, 0.0f, DPC_TEST_INF_F32, 12.0f, 1u, 1u};
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK((out.faults == DPC_FAULT_INPUT) && (out.pwm_enable == 0u));
    in.il     = 0.0f;
    in.enable = 0u;
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK(dpc_buck_clear_f32(&buck) == DPC_OK);
    in.enable = 1u;
    in.il     = -13.0f;
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK((out.faults == DPC_FAULT_OVERCURRENT) && (out.pwm_enable == 0u));
    in.enable = 0u;
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK(dpc_buck_clear_f32(&buck) == DPC_OK);
    in.enable    = 1u;
    in.il        = 0.0f;
    in.reference = -1.0f;
    dpc_buck_fast_step_f32(&buck, &in, &out);
    DPC_CHECK((out.faults == DPC_FAULT_INPUT) && (out.pwm_enable == 0u));
    return 0u;
}

uint32_t dpc_test_m1_app_limits(void)
{
    const uint32_t status[] = {
        dpc_test_motor_limits(),     dpc_test_foc_golden(),  dpc_test_foc_saturation(),
        dpc_test_motor_rejections(), dpc_test_buck_limits(), dpc_test_buck_rejections(),
    };
    for (uint32_t index = 0u; index < sizeof(status) / sizeof(status[0]); ++index)
    {
        if (status[index] != 0u)
        {
            return status[index];
        }
    }
    return 0u;
}

uint32_t dpc_test_m1_long_run(void)
{
    const dpc_biquad_cfg_f32_t cfg = {0.125f, 0.25f, 0.125f, -0.5f, 0.125f};
    dpc_lpf1_f32_t             lpf;
    dpc_biquad_f32_t           biquad;
    DPC_CHECK(dpc_lpf1_init_f32(&lpf, 1.0f, 3.0f) == DPC_OK);
    DPC_CHECK(dpc_biquad_init_f32(&biquad, &cfg) == DPC_OK);
    dpc_f32_t result = 0.0f;
    for (uint32_t pair = 0u; pair < 50000000u; ++pair)
    {
        result = dpc_biquad_run_f32(&biquad, dpc_lpf1_run_f32(&lpf, 0.25f));
        result += dpc_biquad_run_f32(&biquad, dpc_lpf1_run_f32(&lpf, -0.25f));
    }
    DPC_CHECK(dpc_close_f32(result, 0.0f, 1.0e-6f));
    DPC_CHECK(dpc_close_f32(lpf.out, -0.035714286f, 1.0e-6f));
    return 0u;
}
