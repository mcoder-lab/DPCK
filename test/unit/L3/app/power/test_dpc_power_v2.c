/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_power_v2.c
 *  @brief L3 新增 4 拓扑（全桥 LLC / 同步 Boost / 双向 CLLC / 三相双向 AFE）单元测试与物理闭环仿真。
 */
#include "dpck.h"
#include "dpc_test_fp.h"
#include "unity.h"
#include <math.h>
#include <stddef.h>

void setUp(void)
{
}

void tearDown(void)
{
}

/* ========================== 1. APP_LLC_FB 全桥 LLC 测试 ========================== */

static dpc_llc_fb_cfg_f32_t make_llc_fb_cfg(uint32_t enable_hb)
{
    dpc_llc_fb_cfg_f32_t cfg = {0};
    cfg.voltage.kp           = 0.04f;
    cfg.voltage.ki           = 60.0f;
    cfg.voltage.ts           = 50.0e-6f;
    cfg.voltage.out_min      = 0.0f;
    cfg.voltage.out_max      = 1.0f;

    cfg.frequency.ts         = 50.0e-6f;
    cfg.frequency.freq_min   = 75000.0f;
    cfg.frequency.freq_max   = 180000.0f;
    cfg.frequency.initial    = 180000.0f;
    cfg.frequency.slew       = 4.0e6f;

    cfg.burst.enter_off      = 0.03f;
    cfg.burst.exit_on        = 0.08f;
    cfg.burst.min_on         = 4u;
    cfg.burst.min_off        = 4u;

    cfg.slew                 = 4000.0f;
    cfg.v_in_min             = 320.0f;
    cfg.v_in_max             = 460.0f;
    cfg.v_out_min            = 0.0f;
    cfg.v_out_trip           = 60.0f;
    cfg.current_trip         = 35.0f;
    cfg.inductive_floor      = 70000.0f;
    cfg.psm_split            = 0.25f;
    cfg.psm_min              = 0.10f;
    cfg.ss_phase_slew        = 500.0f;
    cfg.sr_enable_load       = 0.20f;
    cfg.sr_disable_load      = 0.12f;
    cfg.enable_hb_switch     = enable_hb;
    cfg.hb_enter_psm         = 0.60f;
    cfg.hb_exit_freq         = 95000.0f;
    cfg.hb_debounce_ticks    = 10u;
    return cfg;
}

static void test_llc_fb_validation_and_safety(void)
{
    dpc_llc_fb_f32_t     llc;
    dpc_llc_fb_cfg_f32_t cfg = make_llc_fb_cfg(1u);
    dpc_llc_fb_out_f32_t out;

    TEST_ASSERT_EQUAL_UINT32(DPC_ERR_PARAM, dpc_llc_fb_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_UINT32(DPC_ERR_PARAM, dpc_llc_fb_init_f32(&llc, NULL));

    /* 感性区违例：freq_min < inductive_floor 必须拒绝。 */
    cfg.frequency.freq_min = 65000.0f;
    TEST_ASSERT_EQUAL_UINT32(DPC_ERR_RANGE, dpc_llc_fb_init_f32(&llc, &cfg));

    /* 非法增益上限拒绝。 */
    cfg            = make_llc_fb_cfg(0u);
    cfg.voltage.kp = 2.0e6f;
    TEST_ASSERT_EQUAL_UINT32(DPC_ERR_RANGE, dpc_llc_fb_init_f32(&llc, &cfg));

    cfg = make_llc_fb_cfg(0u);
    TEST_ASSERT_EQUAL_UINT32(DPC_OK, dpc_llc_fb_init_f32(&llc, &cfg));

    /* NULL 或 enable==2 必须故障锁存且保持 armed=1，直至观测 enable==0 才能清故障。 */
    dpc_llc_fb_fast_step_f32(&llc, NULL, &out);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    TEST_ASSERT_EQUAL_UINT32(DPC_ERR_STATE, dpc_llc_fb_clear_f32(&llc));

    dpc_llc_fb_in_f32_t in = {0};
    in.enable              = 2u;
    dpc_llc_fb_fast_step_f32(&llc, &in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_ERR_STATE, dpc_llc_fb_clear_f32(&llc));

    in.enable = 0u;
    dpc_llc_fb_fast_step_f32(&llc, &in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_OK, dpc_llc_fb_clear_f32(&llc));
}

static void test_llc_fb_closed_loop_modes(void)
{
    dpc_llc_fb_f32_t     llc;
    dpc_llc_fb_cfg_f32_t cfg = make_llc_fb_cfg(1u);
    dpc_llc_fb_in_f32_t  in  = {0};
    dpc_llc_fb_out_f32_t out = {0};

    TEST_ASSERT_EQUAL_UINT32(DPC_OK, dpc_llc_fb_init_f32(&llc, &cfg));

    /* 简化物理谐振腔增益模型：v_target = (Vin / n) * bridge_scale * phase_shift * M(f)。 */
    dpc_f32_t vout          = 12.0f;
    uint32_t  saw_softstart = 0u;
    uint32_t  saw_pfm       = 0u;
    uint32_t  saw_sr        = 0u;
    in.vin                  = 400.0f;
    in.reference            = 48.0f;
    in.load_norm            = 0.50f;
    in.sample_valid         = 1u;
    in.interlock_ok         = 1u;
    in.enable               = 1u;

    for (uint32_t k = 0u; k < 1500u; ++k)
    {
        in.vout       = vout;
        in.resonant_i = 6.0f;
        dpc_llc_fb_fast_step_f32(&llc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        if (out.mode == DPC_LLC_FB_MODE_SOFTSTART)
        {
            saw_softstart = 1u;
            TEST_ASSERT_EQUAL_UINT32(0u, out.sr_enable);
        }
        if (out.mode == DPC_LLC_FB_MODE_PFM)
        {
            saw_pfm = 1u;
        }
        if (out.sr_enable == 1u)
        {
            saw_sr = 1u;
        }
        if (out.pwm_enable != 0u)
        {
            const dpc_f32_t b_scale = (out.bridge_mode == DPC_LLC_FB_BRIDGE_FULL) ? 1.0f : 0.5f;
            const dpc_f32_t f_norm  = out.frequency / 100000.0f;
            const dpc_f32_t gain    = 1.18f / (0.35f + 0.83f * f_norm);
            const dpc_f32_t v_eq    = (in.vin / 8.0f) * b_scale * out.phase_shift * gain;
            vout += 0.08f * (v_eq - vout);
        }
    }
    TEST_ASSERT_EQUAL_UINT32(1u, saw_softstart);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_pfm);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_sr);
    TEST_ASSERT_FLOAT_WITHIN(0.8f, 48.0f, vout);

    /* 高母线 + 宽降压输出电压工况：验证切入 PSM 并进一步触发半桥切模，随后升压切回全桥。 */
    in.vin           = 450.0f;
    in.reference     = 20.0f;
    uint32_t saw_psm = 0u;
    uint32_t saw_hb  = 0u;
    for (uint32_t k = 0u; k < 2000u; ++k)
    {
        in.vout = vout;
        dpc_llc_fb_fast_step_f32(&llc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        if (out.mode == DPC_LLC_FB_MODE_PSM)
        {
            saw_psm = 1u;
        }
        if (out.mode == DPC_LLC_FB_MODE_HALF_BRIDGE)
        {
            saw_hb = 1u;
        }
        if (out.pwm_enable != 0u)
        {
            const dpc_f32_t b_scale = (out.bridge_mode == DPC_LLC_FB_BRIDGE_FULL) ? 1.0f : 0.5f;
            const dpc_f32_t f_norm  = out.frequency / 100000.0f;
            const dpc_f32_t gain    = 1.18f / (0.35f + 0.83f * f_norm);
            const dpc_f32_t v_eq    = (in.vin / 8.0f) * b_scale * out.phase_shift * gain;
            vout += 0.08f * (v_eq - vout);
        }
    }
    TEST_ASSERT_EQUAL_UINT32(1u, saw_psm);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_hb);
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 20.0f, vout);

    /* 恢复高输出电压给定：验证从半桥自动退出并切回全桥 PFM。 */
    in.reference = 48.0f;
    for (uint32_t k = 0u; k < 2000u; ++k)
    {
        in.vout = vout;
        dpc_llc_fb_fast_step_f32(&llc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        if (out.pwm_enable != 0u)
        {
            const dpc_f32_t b_scale = (out.bridge_mode == DPC_LLC_FB_BRIDGE_FULL) ? 1.0f : 0.5f;
            const dpc_f32_t f_norm  = out.frequency / 100000.0f;
            const dpc_f32_t gain    = 1.18f / (0.35f + 0.83f * f_norm);
            const dpc_f32_t v_eq    = (in.vin / 8.0f) * b_scale * out.phase_shift * gain;
            vout += 0.08f * (v_eq - vout);
        }
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_LLC_FB_BRIDGE_FULL, out.bridge_mode);
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 48.0f, vout);

    /* 极轻载进入 Burst 休眠：必须封波并关闭 SR。 */
    in.load_norm = 0.01f;
    for (uint32_t k = 0u; k < 20u; ++k)
    {
        in.vout = vout;
        dpc_llc_fb_fast_step_f32(&llc, &in, &out);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_LLC_FB_MODE_BURST, out.mode);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    TEST_ASSERT_EQUAL_UINT32(0u, out.sr_enable);
}

/* ========================== 2. APP_BOOST 同步升压测试 ========================== */

static dpc_boost_cfg_f32_t make_boost_cfg(void)
{
    dpc_boost_cfg_f32_t cfg = {0};
    cfg.ts                  = 20.0e-6f;
    cfg.slew                = 3000.0f;
    cfg.v_in_min            = 10.0f;
    cfg.v_in_max            = 40.0f;
    cfg.v_out_trip          = 65.0f;
    cfg.current_trip        = 30.0f;
    cfg.duty_min            = 0.02f;
    cfg.duty_max            = 0.85f;
    cfg.ff_enable           = 1u;

    cfg.outer.kp            = 0.6f;
    cfg.outer.ki            = 120.0f;
    cfg.outer.ts            = cfg.ts;
    cfg.outer.out_min       = 0.0f;
    cfg.outer.out_max       = 20.0f;

    cfg.inner.kp            = 0.04f;
    cfg.inner.ki            = 120.0f;
    cfg.inner.ts            = cfg.ts;
    cfg.inner.out_min       = -0.5f;
    cfg.inner.out_max       = 0.5f;
    return cfg;
}

static void test_boost_closed_loop_and_faults(void)
{
    dpc_boost_f32_t     boost;
    dpc_boost_cfg_f32_t cfg = make_boost_cfg();
    dpc_boost_in_f32_t  in  = {0};
    dpc_boost_out_f32_t out = {0};

    /* RHPZ 占空比上限保护：> 0.92 必须拒绝。 */
    cfg.duty_max = 0.95f;
    TEST_ASSERT_EQUAL_UINT32(DPC_ERR_RANGE, dpc_boost_init_f32(&boost, &cfg));

    cfg = make_boost_cfg();
    TEST_ASSERT_EQUAL_UINT32(DPC_OK, dpc_boost_init_f32(&boost, &cfg));

    /* 平均化 Boost 物理模型：L=150uH, C=470uF, Rload=12 Ohm, Vin=24V -> Vout=48V。 */
    const dpc_f32_t l_val  = 150.0e-6f;
    const dpc_f32_t c_val  = 470.0e-6f;
    const dpc_f32_t r_load = 12.0f;
    dpc_f32_t       il     = 2.0f;
    dpc_f32_t       vout   = 24.0f;

    in.vin          = 24.0f;
    in.reference    = 48.0f;
    in.sample_valid = 1u;
    in.interlock_ok = 1u;
    in.enable       = 1u;

    for (uint32_t k = 0u; k < 2500u; ++k)
    {
        in.vout = vout;
        in.il   = il;
        dpc_boost_fast_step_f32(&boost, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        const dpc_f32_t d_prime = 1.0f - out.duty;
        const dpc_f32_t dil     = (in.vin - d_prime * vout - 0.05f * il) / l_val;
        const dpc_f32_t dv      = (d_prime * il - vout / r_load) / c_val;
        il += cfg.ts * dil;
        vout += cfg.ts * dv;
    }
    TEST_ASSERT_FLOAT_WITHIN(0.6f, 48.0f, vout);
    TEST_ASSERT_FLOAT_WITHIN(0.06f, 0.50f, out.duty);

    /* 过流故障锁存与安全清故障。 */
    in.il = 35.0f;
    dpc_boost_fast_step_f32(&boost, &in, &out);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, out.faults);
    TEST_ASSERT_EQUAL_UINT32(DPC_ERR_STATE, dpc_boost_clear_f32(&boost));

    in.enable = 0u;
    dpc_boost_fast_step_f32(&boost, &in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_OK, dpc_boost_clear_f32(&boost));
}

/* ========================== 3. APP_CLLC 双向 CLLC 测试 ========================== */

static dpc_cllc_cfg_f32_t make_cllc_cfg(void)
{
    dpc_cllc_cfg_f32_t cfg   = {0};
    cfg.voltage.kp           = 0.03f;
    cfg.voltage.ki           = 50.0f;
    cfg.voltage.ts           = 50.0e-6f;
    cfg.voltage.out_min      = 0.0f;
    cfg.voltage.out_max      = 1.0f;

    cfg.frequency.ts         = 50.0e-6f;
    cfg.frequency.freq_min   = 75000.0f;
    cfg.frequency.freq_max   = 180000.0f;
    cfg.frequency.initial    = 180000.0f;
    cfg.frequency.slew       = 4.0e6f;

    cfg.slew                 = 6000.0f;
    cfg.v_pri_min            = 250.0f;
    cfg.v_pri_trip           = 460.0f;
    cfg.v_sec_min            = 30.0f;
    cfg.v_sec_trip           = 62.0f;
    cfg.i_pri_trip           = 30.0f;
    cfg.i_sec_trip           = 120.0f;
    cfg.inductive_floor      = 70000.0f;
    cfg.psm_split            = 0.20f;
    cfg.psm_min              = 0.10f;
    cfg.sr_enable_load       = 0.25f;
    cfg.sr_disable_load      = 0.15f;
    cfg.reversal_dwell_ticks = 12u;
    return cfg;
}

static void test_cllc_bidirectional_and_dead_dwell(void)
{
    dpc_cllc_f32_t     cllc;
    dpc_cllc_cfg_f32_t cfg = make_cllc_cfg();
    dpc_cllc_in_f32_t  in  = {0};
    dpc_cllc_out_f32_t out = {0};

    TEST_ASSERT_EQUAL_UINT32(DPC_OK, dpc_cllc_init_f32(&cllc, &cfg));

    /* 正向（400V -> 48V）：原边主动发波 + 副边 SR 开启。 */
    dpc_f32_t v_sec = 42.0f;
    dpc_f32_t v_pri = 400.0f;
    in.load_norm    = 0.50f;
    in.direction    = DPC_CLLC_DIR_FORWARD;
    in.reference    = 48.0f;
    in.sample_valid = 1u;
    in.interlock_ok = 1u;
    in.enable       = 1u;

    for (uint32_t k = 0u; k < 1200u; ++k)
    {
        in.v_pri = v_pri;
        in.v_sec = v_sec;
        in.i_pri = 5.0f;
        in.i_sec = 40.0f;
        dpc_cllc_fast_step_f32(&cllc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(DPC_CLLC_STATE_FORWARD, out.state);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pri_pwm_en);
        TEST_ASSERT_EQUAL_UINT32(0u, out.sec_pwm_en);
        TEST_ASSERT_EQUAL_UINT32(0u, out.pri_sr_enable);
        TEST_ASSERT_EQUAL_UINT32(1u, out.sec_sr_enable);
        const dpc_f32_t f_norm = out.frequency / 100000.0f;
        const dpc_f32_t gain   = 1.20f / (0.35f + 0.85f * f_norm);
        const dpc_f32_t v_eq   = (v_pri / 8.0f) * out.phase_shift * gain;
        v_sec += 0.08f * (v_eq - v_sec);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.8f, 48.0f, v_sec);

    /* 方向反转为反向（48V -> 400V）：必须经过精确 reversal_dwell_ticks 拍全封波消磁驻留。 */
    in.direction         = DPC_CLLC_DIR_REVERSE;
    in.reference         = 400.0f;
    v_pri                = 360.0f;
    uint32_t dwell_ticks = 0u;
    for (uint32_t k = 0u; k < 1200u; ++k)
    {
        in.v_pri = v_pri;
        in.v_sec = v_sec;
        dpc_cllc_fast_step_f32(&cllc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        if (out.state == DPC_CLLC_STATE_DEAD_DWELL)
        {
            ++dwell_ticks;
            TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
            TEST_ASSERT_EQUAL_UINT32(0u, out.pri_pwm_en);
            TEST_ASSERT_EQUAL_UINT32(0u, out.sec_pwm_en);
            TEST_ASSERT_EQUAL_UINT32(0u, out.pri_sr_enable);
            TEST_ASSERT_EQUAL_UINT32(0u, out.sec_sr_enable);
        }
        else
        {
            TEST_ASSERT_EQUAL_UINT32(DPC_CLLC_STATE_REVERSE, out.state);
            TEST_ASSERT_EQUAL_UINT32(0u, out.pri_pwm_en);
            TEST_ASSERT_EQUAL_UINT32(1u, out.sec_pwm_en);
            TEST_ASSERT_EQUAL_UINT32(1u, out.pri_sr_enable);
            TEST_ASSERT_EQUAL_UINT32(0u, out.sec_sr_enable);
            const dpc_f32_t f_norm = out.frequency / 100000.0f;
            const dpc_f32_t gain   = 1.20f / (0.35f + 0.85f * f_norm);
            const dpc_f32_t v_eq   = (v_sec * 8.0f) * out.phase_shift * gain;
            v_pri += 0.08f * (v_eq - v_pri);
        }
    }
    TEST_ASSERT_EQUAL_UINT32(cfg.reversal_dwell_ticks, dwell_ticks);
    TEST_ASSERT_FLOAT_WITHIN(5.0f, 400.0f, v_pri);
}

/* ========================== 4. APP_AFE_3PH 三相双向 AFE 测试 ========================== */

static dpc_afe_3ph_cfg_f32_t make_afe_cfg(void)
{
    dpc_afe_3ph_cfg_f32_t cfg = {0};
    cfg.ts                    = 100.0e-6f;
    cfg.grid_nominal          = 311.1f;
    cfg.grid_min              = 220.0f;
    cfg.grid_max              = 390.0f;
    cfg.bus_min               = 580.0f;
    cfg.bus_trip              = 850.0f;
    cfg.current_limit_rect    = 40.0f;
    cfg.current_limit_regen   = 40.0f;
    cfg.iq_limit              = 15.0f;
    cfg.current_trip          = 60.0f;
    cfg.v_ref_slew            = 1500.0f;
    cfg.line_l                = 3.0e-3f;
    cfg.duty_guard            = 0.02f;
    cfg.lock_tol              = 0.05f;
    cfg.lock_samples          = 30u;

    cfg.pll.kp                = 120.0f;
    cfg.pll.ki                = 2400.0f;
    cfg.pll.omega_nom         = 2.0f * DPC_PI_F32 * 50.0f;
    cfg.pll.omega_min         = 2.0f * DPC_PI_F32 * 40.0f;
    cfg.pll.omega_max         = 2.0f * DPC_PI_F32 * 60.0f;
    cfg.pll.ts                = cfg.ts;

    cfg.vbus_pi.kp            = 0.35f;
    cfg.vbus_pi.ki            = 12.0f;
    cfg.vbus_pi.ts            = cfg.ts;
    cfg.vbus_pi.out_min       = -40.0f;
    cfg.vbus_pi.out_max       = 40.0f;

    cfg.id_pi.kp              = 12.0f;
    cfg.id_pi.ki              = 300.0f;
    cfg.id_pi.ts              = cfg.ts;
    cfg.id_pi.out_min         = -400.0f;
    cfg.id_pi.out_max         = 400.0f;

    cfg.iq_pi.kp              = 12.0f;
    cfg.iq_pi.ki              = 300.0f;
    cfg.iq_pi.ts              = cfg.ts;
    cfg.iq_pi.out_min         = -400.0f;
    cfg.iq_pi.out_max         = 400.0f;
    return cfg;
}

static void test_afe_3ph_rectify_and_regen(void)
{
    dpc_afe_3ph_f32_t     afe;
    dpc_afe_3ph_cfg_f32_t cfg = make_afe_cfg();
    dpc_afe_3ph_in_f32_t  in  = {0};
    dpc_afe_3ph_out_f32_t out = {0};

    TEST_ASSERT_EQUAL_UINT32(DPC_OK, dpc_afe_3ph_init_f32(&afe, &cfg));

    /* 三相两电平 AFE 物理仿真：220Vrms/50Hz 电网, L=3mH, R=0.15Ohm, Cdc=2200uF, Vdc_ref=700V。 */
    const dpc_f32_t omega_g = 2.0f * DPC_PI_F32 * 50.0f;
    const dpc_f32_t r_line  = 0.15f;
    const dpc_f32_t c_dc    = 2200.0e-6f;
    dpc_f32_t       theta   = 0.0f;
    dpc_f32_t       v_dc    = 640.0f;
    dpc_abc_f32_t   i_abc   = {0.0f, 0.0f, 0.0f};

    in.v_dc_ref     = 700.0f;
    in.iq_ref       = 0.0f;
    in.sample_valid = 1u;
    in.grid_valid   = 1u;
    in.interlock_ok = 1u;
    in.enable       = 1u;

    uint32_t saw_rect  = 0u;
    uint32_t saw_regen = 0u;

    for (uint32_t k = 0u; k < 4500u; ++k)
    {
        /* 前 2250 拍：直流侧阻性带载（整流吸收功率）；后 2250 拍：直流侧再生倒灌电流（回馈电网）。 */
        const dpc_f32_t i_dc_load = (k < 2250u) ? 8.0f : -8.0f;
        in.grid_v.a               = cfg.grid_nominal * cosf(theta);
        in.grid_v.b               = cfg.grid_nominal * cosf(theta - (2.0f * DPC_PI_F32 / 3.0f));
        in.grid_v.c               = cfg.grid_nominal * cosf(theta + (2.0f * DPC_PI_F32 / 3.0f));
        in.current                = i_abc;
        in.v_dc                   = v_dc;

        dpc_afe_3ph_fast_step_f32(&afe, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        if (out.pwm_enable != 0u)
        {
            const dpc_f32_t d_avg = (out.duty_abc.a + out.duty_abc.b + out.duty_abc.c) / 3.0f;
            const dpc_f32_t vra   = (out.duty_abc.a - d_avg) * v_dc;
            const dpc_f32_t vrb   = (out.duty_abc.b - d_avg) * v_dc;
            const dpc_f32_t vrc   = (out.duty_abc.c - d_avg) * v_dc;
            i_abc.a += (cfg.ts / cfg.line_l) * (in.grid_v.a - vra - r_line * i_abc.a);
            i_abc.b += (cfg.ts / cfg.line_l) * (in.grid_v.b - vrb - r_line * i_abc.b);
            i_abc.c += (cfg.ts / cfg.line_l) * (in.grid_v.c - vrc - r_line * i_abc.c);
            const dpc_f32_t i_dc_conv = out.duty_abc.a * i_abc.a + out.duty_abc.b * i_abc.b +
                                        out.duty_abc.c * i_abc.c;
            v_dc += (cfg.ts / c_dc) * (i_dc_conv - i_dc_load);

            if ((k > 1500u) && (k < 2200u) && (out.active_p > 1000.0f) && (out.regen_active == 0u))
            {
                saw_rect = 1u;
            }
            if ((k > 3800u) && (out.active_p < -1000.0f) && (out.regen_active == 1u))
            {
                saw_regen = 1u;
            }
        }
        theta += omega_g * cfg.ts;
        if (theta >= DPC_TWO_PI_F32)
        {
            theta -= DPC_TWO_PI_F32;
        }
    }

    TEST_ASSERT_EQUAL_UINT32(1u, out.locked);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_rect);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_regen);
    TEST_ASSERT_FLOAT_WITHIN(15.0f, 700.0f, v_dc);

    /* 过流保护触发验证。 */
    in.current.a = 70.0f;
    dpc_afe_3ph_fast_step_f32(&afe, &in, &out);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, out.faults);
}

int main(void)
{
    dpc_test_enable_fp_traps();
    UNITY_BEGIN();
    RUN_TEST(test_llc_fb_validation_and_safety);
    RUN_TEST(test_llc_fb_closed_loop_modes);
    RUN_TEST(test_boost_closed_loop_and_faults);
    RUN_TEST(test_cllc_bidirectional_and_dead_dwell);
    RUN_TEST(test_afe_3ph_rectify_and_regen);
    return UNITY_END();
}
