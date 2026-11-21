/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b4_ctrl.c
 *  @brief 全 B4 控制器与参考发生器逐拍黄金、饱和、f64 与失败语义。
 */
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/controller/dpc_pid_f32.h"
#include "L2/ctrl/controller/dpc_2p2z_f32.h"
#include "L2/ctrl/controller/dpc_3p3z_f32.h"
#include "L2/ctrl/controller/dpc_pr_f32.h"
#include "L2/ctrl/controller/dpc_notch_f32.h"
#include "L2/ctrl/controller/dpc_gainsched_f32.h"
#include "L2/ctrl/controller/dpc_ff_f32.h"
#include "L2/ctrl/controller/dpc_adrc_f32.h"
#include "L2/ctrl/controller/dpc_repetitive_f32.h"
#include "L2/ctrl/controller/dpc_deadbeat_f32.h"
#include "L2/ctrl/controller/dpc_smc_f32.h"
#include "L2/ctrl/ref/dpc_ramp_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/ctrl/ref/dpc_sinegen_f32.h"
#include "L2/ctrl/ref/dpc_scurve_f32.h"
#if DPC_CFG_ENABLE_F64
#include "L2/ctrl/controller/dpc_pi_f64.h"
#include "L2/ctrl/controller/dpc_pid_f64.h"
#include "L2/ctrl/controller/dpc_2p2z_f64.h"
#include "L2/ctrl/controller/dpc_3p3z_f64.h"
#include "L2/ctrl/controller/dpc_pr_f64.h"
#include "L2/ctrl/controller/dpc_notch_f64.h"
#include "L2/ctrl/controller/dpc_gainsched_f64.h"
#include "L2/ctrl/controller/dpc_ff_f64.h"
#include "L2/ctrl/controller/dpc_adrc_f64.h"
#include "L2/ctrl/controller/dpc_repetitive_f64.h"
#include "L2/ctrl/controller/dpc_deadbeat_f64.h"
#include "L2/ctrl/controller/dpc_smc_f64.h"
#include "L2/ctrl/ref/dpc_ramp_f64.h"
#include "L2/ctrl/ref/dpc_softstart_f64.h"
#include "L2/ctrl/ref/dpc_sinegen_f64.h"
#include "L2/ctrl/ref/dpc_scurve_f64.h"
#endif
#include "dpc_b4_vectors.h"
#include "dpc_test_fp.h"
#include "dpc_test_nonfinite_f32.h"
#include "unity.h"
#include <stddef.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_pid_and_advanced_pi_golden(void)
{
    const dpc_pid_cfg_f32_t pid_cfg = {2.0f, 1.0f, 0.2f, 0.5f, 0.1f, 0.2f, -2.0f, 2.0f};
    const dpc_pi_cfg_f32_t pi_cfg = {1.5f, 0.5f, 0.1f, -1.0f, 1.0f};
    dpc_pid_f32_t pid;
    dpc_pi_adv_f32_t pi;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pid_init_f32(&pid, &pid_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_init_f32(&pi, &pi_cfg, DPC_PI_AW_BACKCALC, 0.5f));
    for (uint16_t i = 0u; i < 12u; ++i)
    {
        const dpc_f32_t ref = dpc_b4_ref_f32[i];
        const dpc_f32_t meas = dpc_b4_meas_f32[i];
        TEST_ASSERT_FLOAT_WITHIN(0.001f, dpc_b4_pid_f32[i], dpc_pid_run_f32(&pid, ref, meas));
        TEST_ASSERT_FLOAT_WITHIN(0.001f, dpc_b4_pi_backcalc_f32[i], dpc_pi_adv_run_f32(&pi, ref - meas));
    }
}

static void test_compensator_and_pr_notch_golden(void)
{
    const dpc_2p2z_cfg_f32_t p2_cfg = {{0.5f, 0.25f, 0.1f}, {-0.5f, 0.1f}, -1.0f, 1.0f};
    const dpc_3p3z_cfg_f32_t p3_cfg = {{0.25f, 0.125f, 0.0625f, 0.03125f},
                                       {-0.4f, 0.1f, -0.02f}, -1.0f, 1.0f};
    const dpc_notch_cfg_f32_t notch_cfg = {0.001f, 20.0f, 0.01f, 0.1f};
    dpc_pr_bank_cfg_f32_t bank_cfg = {0};
    bank_cfg.ts = 0.001f;
    bank_cfg.kp = 0.5f;
    bank_cfg.fundamental = 100.0f;
    bank_cfg.out_min = -1.0f;
    bank_cfg.out_max = 1.0f;
    bank_cfg.count = 2u;
    bank_cfg.harmonic[0].kr = 1.0f;
    bank_cfg.harmonic[0].bandwidth = 10.0f;
    bank_cfg.harmonic[0].order = 1u;
    bank_cfg.harmonic[1].kr = 0.5f;
    bank_cfg.harmonic[1].bandwidth = 20.0f;
    bank_cfg.harmonic[1].order = 3u;
    dpc_2p2z_f32_t p2;
    dpc_3p3z_f32_t p3;
    dpc_pr_bank_f32_t bank;
    dpc_notch_f32_t notch;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_2p2z_init_f32(&p2, &p2_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_3p3z_init_f32(&p3, &p3_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_notch_init_f32(&notch, &notch_cfg));
    for (uint16_t i = 0u; i < 12u; ++i)
    {
        const dpc_f32_t ref = dpc_b4_ref_f32[i];
        const dpc_f32_t error = ref - dpc_b4_meas_f32[i];
        TEST_ASSERT_FLOAT_WITHIN(0.001f, dpc_b4_p2z_f32[i], dpc_2p2z_run_f32(&p2, error));
        TEST_ASSERT_FLOAT_WITHIN(0.001f, dpc_b4_p3z_f32[i], dpc_3p3z_run_f32(&p3, error));
        TEST_ASSERT_FLOAT_WITHIN(0.002f, dpc_b4_prbank_f32[i], dpc_pr_bank_run_f32(&bank, ref));
        TEST_ASSERT_FLOAT_WITHIN(0.002f, dpc_b4_notch_f32[i], dpc_notch_run_f32(&notch, ref));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_bank_retune_f32(&bank, 120.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, bank.resonator[0].core.state[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 120.0f, bank.cfg.fundamental);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_retune_f32(&bank, 1000.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 120.0f, bank.cfg.fundamental);
    dpc_notch_reset_f32(&notch);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, notch.section.z1);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_notch_retune_f32(&notch, &notch_cfg));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, notch.section.z1);
}

static void test_ff_gainsched_adrc_deadbeat_golden(void)
{
    const dpc_gainsched_cfg_f32_t gains = {0.0f, 1.0f, 0.1f, 1.1f, 0.2f, 0.8f};
    const dpc_ff_cfg_f32_t feed = {1.0f, 0.5f, 0.25f, 0.1f, -1.0f, 1.0f};
    const dpc_adrc_cfg_f32_t adrc_cfg = {0.01f, 1.0f, 10.0f, 3.0f, -2.0f, 2.0f};
    const dpc_deadbeat_cfg_f32_t deadbeat_cfg = {0.5f, 0.25f, -2.0f, 2.0f};
    dpc_gainsched_f32_t sched;
    dpc_ff_f32_t ff;
    dpc_adrc_f32_t adrc;
    dpc_deadbeat_f32_t deadbeat;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_gainsched_init_f32(&sched, &gains));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ff_init_f32(&ff, &feed));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adrc_init_f32(&adrc, &adrc_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_deadbeat_init_f32(&deadbeat, &deadbeat_cfg));
    for (uint16_t i = 0u; i < 12u; ++i)
    {
        dpc_f32_t kp = 0.0f;
        dpc_f32_t ki = 0.0f;
        const dpc_f32_t ref = dpc_b4_ref_f32[i];
        const dpc_f32_t meas = dpc_b4_meas_f32[i];
        dpc_gainsched_run_f32(&sched, ref, &kp, &ki);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, dpc_b4_gainsched_kp_f32[i], kp);
        TEST_ASSERT_FLOAT_WITHIN(0.0001f, dpc_b4_gainsched_ki_f32[i], ki);
        TEST_ASSERT_FLOAT_WITHIN(0.0002f, dpc_b4_ff_f32[i],
                                 dpc_ff_run_f32(&ff, ref, meas, ref - meas));
        const dpc_f32_t command = dpc_adrc_run_f32(&adrc, ref, meas);
        TEST_ASSERT_FLOAT_WITHIN(0.001f, dpc_b4_adrc_f32[i], command);
        dpc_adrc_track_f32(&adrc, command * 0.8f);
        TEST_ASSERT_FLOAT_WITHIN(0.0002f, dpc_b4_deadbeat_f32[i],
                                 dpc_deadbeat_run_f32(&deadbeat, ref, meas));
    }
    dpc_adrc_reset_f32(&adrc, 0.2f, 0.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.2f, adrc.z1);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f, adrc.applied);
}

static void test_smc_repetitive_sine_scurve_golden(void)
{
    const dpc_smc_cfg_f32_t smc_cfg = {0.1f, 0.2f, 0.5f, 0.3f, 0.5f, -1.0f, 1.0f};
    const dpc_repetitive_cfg_f32_t rep_cfg = {0.2f, 0.5f, -1.0f, 1.0f, 4u};
    const dpc_scurve_cfg_f32_t curve_cfg = {0.1f, 1.0f, 2.0f, 10.0f};
    dpc_smc_f32_t smc;
    dpc_repetitive_f32_t rep;
    dpc_sinegen_f32_t sine;
    dpc_scurve_f32_t curve;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_smc_init_f32(&smc, &smc_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_repetitive_init_f32(&rep, &rep_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sinegen_init_f32(&sine, 25.0f, 0.001f, 2.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scurve_init_f32(&curve, &curve_cfg));
    for (uint16_t i = 0u; i < 12u; ++i)
    {
        const dpc_f32_t error = dpc_b4_ref_f32[i] - dpc_b4_meas_f32[i];
        const dpc_f32_t target = (i < 6u) ? 1.0f : -0.5f;
        TEST_ASSERT_FLOAT_WITHIN(0.0003f, dpc_b4_smc_f32[i], dpc_smc_run_f32(&smc, error));
        TEST_ASSERT_FLOAT_WITHIN(0.0003f, dpc_b4_repetitive_f32[i],
                                 dpc_repetitive_run_f32(&rep, error));
        TEST_ASSERT_FLOAT_WITHIN(0.003f, dpc_b4_sinegen_f32[i], dpc_sinegen_run_f32(&sine));
        TEST_ASSERT_FLOAT_WITHIN(0.0004f, dpc_b4_scurve_f32[i],
                                 dpc_scurve_run_f32(&curve, target));
    }
    dpc_repetitive_reset_f32(&rep);
    TEST_ASSERT_EQUAL_UINT16(0u, rep.index);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, rep.memory[0]);
    dpc_smc_reset_f32(&smc, 1u);
    TEST_ASSERT_EQUAL_UINT16(1u, smc.frozen);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, smc.integ);
    dpc_scurve_reset_f32(&curve, 0.1f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.1f, curve.position);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, curve.velocity);
}

static void test_legacy_extension_tracking(void)
{
    const dpc_2p2z_cfg_f32_t p2_cfg = {{0.5f, 0.25f, 0.1f}, {-0.5f, 0.1f}, -1.0f, 1.0f};
    const dpc_3p3z_cfg_f32_t p3_cfg = {{0.25f, 0.125f, 0.0625f, 0.03125f},
                                       {-0.4f, 0.1f, -0.02f}, -1.0f, 1.0f};
    const dpc_pr_cfg_f32_t pr_cfg = {0.001f, 0.5f, 1.0f, 100.0f, 10.0f, -1.0f, 1.0f};
    dpc_2p2z_f32_t p2;
    dpc_3p3z_f32_t p3;
    dpc_pr_f32_t pr;
    dpc_ramp_f32_t ramp;
    dpc_softstart_f32_t soft;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_2p2z_init_f32(&p2, &p2_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_3p3z_init_f32(&p3, &p3_cfg));
    dpc_2p2z_track_f32(&p2, 0.2f, 0.6f);
    dpc_3p3z_track_f32(&p3, 0.2f, 0.6f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.6f, dpc_2p2z_run_immediate_f32(&p2, 0.2f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.6f, dpc_3p3z_run_immediate_f32(&p3, 0.2f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, p2.state[1]);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, p3.state[2]);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_2p2z_set_cfg_f32(&p2, &p2_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_3p3z_set_cfg_f32(&p3, &p3_cfg));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, p2.state[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, p3.state[0]);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_init_f32(&pr, &pr_cfg));
    (void)dpc_pr_run_f32(&pr, 1.0f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_retune_f32(&pr, &pr_cfg));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, pr.core.state[0]);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ramp_init_f32(&ramp, 2.0f, 4.0f, 0.1f));
    dpc_ramp_reset_f32(&ramp, 0.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f, ramp.value);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.7f, dpc_ramp_run_f32(&ramp, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ramp_set_rate_f32(&ramp, 1.0f, 1.0f, 0.1f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.7f, ramp.value);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_softstart_init_f32(&soft, 2.0f, 0.1f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.2f, dpc_softstart_run_f32(&soft, 1.0f, 1u));
    dpc_softstart_reset_f32(&soft, 0.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f, soft.ramp.value);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_softstart_set_rate_f32(&soft, 1.0f, 0.1f));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.6f, dpc_softstart_run_f32(&soft, 1.0f, 1u));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_softstart_run_f32(&soft, 1.0f, 0u));
}

static void test_pi_pid_freeze_and_bumpless(void)
{
    const dpc_pi_cfg_f32_t cfg = {2.0f, 1.0f, 0.1f, -1.0f, 1.0f};
    const dpc_pid_cfg_f32_t pid_cfg = {2.0f, 1.0f, 0.0f, 1.0f, 0.1f, 0.2f, -1.0f, 1.0f};
    dpc_pi_adv_f32_t adv;
    dpc_pid_f32_t pid;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_init_f32(&adv, &cfg, DPC_PI_AW_CONDITIONAL, 0.0f));
    dpc_pi_adv_track_f32(&adv, 0.2f, 0.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, adv.integ + adv.kp * 0.2f);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, dpc_pi_adv_run_f32(&adv, 0.2f));
    TEST_ASSERT_EQUAL_UINT16(0u, adv.track_pending);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.52f, dpc_pi_adv_run_f32(&adv, 0.2f));
    dpc_pi_adv_freeze_f32(&adv, 1u);
    const dpc_f32_t held = adv.integ;
    (void)dpc_pi_adv_run_f32(&adv, 0.2f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, held, adv.integ);
    dpc_pi_adv_freeze_f32(&adv, 0u);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_limits_f32(&adv, -0.5f, 0.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f, adv.out_max);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_init_f32(&adv, &cfg, DPC_PI_AW_CLAMP, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, dpc_pi_adv_run_f32(&adv, 2.0f));
    TEST_ASSERT_TRUE(adv.integ <= 1.0f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pid_init_f32(&pid, &pid_cfg));
    dpc_pid_track_f32(&pid, 0.2f, 0.0f, 0.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f, pid.output);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, dpc_pid_run_f32(&pid, 0.2f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, pid.track_pending);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.52f, dpc_pid_run_f32(&pid, 0.2f, 0.0f));
    dpc_pid_freeze_f32(&pid, 1u);
    const dpc_f32_t saved = pid.integral;
    (void)dpc_pid_run_f32(&pid, 0.2f, 0.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, saved, pid.integral);
    dpc_pid_freeze_f32(&pid, 0u);
}
static void test_pi_pid_and_feedforward_invalid(void)
{
    const dpc_pi_cfg_f32_t pi_cfg = {1.0f, 1.0f, 0.1f, -1.0f, 1.0f};
    const dpc_pid_cfg_f32_t pid_cfg = {1.0f, 1.0f, 0.1f, 1.0f, 0.01f, 0.01f, -1.0f, 1.0f};
    const dpc_ff_cfg_f32_t ff_cfg = {1.0f, 0.5f, -0.25f, 0.0f, -1.0f, 1.0f};
    const dpc_gainsched_cfg_f32_t sched_cfg = {0.0f, 1.0f, 0.1f, 1.1f, 0.2f, 0.8f};
    dpc_pi_adv_f32_t adv;
    dpc_pid_f32_t pid;
    dpc_ff_f32_t ff;
    dpc_gainsched_f32_t sched;
    dpc_pi_cfg_f32_t invalid_pi = pi_cfg;
    dpc_pid_cfg_f32_t invalid_pid = pid_cfg;
    dpc_ff_cfg_f32_t invalid_ff = ff_cfg;
    dpc_gainsched_cfg_f32_t invalid_sched = sched_cfg;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pi_adv_init_f32(NULL, &pi_cfg, DPC_PI_AW_CLAMP, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pi_adv_init_f32(&adv, NULL, DPC_PI_AW_CLAMP, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_pi_adv_init_f32(&adv, &pi_cfg, DPC_PI_AW_CLAMP, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pi_adv_init_f32(&adv, &pi_cfg, 3u, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pi_adv_init_f32(&adv, &pi_cfg, DPC_PI_AW_CLAMP, 2.0f));
    invalid_pi.ki = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_pi_adv_init_f32(&adv, &invalid_pi, DPC_PI_AW_CLAMP, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_init_f32(&adv, &pi_cfg, DPC_PI_AW_CONDITIONAL, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pi_adv_limits_f32(NULL, -1.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pi_adv_limits_f32(&adv, DPC_TEST_NAN_F32, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pi_adv_limits_f32(&adv, -1.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pi_adv_limits_f32(&adv, 1.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pi_adv_limits_f32(&adv, -1000001.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pi_adv_limits_f32(&adv, -1.0f, 1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_limits_f32(&adv, -0.5f, 0.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f, dpc_pi_adv_run_f32(&adv, 1.0f));
    (void)dpc_pi_adv_run_f32(&adv, -1.0f);

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(NULL, &pid_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&pid, NULL));
    invalid_pid.kp = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&pid, &invalid_pid));
    invalid_pid = pid_cfg;
    invalid_pid.kp = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&pid, &invalid_pid));
    invalid_pid = pid_cfg;
    invalid_pid.beta = 2.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&pid, &invalid_pid));
    invalid_pid = pid_cfg;
    invalid_pid.ts = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&pid, &invalid_pid));
    invalid_pid = pid_cfg;
    invalid_pid.tau_d = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&pid, &invalid_pid));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pid_init_f32(&pid, &pid_cfg));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, dpc_pid_run_f32(&pid, 100.0f, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -1.0f, dpc_pid_run_f32(&pid, -100.0f, 0.0f));
    dpc_pid_freeze_f32(&pid, 1u);
    TEST_ASSERT_EQUAL_UINT16(1u, pid.frozen);

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(NULL, &ff_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(&ff, NULL));
    invalid_ff.gain_ref = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(&ff, &invalid_ff));
    invalid_ff = ff_cfg;
    invalid_ff.out_max = invalid_ff.out_min;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&ff, &invalid_ff));
    invalid_ff = ff_cfg;
    invalid_ff.gain_vel = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&ff, &invalid_ff));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ff_init_f32(&ff, &ff_cfg));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, dpc_ff_run_f32(&ff, 1000.0f, 0.0f, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -1.0f, dpc_ff_run_f32(&ff, -1000.0f, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(NULL, &sched_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(&sched, NULL));
    invalid_sched.kp_high = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(&sched, &invalid_sched));
    invalid_sched = sched_cfg;
    invalid_sched.high = invalid_sched.low;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&sched, &invalid_sched));
    invalid_sched = sched_cfg;
    invalid_sched.ki_low = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&sched, &invalid_sched));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_gainsched_init_f32(&sched, &sched_cfg));
    dpc_f32_t kp = 0.0f;
    dpc_f32_t ki = 0.0f;
    dpc_gainsched_run_f32(&sched, -1.0f, &kp, &ki);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.1f, kp);
    dpc_gainsched_run_f32(&sched, 2.0f, &kp, &ki);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.1f, kp);
}

static void test_model_and_memory_controls_invalid(void)
{
    const dpc_adrc_cfg_f32_t cfg = {0.01f, 1.0f, 10.0f, 3.0f, -2.0f, 2.0f};
    const dpc_deadbeat_cfg_f32_t dead_cfg = {0.5f, 0.25f, -2.0f, 2.0f};
    const dpc_repetitive_cfg_f32_t rep_cfg = {0.2f, 0.5f, -1.0f, 1.0f, 4u};
    const dpc_smc_cfg_f32_t smc_cfg = {0.1f, 0.2f, 0.5f, 0.3f, 0.5f, -1.0f, 1.0f};
    dpc_adrc_f32_t adrc;
    dpc_deadbeat_f32_t deadbeat;
    dpc_repetitive_f32_t repetitive;
    dpc_smc_f32_t smc;
    dpc_adrc_cfg_f32_t bad_adrc = cfg;
    dpc_deadbeat_cfg_f32_t bad_dead = dead_cfg;
    dpc_repetitive_cfg_f32_t bad_rep = rep_cfg;
    dpc_smc_cfg_f32_t bad_smc = smc_cfg;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(&adrc, NULL));
    bad_adrc.omega = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(&adrc, &bad_adrc));
    bad_adrc = cfg;
    bad_adrc.b0 = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&adrc, &bad_adrc));
    bad_adrc = cfg;
    bad_adrc.omega = 1000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&adrc, &bad_adrc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adrc_init_f32(&adrc, &cfg));
    dpc_adrc_track_f32(&adrc, 100.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 2.0f, adrc.applied);
    dpc_adrc_reset_f32(&adrc, 0.25f, -100.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -2.0f, adrc.applied);

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_deadbeat_init_f32(NULL, &dead_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_deadbeat_init_f32(&deadbeat, NULL));
    bad_dead.b = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_deadbeat_init_f32(&deadbeat, &bad_dead));
    bad_dead = dead_cfg;
    bad_dead.b = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&deadbeat, &bad_dead));
    bad_dead = dead_cfg;
    bad_dead.a = 2.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&deadbeat, &bad_dead));
    bad_dead = dead_cfg;
    bad_dead.b = -0.25f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_deadbeat_init_f32(&deadbeat, &bad_dead));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -2.0f, dpc_deadbeat_run_f32(&deadbeat, 2.0f, 0.0f));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_repetitive_init_f32(NULL, &rep_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_repetitive_init_f32(&repetitive, NULL));
    bad_rep.learning = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_repetitive_init_f32(&repetitive, &bad_rep));
    bad_rep = rep_cfg;
    bad_rep.window = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&repetitive, &bad_rep));
    bad_rep = rep_cfg;
    bad_rep.window = 65u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&repetitive, &bad_rep));
    bad_rep = rep_cfg;
    bad_rep.leak = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&repetitive, &bad_rep));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_repetitive_init_f32(&repetitive, &rep_cfg));
    for (uint16_t i = 0u; i < 8u; ++i)
    {
        (void)dpc_repetitive_run_f32(&repetitive, 1.0f);
    }
    TEST_ASSERT_EQUAL_UINT16(0u, repetitive.index);
    dpc_repetitive_reset_f32(&repetitive);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, repetitive.memory[0]);

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(NULL, &smc_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&smc, NULL));
    bad_smc.phi = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&smc, &bad_smc));
    bad_smc = smc_cfg;
    bad_smc.phi = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&smc, &bad_smc));
    bad_smc = smc_cfg;
    bad_smc.k_linear = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&smc, &bad_smc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_smc_init_f32(&smc, &smc_cfg));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, dpc_smc_run_f32(&smc, 100.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -1.0f, dpc_smc_run_f32(&smc, -100.0f));
    dpc_smc_reset_f32(&smc, 0u);
    TEST_ASSERT_EQUAL_UINT16(0u, smc.frozen);
}

static void test_reference_and_pr_invalid(void)
{
    const dpc_scurve_cfg_f32_t cfg = {0.1f, 1.0f, 2.0f, 10.0f};
    const dpc_pr_cfg_f32_t pr_cfg = {0.001f, 0.5f, 1.0f, 100.0f, 10.0f, -1.0f, 1.0f};
    const dpc_notch_cfg_f32_t notch_cfg = {0.001f, 20.0f, 0.01f, 0.1f};
    dpc_scurve_f32_t curve;
    dpc_sinegen_f32_t sine;
    dpc_ramp_f32_t ramp;
    dpc_softstart_f32_t soft;
    dpc_pr_bank_f32_t bank;
    dpc_notch_f32_t notch;
    dpc_pr_f32_t pr;
    dpc_pr_bank_cfg_f32_t bank_cfg = {0};
    dpc_scurve_cfg_f32_t bad_curve = cfg;
    dpc_notch_cfg_f32_t bad_notch = notch_cfg;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_scurve_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_scurve_init_f32(&curve, NULL));
    bad_curve.jerk_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_scurve_init_f32(&curve, &bad_curve));
    bad_curve = cfg;
    bad_curve.v_max = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&curve, &bad_curve));
    bad_curve = cfg;
    bad_curve.ts = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&curve, &bad_curve));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scurve_init_f32(&curve, &cfg));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_scurve_run_f32(&curve, 0.0f));
    dpc_scurve_reset_f32(&curve, 1.0f);
    TEST_ASSERT_TRUE(dpc_scurve_run_f32(&curve, -1.0f) < 1.0f);

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sinegen_init_f32(NULL, 1.0f, 0.001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_sinegen_init_f32(&sine, DPC_TEST_NAN_F32, 0.001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_sinegen_init_f32(&sine, 1.0f, 0.001f, DPC_TEST_NAN_F32, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sinegen_init_f32(&sine, 1.0f, 0.0f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sinegen_init_f32(&sine, 1000.0f, 0.001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sinegen_init_f32(&sine, 0.0f, 0.001f, -1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sinegen_init_f32(&sine, 25.0f, 0.001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_sinegen_reset_f32(NULL, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sinegen_reset_f32(&sine, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sinegen_reset_f32(&sine, -1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sinegen_reset_f32(&sine, 0.0f));
    for (uint16_t i = 0u; i < 45u; ++i)
    {
        (void)dpc_sinegen_run_f32(&sine);
    }
    TEST_ASSERT_TRUE((sine.phase >= 0.0f) && (sine.phase < 6.283186f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sinegen_init_f32(&sine, -25.0f, 0.001f, 1.0f, 0.0f));
    (void)dpc_sinegen_run_f32(&sine);
    TEST_ASSERT_TRUE(sine.phase > 6.0f);

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ramp_set_rate_f32(NULL, 1.0f, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ramp_init_f32(&ramp, 1.0f, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_ramp_set_rate_f32(&ramp, DPC_TEST_NAN_F32, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ramp_set_rate_f32(&ramp, -1.0f, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ramp_set_rate_f32(&ramp, 1.0f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_softstart_set_rate_f32(NULL, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_softstart_init_f32(&soft, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_softstart_set_rate_f32(&soft, -1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_softstart_set_rate_f32(&soft, 1.0f, 0.0f));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(NULL, &bank_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg.ts = 0.001f;
    bank_cfg.kp = 0.5f;
    bank_cfg.fundamental = 100.0f;
    bank_cfg.out_min = -1.0f;
    bank_cfg.out_max = 1.0f;
    bank_cfg.count = 1u;
    bank_cfg.harmonic[0].kr = 1.0f;
    bank_cfg.harmonic[0].bandwidth = 10.0f;
    bank_cfg.harmonic[0].order = 1u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_retune_f32(NULL, 100.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_retune_f32(&bank, DPC_TEST_NAN_F32));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 100.0f, bank.cfg.fundamental);
    bank_cfg.harmonic[0].kr = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg.harmonic[0].kr = 1.0f;
    bank_cfg.harmonic[0].order = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg.harmonic[0].order = 1u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_retune_f32(NULL, &pr_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_init_f32(&pr, &pr_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_retune_f32(&pr, &pr_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_notch_retune_f32(NULL, &notch_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_notch_init_f32(&notch, &notch_cfg));
    bad_notch.f_center = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_notch_retune_f32(&notch, &bad_notch));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, notch.section.z1);
}

static void test_b4_each_initialization_parameter_guard(void)
{
    const dpc_pid_cfg_f32_t valid_pid = {1.0f, 1.0f, 0.2f, 0.5f, 0.01f, 0.02f, -2.0f, 2.0f};
    dpc_pid_cfg_f32_t cfg_pid;
    dpc_pid_f32_t instance_pid;
    const dpc_gainsched_cfg_f32_t valid_sched = {0.0f, 1.0f, 0.1f, 1.1f, 0.2f, 0.8f};
    dpc_gainsched_cfg_f32_t cfg_sched;
    dpc_gainsched_f32_t instance_sched;
    const dpc_ff_cfg_f32_t valid_ff = {1.0f, 0.5f, 0.25f, 0.1f, -2.0f, 2.0f};
    dpc_ff_cfg_f32_t cfg_ff;
    dpc_ff_f32_t instance_ff;
    const dpc_adrc_cfg_f32_t valid_adrc = {0.01f, 1.0f, 10.0f, 3.0f, -2.0f, 2.0f};
    dpc_adrc_cfg_f32_t cfg_adrc;
    dpc_adrc_f32_t instance_adrc;
    const dpc_repetitive_cfg_f32_t valid_rep = {0.2f, 0.5f, -1.0f, 1.0f, 4u};
    dpc_repetitive_cfg_f32_t cfg_rep;
    dpc_repetitive_f32_t instance_rep;
    const dpc_deadbeat_cfg_f32_t valid_dead = {0.5f, 0.25f, -2.0f, 2.0f};
    dpc_deadbeat_cfg_f32_t cfg_dead;
    dpc_deadbeat_f32_t instance_dead;
    const dpc_smc_cfg_f32_t valid_smc = {0.1f, 0.2f, 0.5f, 0.3f, 0.5f, -1.0f, 1.0f};
    dpc_smc_cfg_f32_t cfg_smc;
    dpc_smc_f32_t instance_smc;
    const dpc_scurve_cfg_f32_t valid_curve = {0.1f, 1.0f, 2.0f, 10.0f};
    dpc_scurve_cfg_f32_t cfg_curve;
    dpc_scurve_f32_t instance_curve;
    /* PID 独立参数逐项排除测试。 */
    cfg_pid = valid_pid;
    cfg_pid.kp = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.ki = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.kd = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.beta = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.ts = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.tau_d = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.out_min = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.out_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.kp = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.kp = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.ki = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.ki = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.kd = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.kd = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.beta = -0.1f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.beta = 1.1f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.ts = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.ts = 1.1f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.tau_d = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.tau_d = 11.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.out_min = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.out_max = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    cfg_pid = valid_pid;
    cfg_pid.out_max = -3.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pid_init_f32(&instance_pid, &cfg_pid));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pid_init_f32(&instance_pid, &valid_pid));
    /* SCHED 独立参数逐项排除测试。 */
    cfg_sched = valid_sched;
    cfg_sched.low = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.high = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.kp_low = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.kp_high = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.ki_low = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.ki_high = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.low = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.high = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.high = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.kp_low = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.kp_low = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.kp_high = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.kp_high = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.ki_low = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.ki_low = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.ki_high = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    cfg_sched = valid_sched;
    cfg_sched.ki_high = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_gainsched_init_f32(&instance_sched, &cfg_sched));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_gainsched_init_f32(&instance_sched, &valid_sched));
    /* FF 独立参数逐项排除测试。 */
    cfg_ff = valid_ff;
    cfg_ff.gain_ref = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.gain_vel = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.gain_acc = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.bias = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.out_min = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.out_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.gain_ref = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.gain_ref = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.gain_vel = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.gain_vel = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.gain_acc = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.gain_acc = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.bias = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.bias = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.out_min = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.out_max = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    cfg_ff = valid_ff;
    cfg_ff.out_max = -3.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ff_init_f32(&instance_ff, &cfg_ff));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ff_init_f32(&instance_ff, &valid_ff));
    /* ADRC 独立参数逐项排除测试。 */
    cfg_adrc = valid_adrc;
    cfg_adrc.ts = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.b0 = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.omega = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.kp = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.out_min = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.out_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.ts = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.ts = 0.2f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.b0 = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.b0 = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.omega = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.omega = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.omega = 50.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.kp = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.kp = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.kp = 100.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.out_min = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.out_max = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    cfg_adrc = valid_adrc;
    cfg_adrc.out_max = -3.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adrc_init_f32(&instance_adrc, &cfg_adrc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adrc_init_f32(&instance_adrc, &valid_adrc));
    /* REP 独立参数逐项排除测试。 */
    cfg_rep = valid_rep;
    cfg_rep.learning = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.leak = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.out_min = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.out_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.learning = -0.1f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.learning = 1.1f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.leak = -0.1f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.leak = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.out_min = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.out_max = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    cfg_rep = valid_rep;
    cfg_rep.out_max = -2.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_repetitive_init_f32(&instance_rep, &cfg_rep));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_repetitive_init_f32(&instance_rep, &valid_rep));
    /* DEAD 独立参数逐项排除测试。 */
    cfg_dead = valid_dead;
    cfg_dead.a = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.b = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.out_min = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.out_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.a = -2.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.a = 2.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.b = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.b = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.b = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.out_min = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.out_max = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    cfg_dead = valid_dead;
    cfg_dead.out_max = -3.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_deadbeat_init_f32(&instance_dead, &cfg_dead));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_deadbeat_init_f32(&instance_dead, &valid_dead));
    /* SMC 独立参数逐项排除测试。 */
    cfg_smc = valid_smc;
    cfg_smc.ts = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.lambda = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.k_linear = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.k_switch = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.phi = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.out_min = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.out_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.ts = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.ts = 0.2f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.lambda = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.lambda = 101.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.k_linear = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.k_linear = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.k_switch = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.k_switch = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.phi = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.phi = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.out_min = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.out_max = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    cfg_smc = valid_smc;
    cfg_smc.out_max = -2.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_smc_init_f32(&instance_smc, &cfg_smc));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_smc_init_f32(&instance_smc, &valid_smc));
    /* CURVE 独立参数逐项排除测试。 */
    cfg_curve = valid_curve;
    cfg_curve.ts = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.v_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.a_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.jerk_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.ts = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.ts = 0.2f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.v_max = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.v_max = 1001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.a_max = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.a_max = 1001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.jerk_max = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    cfg_curve = valid_curve;
    cfg_curve.jerk_max = 1001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_scurve_init_f32(&instance_curve, &cfg_curve));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scurve_init_f32(&instance_curve, &valid_curve));
}

static void test_pr_ramp_sine_all_guard_edges(void)
{
    dpc_pr_bank_cfg_f32_t bank_cfg = {0};
    bank_cfg.ts = 0.001f;
    bank_cfg.kp = 0.5f;
    bank_cfg.fundamental = 100.0f;
    bank_cfg.out_min = -1.0f;
    bank_cfg.out_max = 1.0f;
    bank_cfg.count = 1u;
    bank_cfg.harmonic[0].kr = 1.0f;
    bank_cfg.harmonic[0].bandwidth = 10.0f;
    bank_cfg.harmonic[0].order = 1u;
    const dpc_pr_bank_cfg_f32_t valid_bank = bank_cfg;
    dpc_pr_bank_f32_t bank;
    dpc_sinegen_f32_t sine;
    dpc_ramp_f32_t ramp;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_bank_init_f32(&bank, &valid_bank));
    bank_cfg = valid_bank;
    bank_cfg.ts = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.kp = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.fundamental = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.out_min = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.out_max = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.kp = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.kp = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.fundamental = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.fundamental = 50001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.out_min = -1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.out_max = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.out_min = 2.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.count = 5u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.harmonic[0].kr = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.harmonic[0].bandwidth = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.harmonic[0].order = 9u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.harmonic[0].kr = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.harmonic[0].kr = 1000001.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.harmonic[0].bandwidth = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.harmonic[0].bandwidth = 101.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    bank_cfg = valid_bank;
    bank_cfg.ts = 0.01f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_pr_bank_init_f32(&bank, &bank_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pr_bank_init_f32(&bank, &valid_bank));
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, 1.0f, dpc_pr_bank_run_f32(&bank, 100.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, -1.0f, dpc_pr_bank_run_f32(&bank, -100.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
        dpc_sinegen_init_f32(&sine, DPC_TEST_NAN_F32, 0.001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
        dpc_sinegen_init_f32(&sine, 1.0f, DPC_TEST_NAN_F32, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
        dpc_sinegen_init_f32(&sine, 1.0f, 0.001f, DPC_TEST_NAN_F32, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
        dpc_sinegen_init_f32(&sine, 1.0f, 0.001f, 1.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_sinegen_init_f32(&sine, 1.0f, 1.1f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_sinegen_init_f32(&sine, 1.0f, 0.001f, 1000001.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_sinegen_init_f32(&sine, 1.0f, 0.001f, 1.0f, -1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_sinegen_init_f32(&sine, 1.0f, 0.001f, 1.0f, 1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_sinegen_init_f32(&sine, -100001.0f, 0.000001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_sinegen_init_f32(&sine, 100001.0f, 0.000001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_sinegen_init_f32(&sine, -1000.0f, 0.001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sinegen_init_f32(&sine, 25.0f, 0.001f, 1.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_sinegen_reset_f32(&sine, 6.283186f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sinegen_reset_f32(&sine, 6.0f));
    (void)dpc_sinegen_run_f32(&sine);
    TEST_ASSERT_TRUE(sine.phase < 6.283186f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ramp_init_f32(&ramp, 1.0f, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
        dpc_ramp_set_rate_f32(&ramp, DPC_TEST_NAN_F32, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
        dpc_ramp_set_rate_f32(&ramp, 1.0f, DPC_TEST_NAN_F32, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
        dpc_ramp_set_rate_f32(&ramp, 1.0f, 1.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_ramp_set_rate_f32(&ramp, 1.0f, -1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_ramp_set_rate_f32(&ramp, 1000001.0f, 1.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_ramp_set_rate_f32(&ramp, 1.0f, 1000001.0f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
        dpc_ramp_set_rate_f32(&ramp, 1.0f, 1.0f, 1000001.0f));
}

#if DPC_CFG_ENABLE_F64
static void test_b4_double_precision_golden(void)
{
    const dpc_pid_cfg_f64_t pid_cfg = {2.0, 1.0, 0.2, 0.5, 0.1, 0.2, -2.0, 2.0};
    const dpc_pi_cfg_f64_t pi_cfg = {1.5, 0.5, 0.1, -1.0, 1.0};
    const dpc_ff_cfg_f64_t ff_cfg = {1.0, 0.5, 0.25, 0.1, -1.0, 1.0};
    const dpc_repetitive_cfg_f64_t rep_cfg = {0.2, 0.5, -1.0, 1.0, 4u};
    const dpc_smc_cfg_f64_t smc_cfg = {0.1, 0.2, 0.5, 0.3, 0.5, -1.0, 1.0};
    const dpc_deadbeat_cfg_f64_t dead_cfg = {0.5, 0.25, -2.0, 2.0};
    const dpc_scurve_cfg_f64_t curve_cfg = {0.1, 1.0, 2.0, 10.0};
    const dpc_2p2z_cfg_f64_t p2_cfg = {{0.5, 0.25, 0.1}, {-0.5, 0.1}, -1.0, 1.0};
    const dpc_3p3z_cfg_f64_t p3_cfg = {{0.25, 0.125, 0.0625, 0.03125},
                                       {-0.4, 0.1, -0.02}, -1.0, 1.0};
    dpc_pid_f64_t pid;
    dpc_pi_adv_f64_t pi;
    dpc_ff_f64_t ff;
    dpc_repetitive_f64_t rep;
    dpc_smc_f64_t smc;
    dpc_deadbeat_f64_t dead;
    dpc_sinegen_f64_t sine;
    dpc_scurve_f64_t curve;
    dpc_2p2z_f64_t p2;
    dpc_3p3z_f64_t p3;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pid_init_f64(&pid, &pid_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_adv_init_f64(&pi, &pi_cfg, DPC_PI_AW_BACKCALC, 0.5));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ff_init_f64(&ff, &ff_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_repetitive_init_f64(&rep, &rep_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_smc_init_f64(&smc, &smc_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_deadbeat_init_f64(&dead, &dead_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_sinegen_init_f64(&sine, 25.0, 0.001, 2.0, 0.1));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scurve_init_f64(&curve, &curve_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_2p2z_init_f64(&p2, &p2_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_3p3z_init_f64(&p3, &p3_cfg));
    for (uint16_t i = 0u; i < 12u; ++i)
    {
        const dpc_f64_t ref = dpc_b4_ref_f64[i];
        const dpc_f64_t meas = dpc_b4_meas_f64[i];
        const dpc_f64_t error = ref - meas;
        const dpc_f64_t goal = (i < 6u) ? 1.0 : -0.5;
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_pid_f64[i], dpc_pid_run_f64(&pid, ref, meas));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_pi_backcalc_f64[i], dpc_pi_adv_run_f64(&pi, error));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_ff_f64[i], dpc_ff_run_f64(&ff, ref, meas, error));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_repetitive_f64[i], dpc_repetitive_run_f64(&rep, error));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_smc_f64[i], dpc_smc_run_f64(&smc, error));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_deadbeat_f64[i], dpc_deadbeat_run_f64(&dead, ref, meas));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_sinegen_f64[i], dpc_sinegen_run_f64(&sine));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_scurve_f64[i], dpc_scurve_run_f64(&curve, goal));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_p2z_f64[i], dpc_2p2z_run_f64(&p2, error));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b4_p3z_f64[i], dpc_3p3z_run_f64(&p3, error));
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
    RUN_TEST(test_pid_and_advanced_pi_golden);
    RUN_TEST(test_compensator_and_pr_notch_golden);
    RUN_TEST(test_ff_gainsched_adrc_deadbeat_golden);
    RUN_TEST(test_smc_repetitive_sine_scurve_golden);
    RUN_TEST(test_legacy_extension_tracking);
    RUN_TEST(test_pi_pid_freeze_and_bumpless);
    RUN_TEST(test_pi_pid_and_feedforward_invalid);
    RUN_TEST(test_model_and_memory_controls_invalid);
    RUN_TEST(test_reference_and_pr_invalid);
    RUN_TEST(test_b4_each_initialization_parameter_guard);
    RUN_TEST(test_pr_ramp_sine_all_guard_edges);
#if DPC_CFG_ENABLE_F64
    RUN_TEST(test_b4_double_precision_golden);
#endif
    return UNITY_END();
}
