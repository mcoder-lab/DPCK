/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    test_dpc_v21_psu_diag.c
 * @brief   v2.1 核心新增模块（MOD_GLITCH_MAVG / APP_BUCK_CVCC / MOD_DIAG_MAILBOX）单元测试与闭环 SIL 验证。
 */
#include "dpck.h"
#include "dpc_test_fp.h"
#include "unity.h"
#include <stddef.h>
#include <string.h>

void setUp(void)
{
}

void tearDown(void)
{
}

/* ==================== 1. MOD_GLITCH_MAVG 抗毛刺无漂移均值测试 ==================== */

static void test_glitch_mavg_spike_rejection_and_zero_drift(void)
{
    dpc_glitch_mavg_f32_t flt;
    dpc_f32_t             y_out = 0.0f;

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_glitch_mavg_init_f32(NULL, 8u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_glitch_mavg_init_f32(&flt, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_glitch_mavg_init_f32(&flt, DPC_GLITCH_MAVG_MAX_LEN + 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_glitch_mavg_reset_f32(NULL, 0.0f, 1u));

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_glitch_mavg_init_f32(&flt, 8u));
    for (uint32_t k = 0u; k < 16u; ++k)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_glitch_mavg_run_f32(&flt, 24.0f, &y_out));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 24.0f, y_out);
    }

    /* 注入单拍巨幅开关换流毛刺（+500 V），三点中值级必须将其 100% 剔除。 */
    const dpc_f32_t y_spike = dpc_glitch_mavg_step_inline_f32(&flt, 524.0f);
    const dpc_f32_t y_after = dpc_glitch_mavg_step_inline_f32(&flt, 24.0f);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 24.0f, y_spike);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 24.0f, y_after);

    /* 阶跃响应：12 V -> 36 V 在窗长 + 中值延迟拍内精确收敛。 */
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_glitch_mavg_reset_f32(&flt, 12.0f, 1u));
    dpc_f32_t y_step = 0.0f;
    for (uint32_t k = 0u; k < 12u; ++k)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_glitch_mavg_run_f32(&flt, 36.0f, &y_step));
    }
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 36.0f, y_step);

    /* 20000 拍高频交变长跑：直接展开求和保证零累积截断漂移。 */
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_glitch_mavg_init_f32(&flt, 15u));
    for (uint32_t k = 0u; k < 20000u; ++k)
    {
        const dpc_f32_t ripple = ((k & 1u) != 0u) ? 0.5f : -0.5f;
        (void)dpc_glitch_mavg_step_inline_f32(&flt, 48.0f + ripple);
    }
    for (uint32_t k = 0u; k < 20u; ++k)
    {
        y_step = dpc_glitch_mavg_step_inline_f32(&flt, 48.0f);
    }
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 48.0f, y_step);

#if DPC_CFG_ENABLE_F64
    dpc_glitch_mavg_f64_t flt64;
    dpc_f64_t             y64 = 0.0;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_glitch_mavg_init_f64(&flt64, 8u));
    for (uint32_t k = 0u; k < 12u; ++k)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_glitch_mavg_run_f64(&flt64, 24.125, &y64));
    }
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, 24.125, dpc_glitch_mavg_step_inline_f64(&flt64, -999.0));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, 24.125, dpc_glitch_mavg_step_inline_f64(&flt64, 24.125));
#endif
}

/* ==================== 2. APP_BUCK_CVCC 参数校验与故障联锁测试 ==================== */

static dpc_buck_cvcc_cfg_f32_t make_psu_cfg(void)
{
    dpc_buck_cvcc_cfg_f32_t cfg;
    (void)memset(&cfg, 0, sizeof(cfg));
    cfg.phase_count    = 3u;
    cfg.ts             = 2.0e-5f;
    cfg.v_slew         = 1000.0f;
    cfg.i_slew         = 2500.0f;
    cfg.duty_max       = 0.96f;
    cfg.v_in_min       = 48.0f;
    cfg.v_in_max       = 60.0f;
    cfg.v_out_trip     = 59.0f;
    cfg.i_out_trip     = 50.0f;
    cfg.i_phase_trip   = 46.0f;
    cfg.i_reverse_trip = 5.0f;
    cfg.outer_v        = (dpc_pi_cfg_f32_t){5.0f, 6000.0f, 2.0e-5f, 0.0f, 45.0f};
    cfg.outer_i        = (dpc_pi_cfg_f32_t){0.8f, 4000.0f, 2.0e-5f, 0.0f, 45.0f};
    cfg.inner          = (dpc_pi_cfg_f32_t){0.022f, 55.0f, 2.0e-5f, 0.0f, 0.96f};
    return cfg;
}

static void test_buck_cvcc_validation_and_fault_interlocks(void)
{
    dpc_buck_cvcc_f32_t     psu;
    dpc_buck_cvcc_cfg_f32_t cfg = make_psu_cfg();

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_buck_cvcc_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_buck_cvcc_init_f32(&psu, NULL));

    cfg.phase_count = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_buck_cvcc_init_f32(&psu, &cfg));
    cfg             = make_psu_cfg();
    cfg.phase_count = 5u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_buck_cvcc_init_f32(&psu, &cfg));
    cfg          = make_psu_cfg();
    cfg.v_in_min = 62.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_buck_cvcc_init_f32(&psu, &cfg));

    cfg = make_psu_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_cvcc_init_f32(&psu, &cfg));

    dpc_buck_cvcc_in_f32_t  in  = {54.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f, 0.0f}, 24.0f, 15.0f, DPC_BUCK_CVCC_MODE_CV, 1u,
                                   1u};
    dpc_buck_cvcc_out_f32_t out = {0};

    /* 注入单相反向倒灌过流（-6.0 A <= -5.0 A），当拍封波锁存过流故障。 */
    in.i_phase[1] = -6.0f;
    dpc_buck_cvcc_fast_step_f32(&psu, &in, &out);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    TEST_ASSERT_EQUAL_UINT32(DPC_BUCK_CVCC_STATE_FAULT, out.reg_state);
    TEST_ASSERT_TRUE((out.faults & DPC_FAULT_OVERCURRENT) != 0u);

    /* 未经过 enable==0 停机确认前，禁止清除锁存故障或修改仲裁参数。 */
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_buck_cvcc_clear_f32(&psu));

    in.enable     = 0u;
    in.i_phase[1] = 0.0f;
    dpc_buck_cvcc_fast_step_f32(&psu, &in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_cvcc_clear_f32(&psu));
    dpc_buck_cvcc_fast_step_f32(&psu, &in, &out);
    TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
    TEST_ASSERT_EQUAL_UINT32(DPC_BUCK_CVCC_STATE_STOP, out.reg_state);
}

/* ==================== 3. APP_BUCK_CVCC 预偏置软起与 CV<->CC 闭环测试 ==================== */

static void test_buck_cvcc_prebias_scurve_and_cvcc_closed_loop(void)
{
    dpc_buck_cvcc_f32_t           psu;
    const dpc_buck_cvcc_cfg_f32_t cfg  = make_psu_cfg();
    const dpc_buck_cvcc_priority_f32_t prio = {0.05f, 0.05f, 0.01f, 3u, 25u};

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_cvcc_init_f32(&psu, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_cvcc_set_priority_f32(&psu, &prio));
    TEST_ASSERT_EQUAL_INT(DPC_OK,
                          dpc_buck_cvcc_set_startup_profile_f32(&psu, cfg.ts, 0.020f, 1000.0f, 0.020f, 2500.0f));

    dpc_f32_t               v_out   = 3.0f; /* 3.0 V 预偏置输出电容 */
    dpc_f32_t               i_ph[3] = {0.0f, 0.0f, 0.0f};
    dpc_f32_t               r_load  = 12.0f;
    dpc_f32_t               min_iph = 0.0f;
    dpc_f32_t               max_iout_cc = 0.0f;
    dpc_f32_t               max_vout_recovery = 0.0f;
    dpc_buck_cvcc_out_f32_t out     = {0};

    /* 6000 拍 @ 50 kHz (120 ms)：预偏置软起至 24 V -> 1.0 Ohm 重载切 15 A CC -> 卸载无超调回 24 V CV。 */
    for (uint32_t step = 0u; step < 6000u; ++step)
    {
        if (step == 2000u)
        {
            TEST_ASSERT_EQUAL_UINT32(DPC_BUCK_CVCC_STATE_CV, out.reg_state);
            TEST_ASSERT_FLOAT_WITHIN(0.25f, 24.0f, v_out);
            r_load = 1.0f;
        }
        else if (step == 4000u)
        {
            TEST_ASSERT_EQUAL_UINT32(DPC_BUCK_CVCC_STATE_CC, out.reg_state);
            TEST_ASSERT_FLOAT_WITHIN(0.25f, 15.0f, v_out / r_load);
            r_load = 12.0f;
        }

        const dpc_f32_t        i_out = v_out / r_load;
        dpc_buck_cvcc_in_f32_t in    = {
            54.0f, v_out, i_out, {i_ph[0], i_ph[1], i_ph[2], 0.0f}, 24.0f, 15.0f, DPC_BUCK_CVCC_MODE_CV, 1u, 1u,
        };
        dpc_buck_cvcc_fast_step_f32(&psu, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        if (step == 0u)
        {
            /* 首拍占空比必须精确播种于 vout/vin = 3/54 ≈ 0.0556 附近，拒绝零占空比吸流。 */
            TEST_ASSERT_FLOAT_WITHIN(0.02f, 3.0f / 54.0f, out.duty[0]);
        }

        dpc_f32_t i_sum = 0.0f;
        for (uint32_t k = 0u; k < 3u; ++k)
        {
            i_ph[k] += (cfg.ts / 47.0e-6f) * (out.duty[k] * 54.0f - v_out - 0.025f * i_ph[k]);
            if (i_ph[k] < min_iph)
            {
                min_iph = i_ph[k];
            }
            i_sum += i_ph[k];
        }
        v_out += (cfg.ts / 680.0e-6f) * (i_sum - (v_out / r_load));

        if ((step >= 2050u) && (step < 4000u) && ((v_out / r_load) > max_iout_cc))
        {
            max_iout_cc = v_out / r_load;
        }
        if ((step >= 4000u) && (v_out > max_vout_recovery))
        {
            max_vout_recovery = v_out;
        }
    }

    TEST_ASSERT_TRUE(min_iph > -0.35f);
    TEST_ASSERT_TRUE(max_iout_cc < 16.2f);
    TEST_ASSERT_TRUE(max_vout_recovery < 26.0f);
    TEST_ASSERT_EQUAL_UINT32(DPC_BUCK_CVCC_STATE_CV, out.reg_state);
    TEST_ASSERT_FLOAT_WITHIN(0.25f, 24.0f, v_out);
}

/* ==================== 4. MOD_DIAG_MAILBOX 无锁校验与黑匣子录波测试 ==================== */

static void test_diag_mailbox_lockless_snapshot_blackbox_and_scope_cmd(void)
{
    dpc_diag_mailbox_f32_t    mb;
    dpc_scope_f32_t           scope;
    const dpc_scope_cfg_f32_t scfg = {0.0f, 32u, 8u, 1u, 4u, 0u, DPC_SCOPE_TRIG_RISING, 0u};

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_diag_mailbox_init_f32(NULL, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_diag_mailbox_init_f32(&mb, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_diag_mailbox_init_f32(&mb, DPC_DIAG_MAX_CHANNELS + 1u));

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scope_init_f32(&scope, &scfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diag_mailbox_init_f32(&mb, 6u));

    /* 模拟外部仿真器通过内存直写下发在线武装录波命令。 */
    mb.cmd_trig_channel = 1u;
    mb.cmd_decimation   = 1u;
    mb.cmd_trig_level   = 50.0f;
    mb.cmd_scope        = DPC_DIAG_SCOPE_CMD_ARM_RISING;

    dpc_diag_mailbox_in_f32_t in;
    (void)memset(&in, 0, sizeof(in));
    in.channel_count    = 6u;
    in.sys_state        = 2u;
    in.reg_mode         = DPC_BUCK_CVCC_STATE_CV;
    in.pwm_permitted    = 1u;
    in.fast_last_cycles = 480u;
    in.fast_wcet_cycles = 530u;

    for (uint32_t tick = 0u; tick < 12u; ++tick)
    {
        in.fast_seq    = (tick + 1u) * 50u;
        in.channels[0] = 54.0f;
        in.channels[1] = 24.0f;
        in.channels[2] = 10.0f;
        in.channels[3] = 240.0f;
        in.channels[4] = 3.33f;
        in.channels[5] = 0.45f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diag_mailbox_step_f32(&mb, &in, &scope));
    }

    TEST_ASSERT_EQUAL_UINT32(0u, mb.cmd_scope);
    TEST_ASSERT_EQUAL_UINT16(DPC_SCOPE_ARMED, scope.state);

    dpc_diag_mailbox_f32_t copy = mb;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diag_mailbox_verify_snapshot_f32(&copy));

    /* 撕裂帧（奇序号 / 首尾不相等）返回 DPC_ERR_STATE，单比特篡改返回 DPC_ERR_NUMERIC。 */
    copy.seq_begin += 1u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_diag_mailbox_verify_snapshot_f32(&copy));
    copy             = mb;
    copy.channels[1] = 24.5f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC, dpc_diag_mailbox_verify_snapshot_f32(&copy));

    /* 注入故障跳闸边沿：验证黑匣子锁定首拍物理量且自动强制触发预触发录波器直至满帧 COMPLETE。 */
    in.active_faults = DPC_FAULT_OVERCURRENT;
    in.channels[2]   = 52.5f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diag_mailbox_step_f32(&mb, &in, &scope));
    TEST_ASSERT_EQUAL_UINT32(1u, mb.snap_valid);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, mb.snap_fault_code);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 52.5f, mb.snap_channels[2]);

    /* 后续故障帧衰减为 0 A 时，不得覆盖首次故障当拍的黑匣子现场！ */
    for (uint32_t tick = 0u; tick < 30u; ++tick)
    {
        in.channels[2] = 0.0f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diag_mailbox_step_f32(&mb, &in, &scope));
    }
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 52.5f, mb.snap_channels[2]);
    TEST_ASSERT_EQUAL_UINT32(1u, mb.fault_trip_count);
    TEST_ASSERT_EQUAL_UINT16(DPC_SCOPE_COMPLETE, scope.state);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diag_mailbox_verify_snapshot_f32(&mb));

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diag_mailbox_clear_fault_snap_f32(&mb));
    TEST_ASSERT_EQUAL_UINT32(0u, mb.snap_valid);
    TEST_ASSERT_EQUAL_UINT32(1u, mb.fault_trip_count);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_diag_mailbox_verify_snapshot_f32(&mb));
}

int main(void)
{
    dpc_test_enable_fp_traps();
    UNITY_BEGIN();
    RUN_TEST(test_glitch_mavg_spike_rejection_and_zero_drift);
    RUN_TEST(test_buck_cvcc_validation_and_fault_interlocks);
    RUN_TEST(test_buck_cvcc_prebias_scurve_and_cvcc_closed_loop);
    RUN_TEST(test_diag_mailbox_lockless_snapshot_blackbox_and_scope_cmd);
    return UNITY_END();
}
