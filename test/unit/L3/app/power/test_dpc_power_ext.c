/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_power_ext.c
 *  @brief L3 数字电源扩展 5 拓扑（FSBB、多相交错 Buck、PSFB、单相逆变、三相构网 VSG/PCS）闭环与保护测试。
 */
#include "L3/app/power/dcac/dpc_inv_1ph_f32.h"
#include "L3/app/power/dcac/dpc_vsg_pcs_f32.h"
#include "L3/app/power/dcdc/dpc_buck_il_f32.h"
#include "L3/app/power/dcdc/dpc_fsbb_f32.h"
#include "L3/app/power/dcdc/dpc_psfb_f32.h"
#include "dpc_test_fp.h"
#include "dpc_test_nonfinite_f32.h"
#include "unity.h"

#include <math.h>
#include <stddef.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static dpc_fsbb_cfg_f32_t make_fsbb_cfg(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_fsbb_cfg_f32_t cfg = {0};
    cfg.ts                 = ts;
    cfg.slew               = 4800.0f;
    cfg.v_in_min           = 10.0f;
    cfg.v_in_max           = 60.0f;
    cfg.v_out_trip         = 35.0f;
    cfg.current_trip       = 25.0f;
    cfg.duty_min           = 0.02f;
    cfg.duty_buck_max      = 0.96f;
    cfg.duty_boost_max     = 0.75f;
    cfg.blend_band         = 0.08f;
    cfg.outer              = (dpc_pi_cfg_f32_t){0.6f, 600.0f, ts, 0.0f, 20.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.08f, 400.0f, ts, 0.0f, 1.75f};
    return cfg;
}

static void test_fsbb_three_regions_and_faults(void)
{
    dpc_fsbb_f32_t     fsbb;
    dpc_fsbb_cfg_f32_t cfg = make_fsbb_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fsbb_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fsbb_init_f32(&fsbb, NULL));
    cfg.slew = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fsbb_init_f32(&fsbb, &cfg));
    cfg      = make_fsbb_cfg();
    cfg.slew = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fsbb_init_f32(&fsbb, &cfg));

    cfg = make_fsbb_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fsbb_init_f32(&fsbb, &cfg));

    /* 连续扫描三个输入电压区：48V(Buck) -> 24V(Buck-Boost 过渡) -> 16V(Boost)，目标稳压 24V */
    dpc_f32_t          il   = 0.0f;
    dpc_f32_t          vout = 0.0f;
    dpc_fsbb_out_f32_t out  = {0};
    uint32_t           seen_buck = 0u, seen_bb = 0u, seen_boost = 0u;
    const dpc_f32_t    ts = cfg.ts;

    for (uint32_t step = 0u; step < 9000u; ++step)
    {
        dpc_f32_t vin = 48.0f;
        if (step >= 6000u)
        {
            vin = 16.0f;
        }
        else if (step >= 3000u)
        {
            vin = 24.0f;
        }
        const dpc_fsbb_in_f32_t in = {vin, vout, il, 24.0f, 1u, 1u};
        dpc_fsbb_fast_step_f32(&fsbb, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        const dpc_f32_t didt = (out.duty_buck * vin - (1.0f - out.duty_boost) * vout - 0.1f * il) / 47.0e-6f;
        const dpc_f32_t dvdt = ((1.0f - out.duty_boost) * il - vout / 6.0f) / 100.0e-6f;
        il += ts * didt;
        vout += ts * dvdt;

        if ((step == 2999u) && (out.region == DPC_FSBB_REGION_BUCK))
        {
            seen_buck = 1u;
            TEST_ASSERT_FLOAT_WITHIN(0.25f, 24.0f, vout);
            TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, out.duty_boost);
        }
        if ((step >= 3000u) && (step < 6000u) && (out.region == DPC_FSBB_REGION_BUCK_BOOST))
        {
            seen_bb = 1u;
        }
        if (step == 5999u)
        {
            TEST_ASSERT_FLOAT_WITHIN(0.30f, 24.0f, vout);
        }
        if ((step == 8999u) && (out.region == DPC_FSBB_REGION_BOOST))
        {
            seen_boost = 1u;
            TEST_ASSERT_FLOAT_WITHIN(0.30f, 24.0f, vout);
            TEST_ASSERT_TRUE(out.duty_boost > 0.20f);
        }
    }
    TEST_ASSERT_EQUAL_UINT32(1u, seen_buck);
    TEST_ASSERT_EQUAL_UINT32(1u, seen_bb);
    TEST_ASSERT_EQUAL_UINT32(1u, seen_boost);

    /* 故障锁存与停机恢复 */
    const dpc_fsbb_in_f32_t oc_in = {48.0f, 24.0f, 30.0f, 24.0f, 1u, 1u};
    dpc_fsbb_fast_step_f32(&fsbb, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    TEST_ASSERT_TRUE((out.faults & DPC_FAULT_OVERCURRENT) != 0u);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_fsbb_clear_f32(&fsbb));
    const dpc_fsbb_in_f32_t stop_in = {48.0f, 24.0f, 0.0f, 24.0f, 1u, 0u};
    dpc_fsbb_fast_step_f32(&fsbb, &stop_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fsbb_clear_f32(&fsbb));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fsbb_clear_f32(NULL));
    dpc_fsbb_fast_step_f32(NULL, &stop_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_fsbb_fast_step_f32(&fsbb, NULL, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_fsbb_fast_step_f32(&fsbb, &stop_in, NULL);
}

static dpc_buck_il_cfg_f32_t make_buck_il_cfg(void)
{
    const dpc_f32_t       ts  = 10.0e-6f;
    dpc_buck_il_cfg_f32_t cfg = {0};
    cfg.phase_count           = 3u;
    cfg.min_phases            = 1u;
    cfg.shed_dwell_ticks      = 40u;
    cfg.ts                    = ts;
    cfg.slew                  = 4000.0f;
    cfg.v_in_min              = 36.0f;
    cfg.v_in_max              = 60.0f;
    cfg.v_out_trip            = 16.0f;
    cfg.phase_current_trip    = 15.0f;
    cfg.shed_down_per_phase   = 1.5f;
    cfg.shed_up_per_phase     = 3.5f;
    cfg.outer                 = (dpc_pi_cfg_f32_t){6.0f, 6000.0f, ts, 0.0f, 30.0f};
    cfg.inner                 = (dpc_pi_cfg_f32_t){0.08f, 600.0f, ts, 0.0f, 0.90f};
    return cfg;
}

static void test_buck_interleave_sharing_and_shedding(void)
{
    dpc_buck_il_f32_t     b;
    dpc_buck_il_cfg_f32_t cfg = make_buck_il_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_buck_il_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_buck_il_init_f32(&b, NULL));
    cfg.phase_count = 5u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_buck_il_init_f32(&b, &cfg));

    cfg = make_buck_il_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_il_init_f32(&b, &cfg));

    /* 三相寄生电阻故意不对称（0.10 / 0.20 / 0.30 Ohm），验证独立内环实现精确均流 */
    const dpc_f32_t       dcr[3] = {0.10f, 0.20f, 0.30f};
    dpc_f32_t             iph[3] = {0.0f, 0.0f, 0.0f};
    dpc_f32_t             vout   = 0.0f;
    dpc_buck_il_out_f32_t out    = {0};
    const dpc_f32_t       ts     = cfg.ts;

    for (uint32_t step = 0u; step < 9000u; ++step)
    {
        /* 0..3000 重载 12A(3相均流) -> 3000..6000 轻载 1A(切相至1相) -> 6000..9000 重载 12A(加回3相) */
        dpc_f32_t r_load = 1.0f;
        if ((step >= 3000u) && (step < 6000u))
        {
            r_load = 12.0f;
        }
        dpc_buck_il_in_f32_t in = {48.0f, vout, {iph[0], iph[1], iph[2], 0.0f}, 12.0f, 1u, 1u};
        dpc_buck_il_fast_step_f32(&b, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        dpc_f32_t i_sum = 0.0f;
        for (uint32_t k = 0u; k < 3u; ++k)
        {
            if (out.phase_enable[k] != 0u)
            {
                iph[k] += ts * ((out.duty[k] * 48.0f - vout - dcr[k] * iph[k]) / 47.0e-6f);
            }
            else
            {
                iph[k] *= 0.90f;
            }
            i_sum += iph[k];
        }
        vout += ts * ((i_sum - vout / r_load) / 1000.0e-6f);

        if (step == 2999u)
        {
            TEST_ASSERT_EQUAL_UINT32(3u, out.active_phases);
            TEST_ASSERT_FLOAT_WITHIN(0.20f, 12.0f, vout);
            TEST_ASSERT_FLOAT_WITHIN(0.08f, iph[0], iph[1]);
            TEST_ASSERT_FLOAT_WITHIN(0.08f, iph[1], iph[2]);
            TEST_ASSERT_FLOAT_WITHIN(1.0e-4f, 0.0f, out.phase_offset[0]);
            TEST_ASSERT_FLOAT_WITHIN(1.0e-3f, 1.0f / 3.0f, out.phase_offset[1]);
            TEST_ASSERT_FLOAT_WITHIN(1.0e-3f, 2.0f / 3.0f, out.phase_offset[2]);
        }
        if (step == 5999u)
        {
            TEST_ASSERT_EQUAL_UINT32(1u, out.active_phases);
            TEST_ASSERT_EQUAL_UINT32(0u, out.phase_enable[1]);
            TEST_ASSERT_FLOAT_WITHIN(0.25f, 12.0f, vout);
        }
        if (step == 8999u)
        {
            TEST_ASSERT_EQUAL_UINT32(3u, out.active_phases);
            TEST_ASSERT_FLOAT_WITHIN(0.25f, 12.0f, vout);
            TEST_ASSERT_FLOAT_WITHIN(0.10f, iph[0], iph[2]);
        }
    }

    /* 故障与恢复 */
    dpc_buck_il_in_f32_t bad = {48.0f, 12.0f, {0.0f, 20.0f, 0.0f, 0.0f}, 12.0f, 1u, 1u};
    dpc_buck_il_fast_step_f32(&b, &bad, &out);
    TEST_ASSERT_TRUE((out.faults & DPC_FAULT_OVERCURRENT) != 0u);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_buck_il_clear_f32(&b));
    bad.enable     = 0u;
    bad.i_phase[1] = 0.0f;
    dpc_buck_il_fast_step_f32(&b, &bad, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_il_clear_f32(&b));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_buck_il_clear_f32(NULL));
    dpc_buck_il_fast_step_f32(NULL, &bad, &out);
    dpc_buck_il_fast_step_f32(&b, NULL, &out);
    dpc_buck_il_fast_step_f32(&b, &bad, NULL);
}

static dpc_psfb_cfg_f32_t make_psfb_cfg(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_psfb_cfg_f32_t cfg = {0};
    cfg.ts                 = ts;
    cfg.slew               = 9600.0f;
    cfg.v_in_min           = 320.0f;
    cfg.v_in_max           = 450.0f;
    cfg.v_out_trip         = 60.0f;
    cfg.i_pri_trip         = 15.0f;
    cfg.i_out_trip         = 30.0f;
    cfg.duty_eff_max       = 0.85f;
    cfg.burst_ref_max      = 20.0f;
    cfg.burst_enable       = 1u;
    cfg.burst              = (dpc_burst_cfg_f32_t){0.08f, 0.16f, 20u, 20u};
    cfg.outer              = (dpc_pi_cfg_f32_t){0.5f, 400.0f, ts, 0.0f, 20.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.05f, 300.0f, ts, 0.0f, 0.85f};
    return cfg;
}

static void test_psfb_closed_loop_burst_and_faults(void)
{
    dpc_psfb_f32_t     psfb;
    dpc_psfb_cfg_f32_t cfg = make_psfb_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_psfb_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_psfb_init_f32(&psfb, NULL));
    cfg.duty_eff_max = 0.95f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_psfb_init_f32(&psfb, &cfg));

    cfg = make_psfb_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_psfb_init_f32(&psfb, &cfg));

    /* 400V -> 48V 隔离 PSFB（匝比 n = 0.20，等效二次侧电压 = n * Vin * d_eff） */
    dpc_f32_t          i_out      = 0.0f;
    dpc_f32_t          vout       = 0.0f;
    dpc_psfb_out_f32_t out        = {0};
    uint32_t           burst_offs = 0u;
    const dpc_f32_t    ts         = cfg.ts;

    for (uint32_t step = 0u; step < 8000u; ++step)
    {
        const dpc_f32_t         r_load = (step < 4000u) ? 4.8f : 120.0f; /* 10A 正常载 -> 0.4A 轻载 */
        const dpc_f32_t         i_pri  = 0.20f * i_out;
        const dpc_psfb_in_f32_t in     = {400.0f, vout, i_pri, i_out, 48.0f, 1u, 1u, 1u};
        dpc_psfb_fast_step_f32(&psfb, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        const dpc_f32_t v_sec = (out.pwm_enable != 0u) ? (0.20f * 400.0f * out.effective_duty) : 0.0f;
        i_out += ts * ((v_sec - vout - 0.12f * i_out) / 60.0e-6f);
        if (i_out < 0.0f)
        {
            i_out = 0.0f;
        }
        vout += ts * ((i_out - vout / r_load) / 680.0e-6f);

        if (step == 3999u)
        {
            TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
            TEST_ASSERT_FLOAT_WITHIN(0.40f, 48.0f, vout);
            TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.5f * out.effective_duty, out.lagging_phase);
            TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.5f, out.leg_duty);
        }
        if ((step >= 4000u) && (out.burst_gate == 0u))
        {
            ++burst_offs;
        }
    }
    TEST_ASSERT_TRUE(burst_offs > 50u);

    /* 互锁断开与过流故障锁存 */
    const dpc_psfb_in_f32_t bad = {400.0f, 48.0f, 20.0f, 5.0f, 48.0f, 1u, 1u, 1u};
    dpc_psfb_fast_step_f32(&psfb, &bad, &out);
    TEST_ASSERT_TRUE((out.faults & DPC_FAULT_OVERCURRENT) != 0u);
    const dpc_psfb_in_f32_t stop = {400.0f, 48.0f, 0.0f, 0.0f, 48.0f, 1u, 1u, 0u};
    dpc_psfb_fast_step_f32(&psfb, &stop, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_psfb_clear_f32(&psfb));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_psfb_clear_f32(NULL));
    dpc_psfb_fast_step_f32(NULL, &stop, &out);
    dpc_psfb_fast_step_f32(&psfb, NULL, &out);
    dpc_psfb_fast_step_f32(&psfb, &stop, NULL);
}

static dpc_inv_1ph_cfg_f32_t make_inv1_cfg(uint32_t mode)
{
    const dpc_f32_t       ts  = 50.0e-6f; /* 20 kHz */
    const dpc_f32_t       w0  = 314.159265f;
    dpc_inv_1ph_cfg_f32_t cfg = {0};
    cfg.mode                  = mode;
    cfg.spwm_mode             = DPC_SPWM_UNIPOLAR;
    cfg.ts                    = ts;
    cfg.freq_hz               = 50.0f;
    cfg.v_slew                = 4000.0f;
    cfg.bus_min               = 320.0f;
    cfg.bus_trip              = 460.0f;
    cfg.vac_trip              = 380.0f;
    cfg.current_trip          = 30.0f;
    cfg.current_limit         = 20.0f;
    cfg.duty_guard            = 0.02f;
    cfg.lock_tol              = 0.08f;
    cfg.lock_samples          = 40u;
    cfg.v_pr                  = (dpc_pr_cfg_f32_t){ts, 0.12f, 25.0f, w0, 6.0f, -20.0f, 20.0f};
    cfg.i_pr                  = (dpc_pr_cfg_f32_t){ts, 12.0f, 800.0f, w0, 8.0f, -360.0f, 360.0f};
    cfg.pll.srf               = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 2500.0f, w0, 260.0f, 370.0f};
    cfg.pll.k                 = 1.4142135f;
    cfg.pll.input_scale       = 1.0f / 311.12698f;
    return cfg;
}

static void test_inv_1ph_offgrid_and_grid_tie(void)
{
    dpc_inv_1ph_f32_t     inv;
    dpc_inv_1ph_cfg_f32_t cfg = make_inv1_cfg(DPC_INV_1PH_OFFGRID);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_inv_1ph_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_inv_1ph_init_f32(&inv, NULL));
    cfg.mode = 9u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_inv_1ph_init_f32(&inv, &cfg));

    /* 1. 离网模式：LC 滤波 + 阻性负载跟踪 50 Hz 150 V 峰值正弦 */
    cfg = make_inv1_cfg(DPC_INV_1PH_OFFGRID);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_inv_1ph_init_f32(&inv, &cfg));

    dpc_f32_t             il = 0.0f, vc = 0.0f, err_sq = 0.0f, vc_peak = 0.0f;
    dpc_inv_1ph_out_f32_t out = {0};
    const dpc_f32_t       ts  = cfg.ts;

    for (uint32_t step = 0u; step < 2400u; ++step)
    {
        const dpc_inv_1ph_in_f32_t in = {400.0f, vc, il, 150.0f, 0.0f, 0.0f, 1u, 1u, 1u, 1u};
        dpc_inv_1ph_fast_step_f32(&inv, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        TEST_ASSERT_EQUAL_UINT32(1u, out.locked);

        const dpc_f32_t v_inv = out.mod * 400.0f;
        il += ts * ((v_inv - vc - 0.15f * il) / 1.5e-3f);
        vc += ts * ((il - vc / 25.0f) / 30.0e-6f);
        if (step >= 2000u)
        {
            const dpc_f32_t e = out.v_ref - vc;
            err_sq += e * e;
            if (fabsf(vc) > vc_peak)
            {
                vc_peak = fabsf(vc);
            }
        }
    }
    TEST_ASSERT_FLOAT_WITHIN(8.0f, 150.0f, vc_peak);
    TEST_ASSERT_TRUE(sqrtf(err_sq / 400.0f) < 6.0f);

    /* 2. 并网模式：SOGI-PLL 锁定 311 V / 50 Hz 电网并注入 10 A 单位功率因数有功电流 */
    cfg = make_inv1_cfg(DPC_INV_1PH_GRID_TIE);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_inv_1ph_init_f32(&inv, &cfg));

    il                = 0.0f;
    dpc_f32_t p_acc   = 0.0f;
    uint32_t  lockedn = 0u;
    for (uint32_t step = 0u; step < 3200u; ++step)
    {
        const dpc_f32_t            vg = 311.12698f * sinf(314.159265f * (dpc_f32_t)step * ts);
        const dpc_inv_1ph_in_f32_t in = {400.0f, vg, il, 0.0f, 10.0f, 0.0f, 1u, 1u, 1u, 1u};
        dpc_inv_1ph_fast_step_f32(&inv, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        if (out.pwm_enable != 0u)
        {
            ++lockedn;
            const dpc_f32_t v_inv = out.mod * 400.0f;
            il += ts * ((v_inv - vg - 0.15f * il) / 2.0e-3f);
            if (step >= 2800u)
            {
                p_acc += vg * il;
            }
        }
    }
    TEST_ASSERT_TRUE(lockedn > 1500u);
    /* 理论有功功率 = 0.5 * 311.13 * 10 ≈ 1555.6 W */
    TEST_ASSERT_FLOAT_WITHIN(120.0f, 1555.6f, p_acc / 400.0f);

    /* 故障与恢复 */
    const dpc_inv_1ph_in_f32_t bad = {400.0f, 400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1u, 1u, 1u, 1u};
    dpc_inv_1ph_fast_step_f32(&inv, &bad, &out);
    TEST_ASSERT_TRUE((out.faults & DPC_FAULT_OVERVOLTAGE) != 0u);
    const dpc_inv_1ph_in_f32_t stop = {400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1u, 1u, 1u, 0u};
    dpc_inv_1ph_fast_step_f32(&inv, &stop, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_inv_1ph_clear_f32(&inv));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_inv_1ph_clear_f32(NULL));
    dpc_inv_1ph_fast_step_f32(NULL, &stop, &out);
    dpc_inv_1ph_fast_step_f32(&inv, NULL, &out);
    dpc_inv_1ph_fast_step_f32(&inv, &stop, NULL);
}

static dpc_vsg_pcs_cfg_f32_t make_vsg_cfg(void)
{
    const dpc_f32_t       ts  = 100.0e-6f; /* 10 kHz */
    const dpc_f32_t       w0  = 314.159265f;
    dpc_vsg_pcs_cfg_f32_t cfg = {0};
    cfg.ts                    = ts;
    cfg.omega_nom             = w0;
    cfg.omega_min             = 295.0f;
    cfg.omega_max             = 335.0f;
    cfg.v_nom                 = 311.12698f;
    cfg.v_min                 = 260.0f;
    cfg.v_max                 = 350.0f;
    cfg.inertia_j             = 0.08f;
    cfg.damping_dp            = 1500.0f;
    cfg.droop_kq              = 1.0e-3f;
    cfg.virt_r                = 0.2f;
    cfg.virt_l                = 1.0e-3f;
    cfg.filter_l              = 2.0e-3f;
    cfg.power_tau             = 0.005f;
    cfg.sync_kp_angle         = 25.0f;
    cfg.sync_kp_volt          = 0.5f;
    cfg.sync_angle_tol        = 0.08f;
    cfg.sync_volt_tol         = 10.0f;
    cfg.sync_confirm          = 30u;
    cfg.bus_min               = 620.0f;
    cfg.bus_trip              = 850.0f;
    cfg.vac_trip              = 450.0f;
    cfg.current_trip          = 60.0f;
    cfg.current_limit         = 40.0f;
    cfg.duty_guard            = 0.02f;
    cfg.v_pi                  = (dpc_pi_cfg_f32_t){0.08f, 15.0f, ts, -40.0f, 40.0f};
    cfg.i_pi                  = (dpc_pi_cfg_f32_t){6.0f, 400.0f, ts, -380.0f, 380.0f};
    cfg.grid_pll.srf          = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 2500.0f, w0, 260.0f, 370.0f};
    cfg.grid_pll.k            = 1.4142135f;
    cfg.grid_pll.min_amplitude = 0.5f;
    cfg.grid_pll.q_tolerance   = 0.08f;
    cfg.grid_pll.confirm_ticks = 30u;
    return cfg;
}

static dpc_abc_f32_t make_balanced_3ph(dpc_f32_t amp, dpc_f32_t theta)
{
    const dpc_f32_t s = 2.094395102f;
    dpc_abc_f32_t   v = {amp * cosf(theta), amp * cosf(theta - s), amp * cosf(theta + s)};
    return v;
}

static void test_vsg_pcs_island_droop_and_presync(void)
{
    dpc_vsg_pcs_f32_t     pcs;
    dpc_vsg_pcs_cfg_f32_t cfg = make_vsg_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_vsg_pcs_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_vsg_pcs_init_f32(&pcs, NULL));
    cfg.inertia_j = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_vsg_pcs_init_f32(&pcs, &cfg));

    cfg = make_vsg_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vsg_pcs_init_f32(&pcs, &cfg));

    /* 1. 孤岛构网：外加阻性负荷 P_load > P_ref=0，验证频率按摇摆方程下垂且相电压稳定 */
    dpc_ab_f32_t          i_ab = {0.0f, 0.0f};
    dpc_ab_f32_t          v_ab = {0.0f, 0.0f};
    dpc_vsg_pcs_out_f32_t out  = {0};
    const dpc_f32_t       ts   = cfg.ts;

    for (uint32_t step = 0u; step < 3000u; ++step)
    {
        const dpc_abc_f32_t v_cap = {v_ab.alpha, -0.5f * v_ab.alpha + 0.8660254f * v_ab.beta,
                                     -0.5f * v_ab.alpha - 0.8660254f * v_ab.beta};
        const dpc_abc_f32_t i_abc = {i_ab.alpha, -0.5f * i_ab.alpha + 0.8660254f * i_ab.beta,
                                     -0.5f * i_ab.alpha - 0.8660254f * i_ab.beta};
        const dpc_abc_f32_t z3    = {0.0f, 0.0f, 0.0f};
        const dpc_vsg_pcs_in_f32_t in = {v_cap, i_abc, z3, 750.0f, 0.0f, 0.0f, DPC_VSG_MODE_ISLAND, 1u, 1u, 1u};
        dpc_vsg_pcs_fast_step_f32(&pcs, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        /* 反算逆变桥 αβ 输出电压并推进 LC + 30 Ohm 负载模型 */
        const dpc_f32_t v_a = (out.duty.a - 0.5f) * 750.0f;
        const dpc_f32_t v_b = (out.duty.b - 0.5f) * 750.0f;
        const dpc_f32_t v_c = (out.duty.c - 0.5f) * 750.0f;
        const dpc_abc_f32_t v_inv_abc = {v_a, v_b, v_c};
        dpc_ab_f32_t        v_inv_ab;
        dpc_clarke_f32(&v_inv_abc, &v_inv_ab);

        i_ab.alpha += ts * ((v_inv_ab.alpha - v_ab.alpha - 0.1f * i_ab.alpha) / 2.0e-3f);
        i_ab.beta += ts * ((v_inv_ab.beta - v_ab.beta - 0.1f * i_ab.beta) / 2.0e-3f);
        v_ab.alpha += ts * ((i_ab.alpha - v_ab.alpha / 30.0f) / 40.0e-6f);
        v_ab.beta += ts * ((i_ab.beta - v_ab.beta / 30.0f) / 40.0e-6f);
    }
    const dpc_f32_t v_mag = sqrtf(v_ab.alpha * v_ab.alpha + v_ab.beta * v_ab.beta);
    TEST_ASSERT_FLOAT_WITHIN(20.0f, cfg.v_nom, v_mag);
    /* P_meas > 0 而 P_ref = 0 -> 频率必向下垂 */
    TEST_ASSERT_TRUE(out.p_meas > 3000.0f);
    TEST_ASSERT_TRUE(out.omega < cfg.omega_nom - 1.0f);

    /* 2. 预同步模式：电网与本机初始存在 0.6 rad 相位差，验证 DSOGI-PLL 锁相并拉齐后置 sync_ready=1 */
    dpc_f32_t grid_theta  = out.theta + 0.6f;
    uint32_t  sync_locked = 0u;
    for (uint32_t step = 0u; step < 3000u; ++step)
    {
        grid_theta += cfg.omega_nom * ts;
        if (grid_theta >= 6.283185307f)
        {
            grid_theta -= 6.283185307f;
        }
        const dpc_abc_f32_t vg    = make_balanced_3ph(cfg.v_nom, grid_theta);
        const dpc_abc_f32_t vc    = make_balanced_3ph(cfg.v_nom, out.theta);
        const dpc_abc_f32_t z3    = {0.0f, 0.0f, 0.0f};
        const dpc_vsg_pcs_in_f32_t in = {vc, z3, vg, 750.0f, 0.0f, 0.0f, DPC_VSG_MODE_PRESYNC, 1u, 1u, 1u};
        dpc_vsg_pcs_fast_step_f32(&pcs, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        if (out.sync_ready == 1u)
        {
            sync_locked = 1u;
            break;
        }
    }
    TEST_ASSERT_EQUAL_UINT32(1u, sync_locked);
    TEST_ASSERT_TRUE(fabsf(out.sync_angle_err) < cfg.sync_angle_tol);

    /* 3. 并网模式与故障清除 */
    const dpc_abc_f32_t        vg   = make_balanced_3ph(cfg.v_nom, grid_theta);
    const dpc_abc_f32_t        z3   = {0.0f, 0.0f, 0.0f};
    const dpc_vsg_pcs_in_f32_t g_in = {vg, z3, vg, 750.0f, 0.0f, 0.0f, DPC_VSG_MODE_GRID_TIED, 1u, 1u, 1u};
    dpc_vsg_pcs_fast_step_f32(&pcs, &g_in, &out);
    TEST_ASSERT_EQUAL_UINT32(1u, out.sync_ready);

    const dpc_vsg_pcs_in_f32_t bad = {vg, z3, vg, 500.0f, 0.0f, 0.0f, DPC_VSG_MODE_ISLAND, 1u, 1u, 1u};
    dpc_vsg_pcs_fast_step_f32(&pcs, &bad, &out);
    TEST_ASSERT_TRUE((out.faults & DPC_FAULT_BUS) != 0u);
    const dpc_vsg_pcs_in_f32_t stop = {vg, z3, vg, 750.0f, 0.0f, 0.0f, DPC_VSG_MODE_ISLAND, 1u, 1u, 0u};
    dpc_vsg_pcs_fast_step_f32(&pcs, &stop, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vsg_pcs_clear_f32(&pcs));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_vsg_pcs_clear_f32(NULL));
    dpc_vsg_pcs_fast_step_f32(NULL, &stop, &out);
    dpc_vsg_pcs_fast_step_f32(&pcs, NULL, &out);
    dpc_vsg_pcs_fast_step_f32(&pcs, &stop, NULL);
}

static void test_v160_power_ext_audit_regressions(void)
{
    /* 1. DPCK-01: FSBB duty_buck must strictly stay <= duty_buck_max=0.80 across all regions. */
    dpc_fsbb_f32_t     fsbb;
    dpc_fsbb_cfg_f32_t fcfg = make_fsbb_cfg();
    fcfg.duty_buck_max      = 0.80f;
    fcfg.blend_band         = 0.08f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fsbb_init_f32(&fsbb, &fcfg));
    dpc_fsbb_out_f32_t fout = {0};
    for (uint32_t k = 0u; k < 500u; ++k)
    {
        const dpc_fsbb_in_f32_t fin = {24.0f, 10.0f, 0.0f, 24.0f, 1u, 1u};
        dpc_fsbb_fast_step_f32(&fsbb, &fin, &fout);
        TEST_ASSERT_EQUAL_UINT32(0u, fout.faults);
        TEST_ASSERT_TRUE(fout.duty_buck <= (fcfg.duty_buck_max + 1.0e-6f));
        TEST_ASSERT_TRUE(fout.duty_boost <= (fcfg.duty_boost_max + 1.0e-6f));
    }

    /* 2. DPCK-10 & DPCK-04: in==NULL / enable==2 keeps armed=1 (blocks clear), huge kp rejected at init. */
    dpc_fsbb_fast_step_f32(&fsbb, NULL, &fout);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_fsbb_clear_f32(&fsbb));
    const dpc_fsbb_in_f32_t fstop = {24.0f, 24.0f, 0.0f, 24.0f, 1u, 0u};
    dpc_fsbb_fast_step_f32(&fsbb, &fstop, &fout);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fsbb_clear_f32(&fsbb));
    fcfg.outer.kp = 1.0e9f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fsbb_init_f32(&fsbb, &fcfg));

    /* Buck_IL, PSFB, Inv_1ph: in==NULL & enable==2 must keep armed=1 until explicit enable==0. */
    dpc_buck_il_f32_t     b;
    dpc_buck_il_cfg_f32_t bcfg = make_buck_il_cfg();
    dpc_buck_il_out_f32_t bout = {0};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_il_init_f32(&b, &bcfg));
    dpc_buck_il_fast_step_f32(&b, NULL, &bout);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_buck_il_clear_f32(&b));
    dpc_buck_il_in_f32_t bbad = {48.0f, 12.0f, {0.0f, 0.0f, 0.0f, 0.0f}, 12.0f, 1u, 2u};
    dpc_buck_il_fast_step_f32(&b, &bbad, &bout);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_buck_il_clear_f32(&b));
    bbad.enable = 0u;
    dpc_buck_il_fast_step_f32(&b, &bbad, &bout);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_il_clear_f32(&b));

    dpc_psfb_f32_t     psfb;
    dpc_psfb_cfg_f32_t pcfg = make_psfb_cfg();
    dpc_psfb_out_f32_t pout = {0};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_psfb_init_f32(&psfb, &pcfg));
    dpc_psfb_fast_step_f32(&psfb, NULL, &pout);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_psfb_clear_f32(&psfb));
    const dpc_psfb_in_f32_t pstop = {400.0f, 48.0f, 0.0f, 0.0f, 48.0f, 1u, 1u, 0u};
    dpc_psfb_fast_step_f32(&psfb, &pstop, &pout);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_psfb_clear_f32(&psfb));

    dpc_inv_1ph_f32_t     inv;
    dpc_inv_1ph_cfg_f32_t icfg = make_inv1_cfg(DPC_INV_1PH_OFFGRID);
    dpc_inv_1ph_out_f32_t iout = {0};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_inv_1ph_init_f32(&inv, &icfg));
    dpc_inv_1ph_fast_step_f32(&inv, NULL, &iout);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_inv_1ph_clear_f32(&inv));
    const dpc_inv_1ph_in_f32_t istop = {400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1u, 1u, 1u, 0u};
    dpc_inv_1ph_fast_step_f32(&inv, &istop, &iout);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_inv_1ph_clear_f32(&inv));

    /* 3. R06 + DPCK-05 + R01 + R02: VSG power LPF alpha, zero v_cap presync block, direct & stale grid-tie reject. */
    dpc_vsg_pcs_f32_t     pcs;
    dpc_vsg_pcs_cfg_f32_t vcfg = make_vsg_cfg();
    dpc_vsg_pcs_out_f32_t vout = {0};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vsg_pcs_init_f32(&pcs, &vcfg));
    /* Expected LPF alpha = ts / (ts + tau) = 1e-4 / (1e-4 + 5e-3) ≈ 0.019608 (old swapped bug gave 0.9804!). */
    TEST_ASSERT_FLOAT_WITHIN(1.0e-4f, vcfg.ts / (vcfg.ts + vcfg.power_tau), pcs.p_lpf.alpha);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-4f, vcfg.ts / (vcfg.ts + vcfg.power_tau), pcs.q_lpf.alpha);

    /* Direct GRID_TIED with zero grid voltage without presync must fault and block PWM. */
    const dpc_abc_f32_t        z3  = {0.0f, 0.0f, 0.0f};
    const dpc_vsg_pcs_in_f32_t dir = {z3, z3, z3, 750.0f, 0.0f, 0.0f, DPC_VSG_MODE_GRID_TIED, 1u, 1u, 1u};
    dpc_vsg_pcs_fast_step_f32(&pcs, &dir, &vout);
    TEST_ASSERT_EQUAL_UINT32(0u, vout.pwm_enable);
    TEST_ASSERT_EQUAL_UINT32(0u, vout.sync_ready);
    TEST_ASSERT_TRUE((vout.faults & DPC_FAULT_BUS) != 0u);

    /* PRESYNC with zero inverter capacitor voltage v_cap={0,0,0} must NEVER assert sync_ready=1 (R01). */
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vsg_pcs_init_f32(&pcs, &vcfg));
    dpc_f32_t gth = 0.0f;
    for (uint32_t k = 0u; k < 400u; ++k)
    {
        gth += vcfg.omega_nom * vcfg.ts;
        const dpc_abc_f32_t        vg = make_balanced_3ph(vcfg.v_nom, gth);
        const dpc_vsg_pcs_in_f32_t in = {z3, z3, vg, 750.0f, 0.0f, 0.0f, DPC_VSG_MODE_PRESYNC, 1u, 1u, 1u};
        dpc_vsg_pcs_fast_step_f32(&pcs, &in, &vout);
        TEST_ASSERT_EQUAL_UINT32(0u, vout.sync_ready);
    }

    /* Freshness check (R02): after valid PRESYNC, a sudden 90 deg grid phase jump on GRID_TIED entry must fault. */
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vsg_pcs_init_f32(&pcs, &vcfg));
    gth = 0.0f;
    for (uint32_t k = 0u; k < 2000u; ++k)
    {
        gth += vcfg.omega_nom * vcfg.ts;
        const dpc_abc_f32_t        vg = make_balanced_3ph(vcfg.v_nom, gth);
        const dpc_abc_f32_t        vc = make_balanced_3ph(vcfg.v_nom, vout.theta);
        const dpc_vsg_pcs_in_f32_t in = {vc, z3, vg, 750.0f, 0.0f, 0.0f, DPC_VSG_MODE_PRESYNC, 1u, 1u, 1u};
        dpc_vsg_pcs_fast_step_f32(&pcs, &in, &vout);
        if (vout.sync_ready == 1u)
        {
            break;
        }
    }
    TEST_ASSERT_EQUAL_UINT32(1u, vout.sync_ready);
    const dpc_abc_f32_t        vg_jump = make_balanced_3ph(vcfg.v_nom, gth + 1.5707963f);
    const dpc_abc_f32_t        vc_old  = make_balanced_3ph(vcfg.v_nom, vout.theta);
    const dpc_vsg_pcs_in_f32_t bad_gt  = {vc_old, z3, vg_jump, 750.0f, 0.0f, 0.0f, DPC_VSG_MODE_GRID_TIED, 1u, 1u, 1u};
    dpc_vsg_pcs_fast_step_f32(&pcs, &bad_gt, &vout);
    TEST_ASSERT_EQUAL_UINT32(0u, vout.pwm_enable);
    TEST_ASSERT_TRUE((vout.faults & DPC_FAULT_BUS) != 0u);
    /* in==NULL keeps armed=1 until enable==0. */
    dpc_vsg_pcs_fast_step_f32(&pcs, NULL, &vout);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_vsg_pcs_clear_f32(&pcs));

    /* 4. v2.0.0 L3-11: Pre-biased startup seeding in FSBB, Buck_IL, PSFB (must start near vout, not 0 V). */
    fcfg = make_fsbb_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fsbb_init_f32(&fsbb, &fcfg));
    const dpc_fsbb_in_f32_t fpre = {24.0f, 12.0f, 0.0f, 24.0f, 1u, 1u};
    dpc_fsbb_fast_step_f32(&fsbb, &fpre, &fout);
    TEST_ASSERT_EQUAL_UINT32(0u, fout.faults);
    TEST_ASSERT_TRUE(fout.ramp_ref >= 11.9f);

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_il_init_f32(&b, &bcfg));
    const dpc_buck_il_in_f32_t bpre = {48.0f, 6.0f, {0.0f, 0.0f, 0.0f, 0.0f}, 12.0f, 1u, 1u};
    dpc_buck_il_fast_step_f32(&b, &bpre, &bout);
    TEST_ASSERT_EQUAL_UINT32(0u, bout.faults);
    TEST_ASSERT_TRUE(bout.ramp_ref >= 5.9f);

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_psfb_init_f32(&psfb, &pcfg));
    const dpc_psfb_in_f32_t ppre = {400.0f, 24.0f, 0.0f, 0.0f, 48.0f, 1u, 1u, 1u};
    dpc_psfb_fast_step_f32(&psfb, &ppre, &pout);
    TEST_ASSERT_EQUAL_UINT32(0u, pout.faults);
    TEST_ASSERT_TRUE(pout.ramp_ref >= 23.9f);
}

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_fsbb_three_regions_and_faults);
    RUN_TEST(test_buck_interleave_sharing_and_shedding);
    RUN_TEST(test_psfb_closed_loop_burst_and_faults);
    RUN_TEST(test_inv_1ph_offgrid_and_grid_tie);
    RUN_TEST(test_vsg_pcs_island_droop_and_presync);
    RUN_TEST(test_v160_power_ext_audit_regressions);
    return UNITY_END();
}
