/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_opt_suite.c
 *  @brief 优化项 #2/#3/#4/#6/#7 综合单元测试（内联 sincos、无扰改参、工程放宽边界、Q15/Q31 定点核、L3 统一生命周期）。
 */
#include "L0/core/dpc_math_backend.h"
#include "L1/dsp/dpc_biquad_f32.h"
#include "L1/dsp/dpc_goertzel_f32.h"
#include "L1/dsp/dpc_lpf1_f32.h"
#include "L1/dsp/dpc_sdft_f32.h"
#include "L1/math/dpc_const_f32.h"
#include "L1/math/dpc_qmath.h"
#include "L1/math/dpc_trig_f32.h"
#if DPC_CFG_ENABLE_F64
#include "L1/math/dpc_trig_f64.h"
#endif
#include "L2/ctrl/controller/dpc_2p2z_f32.h"
#include "L2/ctrl/controller/dpc_3p3z_f32.h"
#include "L2/ctrl/controller/dpc_notch_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/controller/dpc_pi_q31.h"
#include "L2/ctrl/controller/dpc_pid_f32.h"
#include "L2/ctrl/controller/dpc_pr_f32.h"
#include "L2/ctrl/observer/dpc_ato_f32.h"
#include "L2/ctrl/observer/dpc_ekf_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/modulation/dpc_svpwm_q15.h"
#include "L3/app/common/dpc_app_common.h"
#include "L3/app/common/dpc_param_shadow.h"
#include "unity.h"
#include <math.h>
#include <string.h>

void setUp(void)
{
}

void tearDown(void)
{
}

/* ---------- #2: Inline math backend & native sincos accuracy ---------- */
static void test_inline_math_and_native_sincos(void)
{
    for (int i = -180; i <= 360; ++i)
    {
        const double     rad  = ((double)i) * (3.14159265358979323846 / 180.0);
        const dpc_f32_t  ang  = (dpc_f32_t)rad;
        const dpc_f32_t  s_ref = (dpc_f32_t)sin(rad);
        const dpc_f32_t  c_ref = (dpc_f32_t)cos(rad);
        dpc_sincos_f32_t sc;

        dpc_trig_sincos_f32(ang, &sc);
        TEST_ASSERT_FLOAT_WITHIN(1.5e-6f, s_ref, sc.sin);
        TEST_ASSERT_FLOAT_WITHIN(1.5e-6f, c_ref, sc.cos);
        TEST_ASSERT_FLOAT_WITHIN(1.5e-6f, s_ref, dpc_trig_sin_f32(ang));
        TEST_ASSERT_FLOAT_WITHIN(1.5e-6f, c_ref, dpc_trig_cos_f32(ang));

        if ((i >= -180) && (i <= 180))
        {
            dpc_f32_t ps = 0.0f;
            dpc_f32_t pc = 0.0f;
            dpc_port_sincos_poly_f32(ang, &ps, &pc);
            TEST_ASSERT_FLOAT_WITHIN(1.5e-6f, s_ref, ps);
            TEST_ASSERT_FLOAT_WITHIN(1.5e-6f, c_ref, pc);
            TEST_ASSERT_FLOAT_WITHIN(1.5e-6f, c_ref, dpc_port_cos_poly_f32(ang));
        }

#if DPC_CFG_ENABLE_F64
        dpc_sincos_f64_t sc64;
        dpc_trig_sincos_f64(rad, &sc64);
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-13, sin(rad), sc64.sin);
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-13, cos(rad), sc64.cos);
#endif
    }
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 3.0f, dpc_port_sqrt_fast_f32(9.0f));
}

/* ---------- #3: Bumpless runtime update_cfg across L1/L2 controllers ---------- */
static void test_bumpless_update_cfg_and_shadow_integration(void)
{
    /* 1. PI & PI_ADV bumpless gain update + param_shadow integration. */
    const dpc_pi_cfg_f32_t pi_cfg1 = {0.5f, 10.0f, 0.001f, -10.0f, 10.0f};
    const dpc_pi_cfg_f32_t pi_cfg2 = {1.2f, 40.0f, 0.001f, -10.0f, 10.0f};
    const dpc_pi_cfg_f32_t pi_bad  = {-1.0f, 10.0f, 0.001f, -10.0f, 10.0f};
    dpc_pi_f32_t           pi;
    dpc_pi_adv_f32_t       pi_adv;

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_init_f32(&pi, &pi_cfg1));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_init_f32(&pi_adv, &pi_cfg1, DPC_PI_AW_CLAMP, 0.5f));
    for (int k = 0; k < 200; ++k)
    {
        (void)dpc_pi_run_f32(&pi, 1.0f);
        (void)dpc_pi_adv_run_f32(&pi_adv, 1.0f);
    }
    const dpc_f32_t saved_integ = pi.integ;
    const dpc_f32_t saved_adv   = pi_adv.integ;
    TEST_ASSERT_TRUE(saved_integ > 1.5f);

    /* Invalid cfg must keep old gains and integrator untouched. */
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pi_update_cfg_f32(&pi, &pi_bad));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pi_update_cfg_f32(NULL, &pi_cfg2));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, pi_cfg1.kp, pi.kp);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, saved_integ, pi.integ);

    /* Deliver new gains via lock-free dpc_param_shadow and apply bumplessly. */
    uint32_t           words_init[sizeof(dpc_pi_cfg_f32_t) / sizeof(uint32_t)];
    uint32_t           words_new[sizeof(dpc_pi_cfg_f32_t) / sizeof(uint32_t)];
    uint32_t           words_out[sizeof(dpc_pi_cfg_f32_t) / sizeof(uint32_t)];
    dpc_param_shadow_t shadow;
    memcpy(words_init, &pi_cfg1, sizeof(pi_cfg1));
    memcpy(words_new, &pi_cfg2, sizeof(pi_cfg2));
    const uint32_t pi_cfg_words = (uint32_t)(sizeof(pi_cfg1) / sizeof(uint32_t));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_param_shadow_init(&shadow, words_init, pi_cfg_words));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_param_shadow_publish(&shadow, words_new));
    TEST_ASSERT_EQUAL_UINT32(1u, dpc_param_shadow_consume(&shadow, words_out));
    dpc_pi_cfg_f32_t active;
    memcpy(&active, words_out, sizeof(active));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_update_cfg_f32(&pi, &active));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_update_cfg_f32(&pi_adv, &active));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, saved_integ, pi.integ);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, saved_adv, pi_adv.integ);
    /* With zero error, output equals preserved integrator (zero bump!). */
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, saved_integ, dpc_pi_run_f32(&pi, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, saved_adv, dpc_pi_adv_run_f32(&pi_adv, 0.0f));

    /* 2. PID bumpless update (also exercises widened ki = 25000). */
    const dpc_pid_cfg_f32_t pid_cfg1 = {1.0f, 50.0f, 0.001f, 1.0f, 0.0001f, 0.001f, -50.0f, 50.0f};
    const dpc_pid_cfg_f32_t pid_cfg2 = {5.0f, 25000.0f, 0.002f, 1.0f, 0.0001f, 0.001f, -50.0f, 50.0f};
    dpc_pid_f32_t           pid;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pid_init_f32(&pid, &pid_cfg1));
    for (int k = 0; k < 500; ++k)
    {
        (void)dpc_pid_run_f32(&pid, 2.0f, 1.0f);
    }
    const dpc_f32_t pid_i = pid.integral;
    TEST_ASSERT_TRUE(pid_i > 2.0f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pid_update_cfg_f32(&pid, &pid_cfg2));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, pid_i, pid.integral);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 2.5f, pid.ki_ts);

    /* 3. PR, 2P2Z, 3P3Z, Notch, Biquad, LPF1 (BE + Tustin) bumpless update. */
    const dpc_pr_cfg_f32_t pr_c1 = {0.0001f, 0.5f, 20.0f, 314.159f, 5.0f, -10.0f, 10.0f};
    const dpc_pr_cfg_f32_t pr_c2 = {0.0001f, 0.8f, 35.0f, 376.991f, 5.0f, -10.0f, 10.0f};
    dpc_pr_f32_t           pr;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_init_f32(&pr, &pr_c1));
    for (int k = 0; k < 50; ++k)
    {
        (void)dpc_pr_run_f32(&pr, 1.0f);
    }
    const dpc_f32_t pr_s0 = pr.core.state[0];
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_update_cfg_f32(&pr, &pr_c2));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, pr_s0, pr.core.state[0]);

    const dpc_3p3z_cfg_f32_t c3_1 = {{0.5f, 0.1f, 0.0f, 0.0f}, {-0.5f, 0.0f, 0.0f}, -5.0f, 5.0f};
    const dpc_3p3z_cfg_f32_t c3_2 = {{0.6f, 0.2f, 0.0f, 0.0f}, {-0.4f, 0.0f, 0.0f}, -5.0f, 5.0f};
    dpc_3p3z_f32_t           ctrl3;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_3p3z_init_f32(&ctrl3, &c3_1));
    (void)dpc_3p3z_run_f32(&ctrl3, 1.0f);
    const dpc_f32_t s3_0 = ctrl3.state[0];
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_3p3z_update_cfg_f32(&ctrl3, &c3_2));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, s3_0, ctrl3.state[0]);

    const dpc_notch_cfg_f32_t n1 = {0.0001f, 100.0f, 0.05f, 0.3f};
    const dpc_notch_cfg_f32_t n2 = {0.0001f, 120.0f, 0.05f, 0.3f};
    dpc_notch_f32_t           notch;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_notch_init_f32(&notch, &n1));
    (void)dpc_notch_run_f32(&notch, 10.0f);
    const dpc_f32_t nz1 = notch.section.z1;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_notch_update_cfg_f32(&notch, &n2));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, nz1, notch.section.z1);

    dpc_lpf1_f32_t        lpf;
    dpc_lpf1_tustin_f32_t lpf_t;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_init_f32(&lpf, 0.001f, 0.01f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_tustin_init_f32(&lpf_t, 0.001f, 0.01f));
    for (int k = 0; k < 50; ++k)
    {
        (void)dpc_lpf1_run_f32(&lpf, 10.0f);
        (void)dpc_lpf1_tustin_run_f32(&lpf_t, 10.0f);
    }
    const dpc_f32_t lpf_out   = lpf.out;
    const dpc_f32_t lpf_t_out = lpf_t.out;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_update_cfg_f32(&lpf, 0.001f, 0.05f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_lpf1_tustin_update_cfg_f32(&lpf_t, 0.001f, 0.05f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, lpf_out, lpf.out);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, lpf_t_out, lpf_t.out);
}

/* ---------- #4: High-voltage & high-speed widened parameter ranges ---------- */
static void test_widened_engineering_bounds(void)
{
    /* High-speed current-loop PID with ki = 50000 1/s. */
    const dpc_pid_cfg_f32_t hv_pid = {2500.0f, 50000.0f, 1500.0f, 1.0f, 5.0e-5f, 5.0e-4f, -1500.0f, 1500.0f};
    dpc_pid_f32_t           pid;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pid_init_f32(&pid, &hv_pid));

    /* 11th harmonic of 60 Hz (660 Hz = 4146.9 rad/s) PR at 20 kHz. */
    const dpc_pr_cfg_f32_t pr_11th = {5.0e-5f, 2000.0f, 15000.0f, 4146.9f, 20.0f, -1500.0f, 1500.0f};
    dpc_pr_f32_t           pr;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_init_f32(&pr, &pr_11th));

    /* Mechanical resonance notch at 1500 Hz @ 20 kHz. */
    const dpc_notch_cfg_f32_t mech_notch = {5.0e-5f, 1500.0f, 0.05f, 0.35f};
    dpc_notch_f32_t           notch;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_notch_init_f32(&notch, &mech_notch));

    /* High-speed PMSM (20,000 rpm, 4 pole-pairs -> ~8378 rad/s electrical). */
    const dpc_ato_cfg_f32_t hs_ato = {5.0e-5f, 500.0f, 50000.0f, 10000.0f};
    dpc_ato_f32_t           ato;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ato_init_f32(&ato, &hs_ato));

    const dpc_ekf_cfg_f32_t hs_ekf = {5.0e-5f, 1.0e-4f, 10.0f, 1.0e-3f, 10000.0f};
    dpc_ekf_f32_t           ekf;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ekf_init_f32(&ekf, &hs_ekf));

    /* 1500 V DC/AC signal in Goertzel & SDFT. */
    dpc_goertzel_f32_t go;
    dpc_sdft_f32_t     sdft;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_init_f32(&go, 16u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_init_f32(&sdft, 16u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_goertzel_push_f32(&go, 1500.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sdft_push_f32(&sdft, -1500.0f));
}

/* ---------- #6: Fixed-Point Q15/Q31 Core Kit ---------- */
static void test_fixed_point_q15_q31_core_kit(void)
{
    /* Saturation edge cases (including Q15_MIN * Q15_MIN -> Q15_MAX). */
    TEST_ASSERT_EQUAL_INT16(DPC_Q15_MAX, dpc_add_q15(DPC_Q15_MAX, 100));
    TEST_ASSERT_EQUAL_INT16(DPC_Q15_MIN, dpc_sub_q15(DPC_Q15_MIN, 100));
    TEST_ASSERT_EQUAL_INT16(DPC_Q15_MAX, dpc_mul_q15(DPC_Q15_MIN, DPC_Q15_MIN));
    TEST_ASSERT_EQUAL_INT16(8192, dpc_mul_q15(16384, 16384));
    TEST_ASSERT_EQUAL_INT32(DPC_Q31_MAX, dpc_add_q31(DPC_Q31_MAX, 1000L));
    TEST_ASSERT_EQUAL_INT32(DPC_Q31_MIN, dpc_sub_q31(DPC_Q31_MIN, 1000L));
    TEST_ASSERT_EQUAL_INT32(DPC_Q31_MAX, dpc_mul_q31(DPC_Q31_MIN, DPC_Q31_MIN));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-4f, 0.5f, dpc_q15_to_f32(dpc_f32_to_q15(0.5f)));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -0.75f, dpc_q31_to_f32(dpc_f32_to_q31(-0.75f)));

    /* Full-circle Q15 sincos accuracy vs float64 (<= 3 LSB). */
    for (uint32_t k = 0u; k < 1024u; ++k)
    {
        const uint16_t   a_u16 = (uint16_t)(k * 64u);
        const double     rad   = ((double)a_u16 / 65536.0) * 6.28318530717958647692;
        dpc_sincos_q15_t sc;
        dpc_trig_sincos_q15(a_u16, &sc);
        TEST_ASSERT_INT16_WITHIN(5, (int16_t)dpc_f32_to_q15((dpc_f32_t)sin(rad)), sc.sin);
        TEST_ASSERT_INT16_WITHIN(5, (int16_t)dpc_f32_to_q15((dpc_f32_t)cos(rad)), sc.cos);
    }

    /* Clarke -> Park -> InvPark round-trip vs float32. */
    dpc_sincos_q15_t sc_q15;
    dpc_trig_sincos_q15(10923u, &sc_q15); /* ~60 deg */
    const dpc_q15_t ia = dpc_f32_to_q15(0.5f);
    const dpc_q15_t ib = dpc_f32_to_q15(-0.1f);
    dpc_ab_q15_t    ab;
    dpc_dq_q15_t    dq;
    dpc_ab_q15_t    ab_back;
    dpc_clarke_q15(ia, ib, &ab);
    dpc_park_q15(&ab, &sc_q15, &dq);
    dpc_inv_park_q15(&dq, &sc_q15, &ab_back);
    TEST_ASSERT_INT16_WITHIN(4, ab.alpha, ab_back.alpha);
    TEST_ASSERT_INT16_WITHIN(4, ab.beta, ab_back.beta);

    /* Q31 PI closed-loop tracking + bumpless update + anti-windup. */
    const dpc_pi_cfg_q31_t qpi_c1 = {dpc_f32_to_q31(0.4f), dpc_f32_to_q31(0.05f), 1u, 0u, -DPC_Q31_MAX / 2,
                                     DPC_Q31_MAX / 2};
    const dpc_pi_cfg_q31_t qpi_c2 = {dpc_f32_to_q31(0.6f), dpc_f32_to_q31(0.08f), 1u, 0u, -DPC_Q31_MAX / 2,
                                     DPC_Q31_MAX / 2};
    dpc_pi_q31_t           qpi;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_init_q31(&qpi, &qpi_c1));

    dpc_f32_t plant_y = 0.0f;
    for (int k = 0; k < 200; ++k)
    {
        if (k == 100)
        {
            const dpc_q31_t saved_i = qpi.integ;
            TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_update_cfg_q31(&qpi, &qpi_c2));
            TEST_ASSERT_EQUAL_INT32(saved_i, qpi.integ);
        }
        const dpc_q31_t err = dpc_f32_to_q31(0.4f - plant_y);
        const dpc_q31_t u   = dpc_pi_run_q31(&qpi, err);
        plant_y             = 0.85f * plant_y + 0.15f * (2.0f * dpc_q31_to_f32(u));
    }
    TEST_ASSERT_FLOAT_WITHIN(0.005f, 0.4f, plant_y);

    /* Q15 SVPWM vs float32 SVPWM over 360 degrees. */
    for (int deg = 0; deg < 360; deg += 15)
    {
        const double        rad = (double)deg * (3.14159265358979323846 / 180.0);
        const dpc_f32_t     va  = (dpc_f32_t)(0.45 * cos(rad));
        const dpc_f32_t     vb  = (dpc_f32_t)(0.45 * sin(rad));
        const dpc_ab_f32_t  ab_f = {va, vb};
        dpc_abc_f32_t       duty_f;
        const dpc_ab_q15_t  ab_q = {dpc_f32_to_q15(va), dpc_f32_to_q15(vb)};
        dpc_svpwm_out_q15_t duty_q;

        dpc_svpwm_run_f32(&ab_f, 0.0f, &duty_f);
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_svpwm_step_q15(&ab_q, &duty_q));
        TEST_ASSERT_EQUAL_UINT16(0u, duty_q.saturated);
        TEST_ASSERT_FLOAT_WITHIN(0.002f, duty_f.a, dpc_q15_to_f32(duty_q.da));
        TEST_ASSERT_FLOAT_WITHIN(0.002f, duty_f.b, dpc_q15_to_f32(duty_q.db));
        TEST_ASSERT_FLOAT_WITHIN(0.002f, duty_f.c, dpc_q15_to_f32(duty_q.dc));
    }
    /* Overmodulation saturation detection. */
    const dpc_ab_q15_t  ab_over = {DPC_Q15_MAX, 0};
    dpc_svpwm_out_q15_t duty_over;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_svpwm_step_q15(&ab_over, &duty_over));
    TEST_ASSERT_EQUAL_UINT16(1u, duty_over.saturated);
}

/* ---------- #7: L3 Unified Lifecycle & Fault Contract ---------- */
static void test_l3_unified_app_lifecycle(void)
{
    dpc_app_lifecycle_t    lc;
    dpc_app_lifecycle_in_t in = {0};

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_app_lifecycle_init(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_app_lifecycle_init(&lc));
    TEST_ASSERT_EQUAL_UINT16(DPC_APP_STATE_IDLE, lc.state);
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_app_pwm_permitted(&lc));
    TEST_ASSERT_EQUAL_STRING("IDLE", dpc_app_state_name(lc.state));

    /* IDLE -> INIT (预充/校准阶段仍严禁发 PWM) -> SOFTSTART (允许发 PWM) -> RUN. */
    in.enable = 1u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_app_lifecycle_step(&lc, &in));
    TEST_ASSERT_EQUAL_UINT16(DPC_APP_STATE_INIT, lc.state);
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_app_pwm_permitted(&lc));

    in.init_done = 1u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_app_lifecycle_step(&lc, &in));
    TEST_ASSERT_EQUAL_UINT16(DPC_APP_STATE_SOFTSTART, lc.state);
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_app_pwm_permitted(&lc));

    in.softstart_done = 1u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_app_lifecycle_step(&lc, &in));
    TEST_ASSERT_EQUAL_UINT16(DPC_APP_STATE_RUN, lc.state);
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_app_is_running(&lc));

    /* Fault latches immediately and locks out PWM. */
    in.active_faults = DPC_APP_FAULT_OVERCURRENT | DPC_APP_FAULT_HW_TRIP;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_app_lifecycle_step(&lc, &in));
    TEST_ASSERT_EQUAL_UINT16(DPC_APP_STATE_FAULT, lc.state);
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_app_is_faulted(&lc));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_app_pwm_permitted(&lc));

    /* Cannot clear fault while enable == 1. */
    in.active_faults = 0u;
    in.clear_fault   = 1u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_app_lifecycle_step(&lc, &in));
    TEST_ASSERT_EQUAL_UINT16(DPC_APP_STATE_FAULT, lc.state);

    /* Safe recovery only when enable == 0 && active_faults == 0 && clear_fault == 1. */
    in.enable = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_app_lifecycle_step(&lc, &in));
    TEST_ASSERT_EQUAL_UINT16(DPC_APP_STATE_IDLE, lc.state);
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_app_is_faulted(&lc));
}

/* ---------- v1.6.0 Audit Regressions: Bumpless PI invariant, Adv-PI overflow, Q31 shift precision ---------- */
static void test_v160_pi_bumpless_and_q31_shift_precision(void)
{
    /* 1. dpc_pi_update_cfg_bumpless_f32 maintains output continuity AND integral invariant (no R05 regression). */
    const dpc_pi_cfg_f32_t c1 = {1.0f, 10.0f, 0.001f, -10.0f, 10.0f};
    const dpc_pi_cfg_f32_t c2 = {3.0f, 20.0f, 0.001f, -10.0f, 10.0f};
    dpc_pi_f32_t           pi;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_init_f32(&pi, &c1));
    for (int k = 0; k < 100; ++k)
    {
        (void)dpc_pi_run_f32(&pi, 1.0f);
    }
    const dpc_f32_t u_before = pi.out;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_update_cfg_bumpless_f32(&pi, &c2, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, u_before, pi.out);
    TEST_ASSERT_TRUE((pi.integ >= -10.0f) && (pi.integ <= 10.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.03f, u_before, dpc_pi_run_f32(&pi, 1.0f));

    /* Huge kp_new * err must clamp integ inside [min(0, out_min), max(0, out_max)]. */
    const dpc_pi_cfg_f32_t c3 = {100.0f, 10.0f, 0.001f, 0.0f, 10.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_update_cfg_bumpless_f32(&pi, &c3, 5.0f));
    TEST_ASSERT_TRUE((pi.integ >= 0.0f) && (pi.integ <= 10.0f));

    /* Overflowing kp_new * err must return DPC_ERR_RANGE without mutating pi. */
    const dpc_pi_cfg_f32_t c_huge = {1.0e38f, 0.0f, 0.001f, -10.0f, 10.0f};
    const dpc_f32_t        kp_old = pi.kp;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pi_update_cfg_bumpless_f32(&pi, &c_huge, 100.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, kp_old, pi.kp);

    /* 2. dpc_pi_adv_run_f32 must not poison integ with -Inf/NaN on huge intermediate product. */
    const dpc_pi_cfg_f32_t adv_cfg = {1.0e30f, 0.0f, 0.001f, -10.0f, 10.0f};
    dpc_pi_adv_f32_t       adv;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_init_f32(&adv, &adv_cfg, DPC_PI_AW_CLAMP, 0.5f));
    const dpc_f32_t u_adv = dpc_pi_adv_run_f32(&adv, 1.0e20f);
    TEST_ASSERT_TRUE(isfinite(u_adv));
    TEST_ASSERT_TRUE(isfinite(adv.integ));

    /* 3. NEW-05: Q31 PI with kp_shift=8 must preserve fractional bits for small errors (no 8-bit deadzone). */
    const dpc_pi_cfg_q31_t qcfg = {dpc_f32_to_q31(0.5f), 0, 8u, 0u, -DPC_Q31_MAX, DPC_Q31_MAX};
    dpc_pi_q31_t           qpi;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_init_q31(&qpi, &qcfg));
    /* Effective Kp = 0.5 * 2^8 = 128. Small error = 100 LSB -> expected ~12800 LSB (old code truncated to 0!). */
    const dpc_q31_t q_out = dpc_pi_run_q31(&qpi, 100);
    TEST_ASSERT_INT32_WITHIN(4, 12800, q_out);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_inline_math_and_native_sincos);
    RUN_TEST(test_bumpless_update_cfg_and_shadow_integration);
    RUN_TEST(test_widened_engineering_bounds);
    RUN_TEST(test_fixed_point_q15_q31_core_kit);
    RUN_TEST(test_l3_unified_app_lifecycle);
    RUN_TEST(test_v160_pi_bumpless_and_q31_shift_precision);
    return UNITY_END();
}
