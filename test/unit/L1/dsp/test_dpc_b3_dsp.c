/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b3_dsp.c
 *  @brief B3 DSP 黄金向量、f32/f64、非法输入和稳定性回归。
 */
#include "L0/core/dpc_finite.h"
#include "L1/dsp/dpc_lpf1_f32.h"
#include "L1/dsp/dpc_hpf1_f32.h"
#include "L1/dsp/dpc_biquad_f32.h"
#include "L1/dsp/dpc_mavg_f32.h"
#include "L1/dsp/dpc_integrator_f32.h"
#include "L1/dsp/dpc_transform_f32.h"
#include "L1/dsp/dpc_median_f32.h"
#include "L1/dsp/dpc_diff_f32.h"
#include "L1/dsp/dpc_goertzel_f32.h"
#include "L1/dsp/dpc_symcomp_f32.h"
#include "L1/dsp/dpc_fir_f32.h"
#include "L1/dsp/dpc_sdft_f32.h"
#include "L1/dsp/dpc_kalman1_f32.h"
#if DPC_CFG_ENABLE_F64
#include "L1/dsp/dpc_lpf1_f64.h"
#include "L1/dsp/dpc_hpf1_f64.h"
#include "L1/dsp/dpc_biquad_f64.h"
#include "L1/dsp/dpc_mavg_f64.h"
#include "L1/dsp/dpc_integrator_f64.h"
#include "L1/dsp/dpc_transform_f64.h"
#include "L1/dsp/dpc_median_f64.h"
#include "L1/dsp/dpc_diff_f64.h"
#include "L1/dsp/dpc_goertzel_f64.h"
#include "L1/dsp/dpc_symcomp_f64.h"
#include "L1/dsp/dpc_fir_f64.h"
#include "L1/dsp/dpc_sdft_f64.h"
#include "L1/dsp/dpc_kalman1_f64.h"
#endif
#include "dpc_b3_vectors.h"
#include "dpc_test_fp.h"
#include "dpc_test_nonfinite_f32.h"
#include "unity.h"
#include <float.h>
#include <stddef.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_lpf_hpf_diff_golden(void)
{
    dpc_lpf1_f32_t lp;
    dpc_hpf1_f32_t hp;
    dpc_diff_f32_t df;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_init_f32(&lp, 1.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_hpf1_init_f32(&hp, 1.0f, 1.0f, DPC_HPF1_BE));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diff_init_f32(&df, 0.25f, 0.25f));
    for (uint32_t i = 0u; i < 12u; ++i)
    {
        const dpc_f32_t input = dpc_b3_inputs_f32[i];
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dpc_b3_lpf_f32[i], dpc_lpf1_run_f32(&lp, input));
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dpc_b3_hpf_f32[i], dpc_hpf1_run_f32(&hp, input));
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dpc_b3_diff_f32[i], dpc_diff_run_f32(&df, input));
    }
    dpc_lpf1_reset_f32(&lp, 2.0f);
    dpc_hpf1_reset_f32(&hp, 2.0f);
    dpc_diff_reset_f32(&df, 2.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 2.0f, lp.out);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, hp.out);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, df.out);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_hpf1_run_f32(&hp, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_diff_run_f32(&df, 2.0f));
}

static void test_hpf_bias_and_reversal(void)
{
    dpc_hpf1_f32_t hp;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_hpf1_init_f32(&hp, 1.0f, 1.0f, DPC_HPF1_BE));
    dpc_hpf1_reset_f32(&hp, 8388608.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f, dpc_hpf1_run_f32(&hp, 8388609.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.25f, dpc_hpf1_run_f32(&hp, 8388609.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -0.375f, dpc_hpf1_run_f32(&hp, 8388608.0f));

    /* 此处直接计算 input - prev 会越界，但原递推式中间结果可表示。 */
    dpc_hpf1_reset_f32(&hp, 0.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f * FLT_MAX, dpc_hpf1_run_f32(&hp, FLT_MAX));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -0.5f * FLT_MAX, dpc_hpf1_run_f32(&hp, -0.5f * FLT_MAX));
    dpc_hpf1_reset_f32(&hp, 0.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -0.5f * FLT_MAX, dpc_hpf1_run_f32(&hp, -FLT_MAX));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f * FLT_MAX, dpc_hpf1_run_f32(&hp, 0.5f * FLT_MAX));
}

static void test_lpf_hpf_tustin(void)
{
    dpc_lpf1_tustin_f32_t lp;
    dpc_hpf1_f32_t hp;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_tustin_init_f32(&lp, 1.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.3333333f, dpc_lpf1_tustin_run_f32(&lp, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.7777778f, dpc_lpf1_tustin_run_f32(&lp, 1.0f));
    dpc_lpf1_tustin_reset_f32(&lp, 1.0f);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, dpc_lpf1_tustin_run_f32(&lp, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_hpf1_init_f32(&hp, 1.0f, 1.0f, DPC_HPF1_TUSTIN));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.6666667f, dpc_hpf1_run_f32(&hp, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.4444444f, dpc_hpf1_run_f32(&hp, 1.0f));
}

static void test_mavg_small_signal_after_large_sample(void)
{
    /* 二进制精确值；窗口填满并移出首个大样本后，均值必须恢复为小信号。 */
    const dpc_f32_t small = 1.0f / 64.0f;
    for (uint16_t window = 1u; window <= DPC_MAVG_MAX_TAPS; ++window)
    {
        dpc_mavg_f32_t avg;
        dpc_f32_t      out = 0.0f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_init_f32(&avg, window));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f32(&avg, 1.0e6f, &out));
        for (uint16_t i = 0u; i < window; ++i)
        {
            TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f32(&avg, small, &out));
        }
        TEST_ASSERT_FLOAT_WITHIN(0.0f, small, out);
    }
}

#if DPC_CFG_ENABLE_F64
static void test_mavg_double_cancellation(void)
{
    dpc_mavg_f64_t avg;
    dpc_f64_t      out = 0.0;
    const dpc_f64_t small = 1.0 / 68719476736.0;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_init_f64(&avg, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f64(&avg, -1.0e6, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f64(&avg, small, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f64(&avg, 1.0e6, &out));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-26, small / 3.0, out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_rebase_f64(&avg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f64(&avg, -1.0e6, &out));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-26, small / 3.0, out);
}
#endif

static void test_running_mavg_median_fir_integrator(void)
{
    dpc_mavg_f32_t avg;
    dpc_median_f32_t med;
    dpc_fir_f32_t fir;
    dpc_integrator_f32_t integ;
    const dpc_f32_t taps[3] = {0.25f, 0.5f, 0.25f};
    dpc_f32_t mean = 0.0f;
    dpc_f32_t median = 0.0f;
    dpc_f32_t response = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_init_f32(&avg, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_init_f32(&med, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fir_init_f32(&fir, taps, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_integrator_init_f32(&integ, 0.25f, -10.0f, 10.0f,
                                                           DPC_INTEGRATOR_EULER, DPC_INTEGRATOR_SAT));
    for (uint32_t i = 0u; i < 12u; ++i)
    {
        const dpc_f32_t x = dpc_b3_inputs_f32[i];
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f32(&avg, x, &mean));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_run_f32(&med, x, &median));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fir_run_f32(&fir, x, &response));
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dpc_b3_mavg_f32[i], mean);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dpc_b3_median_f32[i], median);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dpc_b3_fir_f32[i], response);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dpc_b3_integrator_f32[i],
                                 dpc_integrator_run_f32(&integ, x));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_rebase_f32(&avg));
    TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, mean, avg.sum / (dpc_f32_t)avg.filled);
    dpc_fir_reset_f32(&fir);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fir_run_f32(&fir, 1.0f, &response));
    TEST_ASSERT_FLOAT_WITHIN(2.0e-6f, 0.25f, response);
}

static void test_integrator_modes(void)
{
    dpc_integrator_f32_t integ;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_integrator_init_f32(&integ, 0.25f, -1.0f, 1.0f,
                                                           DPC_INTEGRATOR_TUSTIN, DPC_INTEGRATOR_SAT));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.125f, dpc_integrator_run_f32(&integ, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.375f, dpc_integrator_run_f32(&integ, 1.0f));
    for (uint16_t i = 0u; i < 8u; ++i)
    {
        (void)dpc_integrator_run_f32(&integ, 1.0f);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, integ.state);
    dpc_integrator_reset_f32(&integ, 0.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, integ.state);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_integrator_init_f32(&integ, 0.25f, 0.0f, 1.0f,
                                                           DPC_INTEGRATOR_EULER, DPC_INTEGRATOR_WRAP));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.75f, dpc_integrator_run_f32(&integ, -1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_integrator_run_f32(&integ, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.25f, dpc_integrator_run_f32(&integ, 1.0f));
}

static void test_biquad_df1_df2t_golden(void)
{
    const dpc_biquad_cfg_f32_t cfg = {0.25f, 0.5f, 0.25f, -0.5f, 0.25f};
    dpc_biquad_f32_t df2t;
    dpc_biquad_df1_f32_t df1;
    dpc_biquad_cascade_f32_t cascade;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_biquad_init_f32(&df2t, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_biquad_df1_init_f32(&df1, &cfg));
    for (uint32_t i = 0u; i < 12u; ++i)
    {
        const dpc_f32_t x = dpc_b3_inputs_f32[i];
        TEST_ASSERT_FLOAT_WITHIN(3.0e-5f, dpc_b3_biquad_f32[i], dpc_biquad_run_f32(&df2t, x));
        TEST_ASSERT_FLOAT_WITHIN(3.0e-5f, dpc_b3_biquad_f32[i], dpc_biquad_df1_run_f32(&df1, x));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_biquad_set_cfg_f32(&df2t, &cfg));
    TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, 0.25f, dpc_biquad_run_f32(&df2t, 1.0f));
    const dpc_biquad_cfg_f32_t identity[2] = {{1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
                                               {1.0f, 0.0f, 0.0f, 0.0f, 0.0f}};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_biquad_cascade_init_f32(&cascade, identity, 2u));
    TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, 3.0f, dpc_biquad_cascade_run_f32(&cascade, 3.0f));
}

static void test_biquad_lowpass_design(void)
{
    dpc_biquad_cfg_f32_t coeff = {0};
    dpc_biquad_f32_t filter;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_biquad_design_lowpass_f32(&coeff, 20.0f, 0.001f, 0.707f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_biquad_init_f32(&filter, &coeff));
    dpc_f32_t value = 0.0f;
    for (uint32_t i = 0u; i < 200u; ++i)
    {
        value = dpc_biquad_run_f32(&filter, 1.0f);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.002f, 1.0f, value);
}

static void test_frequency_dft_golden(void)
{
    dpc_goertzel_f32_t go;
    dpc_sdft_f32_t sdft;
    dpc_f32_t real = 0.0f;
    dpc_f32_t imag = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_init_f32(&go, 8u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_init_f32(&sdft, 8u, 1u));
    for (uint32_t i = 0u; i < 8u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_push_f32(&go, dpc_b3_dft_inputs_f32[i]));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_push_f32(&sdft, dpc_b3_dft_inputs_f32[i]));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_result_f32(&go, &real, &imag));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, DPC_B3_DFT_REAL_F32, real);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, DPC_B3_DFT_IMAG_F32, imag);
    TEST_ASSERT_FLOAT_WITHIN(0.00015f, DPC_B3_DFT_REAL_F32, sdft.real);
    TEST_ASSERT_FLOAT_WITHIN(0.00015f, DPC_B3_DFT_IMAG_F32, sdft.imag);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_rebase_f32(&sdft));
    TEST_ASSERT_FLOAT_WITHIN(0.00015f, DPC_B3_DFT_REAL_F32, sdft.real);
    TEST_ASSERT_FLOAT_WITHIN(0.00015f, DPC_B3_DFT_IMAG_F32, sdft.imag);
    dpc_goertzel_reset_f32(&go);
    TEST_ASSERT_EQUAL_UINT16(0u, go.count);
}

static void test_symcomp_balanced(void)
{
    const dpc_symcomp_complex_f32_t a = {1.0f, 0.0f};
    const dpc_symcomp_complex_f32_t b = {-0.5f, -0.8660254f};
    const dpc_symcomp_complex_f32_t c = {-0.5f, 0.8660254f};
    dpc_symcomp_f32_t out;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_symcomp_run_f32(&a, &b, &c, &out));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 1.0f, out.positive.re);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.0f, out.positive.im);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.0f, out.negative.re);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.0f, out.zero.re);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_symcomp_run_f32(&a, &a, &a, &out));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 1.0f, out.zero.re);
}

static void test_two_phase_transform(void)
{
    dpc_ab_f32_t ab;
    dpc_f32_t a = 0.0f;
    dpc_f32_t b = 0.0f;
    const dpc_sincos_f32_t sc = {1.0f, 0.0f};
    dpc_clarke_2phase_f32(1.0f, -0.5f, &ab);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 1.0f, ab.alpha);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.0f, ab.beta);
    dpc_clarke_inv_2phase_f32(&ab, &a, &b);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 1.0f, a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, -0.5f, b);
    dpc_rotate_f32(&ab, &sc, &ab);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.0f, ab.alpha);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 1.0f, ab.beta);
}

static void test_kalman_golden(void)
{
    dpc_kalman1_f32_t kalman;
    const dpc_f32_t samples[4] = {2.0f, 2.0f, 2.0f, -1.0f};
    dpc_f32_t output = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, 0.1f, 1.0f));
    for (uint32_t i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_kalman1_run_f32(&kalman, samples[i], &output));
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dpc_b3_kalman_f32[i], output);
    }
    TEST_ASSERT_TRUE(kalman.variance >= 0.0f);
}
static void test_lowpass_and_highpass_invalid(void)
{
    dpc_lpf1_f32_t lp;
    dpc_lpf1_tustin_f32_t tustin;
    dpc_hpf1_f32_t hp;
    dpc_diff_f32_t diff;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_lpf1_tustin_init_f32(NULL, 1.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_lpf1_tustin_init_f32(&tustin, DPC_TEST_NAN_F32, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_lpf1_tustin_init_f32(&tustin, 0.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, tustin.alpha);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_tustin_init_f32(&tustin, 0.1f, 1.0f));
    TEST_ASSERT_TRUE(tustin.alpha > 0.0f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_tustin_init_f32(&tustin, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_init_f32(&lp, 1.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_hpf1_init_f32(NULL, 1.0f, 1.0f, DPC_HPF1_BE));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_hpf1_init_f32(&hp, DPC_TEST_NAN_F32, 1.0f, DPC_HPF1_BE));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_hpf1_init_f32(&hp, 0.0f, 1.0f, DPC_HPF1_BE));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_hpf1_init_f32(&hp, 1.0f, 1.0f, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_hpf1_init_f32(&hp, 0.1f, 1.0f, DPC_HPF1_BE));
    TEST_ASSERT_TRUE(hp.alpha > 0.0f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_hpf1_init_f32(&hp, 1.0f, 0.1f, DPC_HPF1_BE));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_diff_init_f32(NULL, 1.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_diff_init_f32(&diff, DPC_TEST_NAN_F32, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_diff_init_f32(&diff, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diff_init_f32(&diff, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diff_init_f32(&diff, 1.0f, 0.1f));
}

static void test_windowed_filters_invalid(void)
{
    dpc_mavg_f32_t avg;
    dpc_median_f32_t med;
    dpc_fir_f32_t fir;
    dpc_f32_t out = 9.0f;
    const dpc_f32_t taps[3] = {0.25f, 0.5f, 0.25f};
    const dpc_f32_t bad_taps[2] = {1.0f, DPC_TEST_NAN_F32};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mavg_init_f32(NULL, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mavg_init_f32(&avg, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mavg_init_f32(&avg, 65u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mavg_run_f32(NULL, 1.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mavg_run_f32(&avg, 1.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mavg_run_f32(&avg, 1.0f, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mavg_rebase_f32(&avg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mavg_rebase_f32(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_init_f32(&avg, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mavg_run_f32(&avg, DPC_TEST_NAN_F32, &out));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, out);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mavg_run_f32(&avg, 1000001.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f32(&avg, 1.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_rebase_f32(&avg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_median_init_f32(NULL, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_median_init_f32(&med, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_median_run_f32(&med, 1.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_median_run_f32(&med, 1.0f, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_init_f32(&med, 5u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_median_run_f32(&med, DPC_TEST_NAN_F32, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_run_f32(&med, 5.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_run_f32(&med, 1.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_run_f32(&med, 4.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_run_f32(&med, 2.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_run_f32(&med, 3.0f, &out));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 3.0f, out);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fir_init_f32(NULL, taps, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fir_init_f32(&fir, NULL, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fir_init_f32(&fir, taps, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fir_init_f32(&fir, taps, 33u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fir_init_f32(&fir, bad_taps, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fir_run_f32(&fir, 1.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fir_run_f32(NULL, 1.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fir_run_f32(&fir, 1.0f, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fir_init_f32(&fir, taps, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fir_run_f32(&fir, DPC_TEST_NAN_F32, &out));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, out);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fir_run_f32(&fir, 1000001.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fir_run_f32(&fir, -1.0f, &out));
}

static void test_integrator_biquad_invalid(void)
{
    dpc_integrator_f32_t integrator;
    dpc_biquad_f32_t filter;
    dpc_biquad_df1_f32_t df1;
    dpc_biquad_cascade_f32_t cascade;
    dpc_biquad_cfg_f32_t designed;
    const dpc_biquad_cfg_f32_t identity = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    const dpc_biquad_cfg_f32_t bad = {1.0f, 0.0f, 0.0f, 2.0f, 1.0f};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_integrator_init_f32(NULL, 1.0f, -1.0f, 1.0f,
                                                                    DPC_INTEGRATOR_EULER,
                                                                    DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_integrator_init_f32(&integrator, DPC_TEST_NAN_F32,
                                                                    -1.0f, 1.0f,
                                                                    DPC_INTEGRATOR_EULER,
                                                                    DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_integrator_init_f32(&integrator, 0.0f,
                                                                    -1.0f, 1.0f,
                                                                    DPC_INTEGRATOR_EULER,
                                                                    DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_integrator_init_f32(&integrator, 1.0f,
                                                                    1.0f, 1.0f,
                                                                    DPC_INTEGRATOR_EULER,
                                                                    DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_integrator_init_f32(&integrator, 1.0f,
                                                                    -1.0f, 1.0f,
                                                                    3u, DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_integrator_init_f32(&integrator, 1.0f,
                                                                    -1.0f, 1.0f,
                                                                    DPC_INTEGRATOR_EULER, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_integrator_init_f32(&integrator, 0.5f,
                                                           1.0f, 2.0f,
                                                           DPC_INTEGRATOR_EULER,
                                                           DPC_INTEGRATOR_SAT));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, integrator.state);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_integrator_init_f32(&integrator, 0.5f,
                                                           -2.0f, -1.0f,
                                                           DPC_INTEGRATOR_EULER,
                                                           DPC_INTEGRATOR_SAT));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -1.0f, integrator.state);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_biquad_df1_init_f32(NULL, &identity));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_biquad_df1_init_f32(&df1, &bad));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_biquad_set_cfg_f32(NULL, &identity));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_biquad_set_cfg_f32(&filter, &bad));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_biquad_cascade_init_f32(NULL, &identity, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_biquad_cascade_init_f32(&cascade, NULL, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_biquad_cascade_init_f32(&cascade, &identity, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_biquad_cascade_init_f32(&cascade, &identity, 5u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_biquad_cascade_init_f32(&cascade, &bad, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_biquad_design_lowpass_f32(NULL, 1.0f, 0.01f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_biquad_design_lowpass_f32(&designed, DPC_TEST_NAN_F32, 0.01f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&designed, 0.0f, 0.01f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&designed, 50.0f, 0.01f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&designed, 1.0f, 0.01f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,
                          dpc_biquad_design_lowpass_f32(&designed, 20.0f, 0.001f, 0.707f));
}

static void test_dft_and_estimator_invalid(void)
{
    dpc_goertzel_f32_t go;
    dpc_sdft_f32_t sdft;
    dpc_kalman1_f32_t kalman;
    dpc_symcomp_f32_t components;
    const dpc_symcomp_complex_f32_t signal = {1.0f, 0.0f};
    const dpc_symcomp_complex_f32_t invalid = {DPC_TEST_NAN_F32, 0.0f};
    dpc_f32_t real = 8.0f;
    dpc_f32_t imag = 8.0f;
    dpc_f32_t output = 8.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_goertzel_init_f32(NULL, 8u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_goertzel_init_f32(&go, 3u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_goertzel_init_f32(&go, 8u, 5u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_goertzel_push_f32(&go, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_goertzel_result_f32(&go, NULL, &imag));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_goertzel_result_f32(&go, &real, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_goertzel_result_f32(&go, &real, &imag));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, real);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_init_f32(&go, 4u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_goertzel_push_f32(&go, DPC_TEST_NAN_F32));
    for (uint16_t i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_push_f32(&go, 1.0f));
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_goertzel_push_f32(&go, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sdft_init_f32(NULL, 8u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sdft_init_f32(&sdft, 3u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sdft_init_f32(&sdft, 8u, 5u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sdft_push_f32(&sdft, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sdft_rebase_f32(&sdft));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sdft_rebase_f32(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_init_f32(&sdft, 8u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sdft_push_f32(&sdft, DPC_TEST_NAN_F32));
    for (uint16_t i = 0u; i < 16u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_push_f32(&sdft, 1.0f));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_rebase_f32(&sdft));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_symcomp_run_f32(NULL, &signal, &signal, &components));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_symcomp_run_f32(&invalid, &signal, &signal, &components));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_symcomp_run_f32(&signal, &signal, &signal, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_kalman1_init_f32(NULL, 0.0f, 1.0f, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_kalman1_init_f32(&kalman, DPC_TEST_NAN_F32, 1.0f, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, 0.1f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_kalman1_run_f32(&kalman, 1.0f, &output));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_kalman1_run_f32(NULL, 1.0f, &output));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_kalman1_run_f32(&kalman, 1.0f, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_run_f32(&kalman, DPC_TEST_NAN_F32, &output));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, output);
}


static void test_additional_init_and_boundary_paths(void)
{
    dpc_biquad_cfg_f32_t coeff;
    dpc_lpf1_tustin_f32_t tustin;
    dpc_hpf1_f32_t hpf;
    dpc_diff_f32_t diff;
    dpc_integrator_f32_t integrator;
    dpc_kalman1_f32_t kalman;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_biquad_design_lowpass_f32(&coeff, 10.0f, DPC_TEST_NAN_F32, 0.7f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_biquad_design_lowpass_f32(&coeff, 10.0f, 0.001f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&coeff, -1.0f, 0.001f, 0.7f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&coeff, 10.0f, 0.0f, 0.7f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&coeff, 10.0f, 101.0f, 0.7f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&coeff, 10.0f, 0.001f, 11.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&coeff, 1000001.0f, 0.00001f, 0.7f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&coeff, 10.0f, 0.1f, 0.7f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_biquad_design_lowpass_f32(&coeff, 0.000001f, 0.001f, 0.7f));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_lpf1_tustin_init_f32(&tustin, 1.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_lpf1_tustin_init_f32(&tustin, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_hpf1_init_f32(&hpf, 1.0f, DPC_TEST_NAN_F32, DPC_HPF1_BE));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_hpf1_init_f32(&hpf, 1.0f, 0.0f, DPC_HPF1_BE));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_diff_init_f32(&diff, 1.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_diff_init_f32(&diff, 0.1f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_diff_init_f32(&diff, 1001.0f, 0.01f));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_integrator_init_f32(&integrator, 1.0f,
                           DPC_TEST_NAN_F32, 1.0f, DPC_INTEGRATOR_EULER, DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_integrator_init_f32(&integrator, 1.0f,
                           -1.0f, DPC_TEST_NAN_F32, DPC_INTEGRATOR_EULER, DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_integrator_init_f32(&integrator, 1.0f,
                           -1000001.0f, 1.0f, DPC_INTEGRATOR_EULER, DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_integrator_init_f32(&integrator, 1.0f,
                           -1.0f, 1000001.0f, DPC_INTEGRATOR_EULER, DPC_INTEGRATOR_SAT));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_integrator_init_f32(&integrator, 1.0f,
                           2.0f, 1.0f, DPC_INTEGRATOR_EULER, DPC_INTEGRATOR_SAT));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_kalman1_init_f32(&kalman, 0.0f, DPC_TEST_NAN_F32, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, DPC_TEST_NAN_F32, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, 0.1f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_init_f32(&kalman, -1000001.0f, 1.0f, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_init_f32(&kalman, 1000001.0f, 1.0f, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_init_f32(&kalman, 0.0f, -1.0f, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_init_f32(&kalman, 0.0f, 100000016.0f, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, -0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, 100000016.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, 0.1f, 100000016.0f));
}

static void test_additional_window_and_measurement_paths(void)
{
    dpc_goertzel_f32_t go;
    dpc_sdft_f32_t sdft;
    dpc_mavg_f32_t avg;
    dpc_median_f32_t median;
    dpc_fir_f32_t fir;
    dpc_symcomp_f32_t components;
    dpc_kalman1_f32_t kalman;
    dpc_f32_t result = 9.0f;
    dpc_f32_t imag = 9.0f;
    const dpc_f32_t good_taps[2] = {0.5f, 0.5f};
    const dpc_f32_t large_taps[2] = {1.0f, 1000001.0f};
    const dpc_f32_t small_taps[2] = {-1000001.0f, 1.0f};
    const dpc_symcomp_complex_f32_t ok = {1.0f, 0.0f};
    const dpc_symcomp_complex_f32_t too_large = {1000001.0f, 0.0f};
    const dpc_symcomp_complex_f32_t invalid_im = {1.0f, DPC_TEST_NAN_F32};

    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_goertzel_init_f32(&go, 257u, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_init_f32(&go, 4u, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_goertzel_push_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_goertzel_push_f32(&go, 1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_goertzel_push_f32(&go, -1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_goertzel_result_f32(&go, &result, &imag));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_goertzel_result_f32(NULL, &result, &imag));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sdft_init_f32(&sdft, 65u, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_init_f32(&sdft, 4u, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sdft_push_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sdft_push_f32(&sdft, 1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sdft_push_f32(&sdft, -1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_rebase_f32(&sdft));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, sdft.real);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_push_f32(&sdft, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_rebase_f32(&sdft));

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_init_f32(&avg, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mavg_run_f32(&avg, -1000001.0f, &result));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f32(&avg, 1.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, result);
    avg.window = 65u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mavg_run_f32(&avg, 1.0f, &result));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mavg_rebase_f32(&avg));

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_init_f32(&median, 5u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_median_run_f32(NULL, 1.0f, &result));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_median_run_f32(&median, DPC_TEST_NAN_F32, &result));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_median_run_f32(&median, 1.0f, &result));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fir_init_f32(&fir, large_taps, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fir_init_f32(&fir, small_taps, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fir_init_f32(&fir, good_taps, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fir_run_f32(&fir, -1000001.0f, &result));
    fir.count = 33u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fir_run_f32(&fir, 1.0f, &result));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_symcomp_run_f32(&ok, NULL, &ok, &components));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_symcomp_run_f32(&ok, &ok, NULL, &components));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_symcomp_run_f32(&too_large, &ok, &ok, &components));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_symcomp_run_f32(&ok, &invalid_im, &ok, &components));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_symcomp_run_f32(&ok, &ok, &invalid_im, &components));

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_kalman1_init_f32(&kalman, 0.0f, 1.0f, 0.1f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_run_f32(&kalman, -1000001.0f, &result));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_kalman1_run_f32(&kalman, 1000001.0f, &result));
}
#if DPC_CFG_ENABLE_F64
static void test_b3_double_precision(void)
{
    dpc_lpf1_f64_t lp;
    dpc_hpf1_f64_t hp;
    dpc_fir_f64_t fir;
    dpc_mavg_f64_t avg;
    dpc_goertzel_f64_t go;
    dpc_sdft_f64_t sdft;
    dpc_kalman1_f64_t kalman;
    const dpc_f64_t taps[3] = {0.25, 0.5, 0.25};
    dpc_f64_t output = 0.0;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_init_f64(&lp, 1.0, 1.0));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_hpf1_init_f64(&hp, 1.0, 1.0, DPC_HPF1_BE));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fir_init_f64(&fir, taps, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_init_f64(&avg, 3u));
    for (uint32_t i = 0u; i < 12u; ++i)
    {
        const dpc_f64_t x = dpc_b3_inputs_f64[i];
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, dpc_b3_lpf_f64[i], dpc_lpf1_run_f64(&lp, x));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, dpc_b3_hpf_f64[i], dpc_hpf1_run_f64(&hp, x));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fir_run_f64(&fir, x, &output));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, dpc_b3_fir_f64[i], output);
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mavg_run_f64(&avg, x, &output));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, dpc_b3_mavg_f64[i], output);
    }
    dpc_hpf1_reset_f64(&hp, 0.0);
    TEST_ASSERT_DOUBLE_WITHIN(0.0, 0.5 * DBL_MAX, dpc_hpf1_run_f64(&hp, DBL_MAX));
    TEST_ASSERT_DOUBLE_WITHIN(0.0, -0.5 * DBL_MAX, dpc_hpf1_run_f64(&hp, -0.5 * DBL_MAX));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_init_f64(&go, 8u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_init_f64(&sdft, 8u, 1u));
    for (uint32_t i = 0u; i < 8u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_push_f64(&go, dpc_b3_dft_inputs_f64[i]));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_push_f64(&sdft, dpc_b3_dft_inputs_f64[i]));
    }
    dpc_f64_t imag = 0.0;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_result_f64(&go, &output, &imag));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, DPC_B3_DFT_REAL_F64, output);
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, DPC_B3_DFT_IMAG_F64, imag);
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, DPC_B3_DFT_REAL_F64, sdft.real);
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, DPC_B3_DFT_IMAG_F64, sdft.imag);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_kalman1_init_f64(&kalman, 0.0, 1.0, 0.1, 1.0));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_kalman1_run_f64(&kalman, 2.0, &output));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, dpc_b3_kalman_f64[0], output);
}
#endif

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_lpf_hpf_diff_golden);
    RUN_TEST(test_lpf_hpf_tustin);
    RUN_TEST(test_hpf_bias_and_reversal);
    RUN_TEST(test_running_mavg_median_fir_integrator);
    RUN_TEST(test_mavg_small_signal_after_large_sample);
    RUN_TEST(test_integrator_modes);
    RUN_TEST(test_biquad_df1_df2t_golden);
    RUN_TEST(test_biquad_lowpass_design);
    RUN_TEST(test_frequency_dft_golden);
    RUN_TEST(test_symcomp_balanced);
    RUN_TEST(test_two_phase_transform);
    RUN_TEST(test_kalman_golden);
    RUN_TEST(test_lowpass_and_highpass_invalid);
    RUN_TEST(test_windowed_filters_invalid);
    RUN_TEST(test_integrator_biquad_invalid);
    RUN_TEST(test_dft_and_estimator_invalid);
    RUN_TEST(test_additional_init_and_boundary_paths);
    RUN_TEST(test_additional_window_and_measurement_paths);
#if DPC_CFG_ENABLE_F64
    RUN_TEST(test_b3_double_precision);
    RUN_TEST(test_mavg_double_cancellation);
#endif
    return UNITY_END();
}
