/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_energy_vienna.c
 *  @brief L3 新能源与三电平 Vienna 整流（MPPT / 电池充电器 / 双向 DC-DC / Vienna PFC）闭环仿真与故障测试。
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

/* ========================== 1. APP_MPPT 光伏 MPPT 测试 ========================== */

static dpc_f32_t pv_single_peak_i(dpc_f32_t v)
{
    /* 单二极管近似光伏阵列：Voc ≈ 400 V, Isc = 10 A, Vmpp ≈ 330 V, Pmpp ≈ 3000 W。 */
    if (v <= 0.0f)
    {
        return 10.0f;
    }
    const dpc_f32_t exponent = (v - 400.0f) / 22.0f;
    if (exponent > 20.0f)
    {
        return 0.0f;
    }
    const dpc_f32_t i = 10.0f * (1.0f - expf(exponent));
    return (i > 0.0f) ? i : 0.0f;
}

static dpc_f32_t pv_partial_shade_i(dpc_f32_t v)
{
    /* 局部遮挡双峰光伏阵列：两串旁路二极管，低峰 ~185 V (1550 W)，全局高峰 ~345 V (2350 W)。 */
    if (v <= 0.0f)
    {
        return 10.0f;
    }
    const dpc_f32_t s1 = 10.0f * (1.0f - expf((v - 205.0f) / 10.0f));
    const dpc_f32_t s2 = 7.2f * (1.0f - expf((v - 385.0f) / 14.0f));
    dpc_f32_t       i1 = (s1 > 0.0f) ? s1 : 0.0f;
    dpc_f32_t       i2 = (s2 > 0.0f) ? s2 : 0.0f;
    return (i1 > i2) ? i1 : i2;
}

static dpc_f32_t find_true_mpp(dpc_f32_t (*iv_fn)(dpc_f32_t), dpc_f32_t vmin, dpc_f32_t vmax, dpc_f32_t *v_best_out)
{
    dpc_f32_t best_p = 0.0f;
    dpc_f32_t best_v = vmin;
    for (int k = 0; k <= 1000; ++k)
    {
        const dpc_f32_t v = vmin + (vmax - vmin) * ((dpc_f32_t)k / 1000.0f);
        const dpc_f32_t p = v * iv_fn(v);
        if (p > best_p)
        {
            best_p = p;
            best_v = v;
        }
    }
    if (v_best_out != NULL)
    {
        *v_best_out = best_v;
    }
    return best_p;
}

static dpc_mppt_cfg_f32_t make_mppt_cfg(uint32_t algo)
{
    dpc_mppt_cfg_f32_t cfg = {0};
    cfg.ts                 = 1.0e-3f;
    cfg.update_div         = 10u;
    cfg.algo               = algo;
    cfg.v_min              = 120.0f;
    cfg.v_max              = 405.0f;
    cfg.v_init             = 220.0f;
    cfg.step_min           = 2.0f;
    cfg.step_max           = 10.0f;
    cfg.inc_gain           = 80.0f;
    cfg.power_deadband     = 5.0f;
    cfg.dv_eps             = 0.2f;
    cfg.scan_step_v        = 10.0f;
    cfg.scan_period_steps  = 0u;
    cfg.curtail_gain       = 0.004f;
    cfg.v_slew             = 5000.0f;
    cfg.filter_tau         = 2.0e-3f;
    cfg.v_trip             = 450.0f;
    cfg.i_trip             = 20.0f;
    return cfg;
}

static void test_mppt_po_inc_scan_curtail_and_faults(void)
{
    dpc_mppt_f32_t     mppt;
    dpc_mppt_cfg_f32_t cfg = make_mppt_cfg(DPC_MPPT_ALGO_PO);
    dpc_mppt_out_f32_t out;

    /* 参数校验 */
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mppt_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mppt_init_f32(&mppt, NULL));
    cfg.v_min = 420.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mppt_init_f32(&mppt, &cfg));
    cfg = make_mppt_cfg(DPC_MPPT_ALGO_PO);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mppt_init_f32(&mppt, &cfg));

    /* 1) P&O 单峰收敛至真实 MPP (> 98%) */
    dpc_f32_t       v_mpp_true = 0.0f;
    const dpc_f32_t p_mpp_true = find_true_mpp(pv_single_peak_i, cfg.v_min, cfg.v_max, &v_mpp_true);
    dpc_f32_t       v_pv       = cfg.v_init;
    for (int k = 0; k < 2000; ++k)
    {
        dpc_mppt_in_f32_t in = {0};
        in.v_pv              = v_pv;
        in.i_pv              = pv_single_peak_i(v_pv);
        in.sample_valid      = 1u;
        in.interlock_ok      = 1u;
        in.enable            = 1u;
        dpc_mppt_fast_step_f32(&mppt, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(1u, out.ref_valid);
        v_pv += 0.4f * (out.v_ref - v_pv);
    }
    TEST_ASSERT_GREATER_THAN_FLOAT(0.98f * p_mpp_true, v_pv * pv_single_peak_i(v_pv));
    TEST_ASSERT_FLOAT_WITHIN(12.0f, v_mpp_true, v_pv);

    /* 2) 变步长 INC 单峰收敛至真实 MPP (> 98%) */
    cfg = make_mppt_cfg(DPC_MPPT_ALGO_INC);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mppt_init_f32(&mppt, &cfg));
    v_pv = cfg.v_init;
    for (int k = 0; k < 2000; ++k)
    {
        dpc_mppt_in_f32_t in = {0};
        in.v_pv              = v_pv;
        in.i_pv              = pv_single_peak_i(v_pv);
        in.sample_valid      = 1u;
        in.interlock_ok      = 1u;
        in.enable            = 1u;
        dpc_mppt_fast_step_f32(&mppt, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        v_pv += 0.4f * (out.v_ref - v_pv);
    }
    TEST_ASSERT_GREATER_THAN_FLOAT(0.98f * p_mpp_true, v_pv * pv_single_peak_i(v_pv));

    /* 3) 限功率回退模式：限制在 1800 W */
    for (int k = 0; k < 1500; ++k)
    {
        dpc_mppt_in_f32_t in = {0};
        in.v_pv              = v_pv;
        in.i_pv              = pv_single_peak_i(v_pv);
        in.p_limit           = 1800.0f;
        in.sample_valid      = 1u;
        in.interlock_ok      = 1u;
        in.enable            = 1u;
        dpc_mppt_fast_step_f32(&mppt, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        v_pv += 0.4f * (out.v_ref - v_pv);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_MPPT_STATE_CURTAIL, out.state);
    TEST_ASSERT_FLOAT_WITHIN(60.0f, 1800.0f, v_pv * pv_single_peak_i(v_pv));

    /* 4) 局部遮挡全局扫描：从低峰 185 V 触发扫描并跳到全局高峰 ~345 V */
    cfg        = make_mppt_cfg(DPC_MPPT_ALGO_PO);
    cfg.v_init = 185.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mppt_init_f32(&mppt, &cfg));
    dpc_f32_t       v_glob_true = 0.0f;
    const dpc_f32_t p_glob_true = find_true_mpp(pv_partial_shade_i, cfg.v_min, cfg.v_max, &v_glob_true);
    v_pv                        = 185.0f;
    uint32_t saw_scan           = 0u;
    for (int k = 0; k < 1200; ++k)
    {
        dpc_mppt_in_f32_t in = {0};
        in.v_pv              = v_pv;
        in.i_pv              = pv_partial_shade_i(v_pv);
        in.trigger_scan      = (k < 15) ? 1u : 0u;
        in.sample_valid      = 1u;
        in.interlock_ok      = 1u;
        in.enable            = 1u;
        dpc_mppt_fast_step_f32(&mppt, &in, &out);
        if (out.state == DPC_MPPT_STATE_SCAN)
        {
            saw_scan = 1u;
        }
        v_pv += 0.5f * (out.v_ref - v_pv);
    }
    TEST_ASSERT_EQUAL_UINT32(1u, saw_scan);
    TEST_ASSERT_GREATER_THAN_FLOAT(0.95f * p_glob_true, v_pv * pv_partial_shade_i(v_pv));
    TEST_ASSERT_FLOAT_WITHIN(20.0f, v_glob_true, v_pv);

    /* 5) 过压锁存、未停机不可清除、停机后成功清除 */
    dpc_mppt_in_f32_t fault_in = {460.0f, 5.0f, 0.0f, 0u, 1u, 1u, 1u};
    dpc_mppt_fast_step_f32(&mppt, &fault_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERVOLTAGE, out.faults);
    TEST_ASSERT_EQUAL_UINT32(DPC_MPPT_STATE_FAULT, out.state);
    TEST_ASSERT_EQUAL_UINT32(0u, out.ref_valid);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_mppt_clear_f32(&mppt));

    fault_in.enable = 0u;
    dpc_mppt_fast_step_f32(&mppt, &fault_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mppt_clear_f32(&mppt));

    /* 6) 过流故障与空指针防护 */
    dpc_mppt_in_f32_t oc_in = {300.0f, 25.0f, 0.0f, 0u, 1u, 1u, 1u};
    dpc_mppt_fast_step_f32(&mppt, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, out.faults);
    oc_in.enable = 0u;
    dpc_mppt_fast_step_f32(&mppt, &oc_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mppt_clear_f32(&mppt));
    dpc_mppt_fast_step_f32(NULL, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_mppt_fast_step_f32(&mppt, NULL, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_mppt_fast_step_f32(&mppt, &oc_in, NULL);
}

/* ========================== 2. APP_CHARGER 多段电池充电器测试 ========================== */

static dpc_charger_cfg_f32_t make_charger_cfg(dpc_f32_t v_float)
{
    dpc_charger_cfg_f32_t cfg = {0};
    cfg.ts                    = 0.01f;
    cfg.v_min_detect          = 20.0f;
    cfg.v_precharge           = 42.0f;
    cfg.v_cv                  = 54.6f;
    cfg.v_float               = v_float;
    cfg.v_recharge            = 52.0f;
    cfg.v_cv_enter_tol        = 0.2f;
    cfg.v_trip                = 58.0f;
    cfg.i_trickle             = 2.0f;
    cfg.i_cc                  = 20.0f;
    cfg.i_term                = 1.5f;
    cfg.i_float               = (v_float > 0.0f) ? 3.0f : 0.0f;
    cfg.i_trip                = 30.0f;
    cfg.temp_ref_c            = 25.0f;
    cfg.temp_comp_v_c         = -0.08f;
    cfg.temp_min_c            = 0.0f;
    cfg.temp_max_c            = 75.0f;
    cfg.derate_start_c        = 50.0f;
    cfg.derate_end_c          = 70.0f;
    cfg.derate_min            = 0.2f;
    cfg.max_trickle_s         = 60.0f;
    cfg.max_charge_s          = 36000.0f;
    cfg.term_confirm          = 5u;
    return cfg;
}

static void test_charger_full_profile_derate_energy_and_faults(void)
{
    dpc_charger_f32_t     chg;
    dpc_charger_cfg_f32_t cfg = make_charger_cfg(0.0f);
    dpc_charger_out_f32_t out;

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_charger_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_charger_init_f32(&chg, NULL));
    cfg.v_cv = 40.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_charger_init_f32(&chg, &cfg));
    cfg = make_charger_cfg(0.0f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_init_f32(&chg, &cfg));

    /* 1) 完整周期：Trickle -> CC -> CV -> Complete -> Recharge */
    dpc_f32_t v_oc        = 38.0f;
    const dpc_f32_t r_int = 0.2f;
    dpc_f32_t i_bat       = 0.0f;
    uint32_t  saw_trickle = 0u;
    uint32_t  saw_cc      = 0u;
    uint32_t  saw_cv      = 0u;
    uint32_t  saw_done    = 0u;

    for (int k = 0; k < 2500; ++k)
    {
        const dpc_f32_t      v_bat = v_oc + i_bat * r_int;
        dpc_charger_in_f32_t in    = {v_bat, i_bat, 25.0f, 1u, 1u, 1u};
        dpc_charger_fast_step_f32(&chg, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        if (out.stage == DPC_CHG_STAGE_TRICKLE)
        {
            saw_trickle = 1u;
            TEST_ASSERT_FLOAT_WITHIN(1e-3f, 2.0f, out.i_ref);
        }
        else if (out.stage == DPC_CHG_STAGE_CC)
        {
            saw_cc = 1u;
            TEST_ASSERT_FLOAT_WITHIN(1e-3f, 20.0f, out.i_ref);
        }
        else if (out.stage == DPC_CHG_STAGE_CV)
        {
            saw_cv = 1u;
        }
        else if (out.stage == DPC_CHG_STAGE_COMPLETE)
        {
            saw_done = 1u;
            TEST_ASSERT_EQUAL_UINT32(0u, out.power_enable);
            break;
        }

        if (out.power_enable != 0u)
        {
            dpc_f32_t i_cv = (out.v_ref - v_oc) / r_int;
            if (i_cv < 0.0f)
            {
                i_cv = 0.0f;
            }
            i_bat = (i_cv < out.i_ref) ? i_cv : out.i_ref;
            /* 模拟小容量电池快速充起，便于在数千拍内完整遍历全部阶段。 */
            v_oc += i_bat * cfg.ts * 0.15f;
        }
        else
        {
            i_bat = 0.0f;
        }
    }
    TEST_ASSERT_EQUAL_UINT32(1u, saw_trickle);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_cc);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_cv);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_done);
    TEST_ASSERT_GREATER_THAN_FLOAT(0.1f, out.energy_wh);
    TEST_ASSERT_GREATER_THAN_FLOAT(0.002f, out.charge_ah);

    /* 电池静置跌落至复充门限以下 → 自动重入 CC */
    dpc_charger_in_f32_t rechg_in = {51.5f, 0.0f, 25.0f, 1u, 1u, 1u};
    dpc_charger_fast_step_f32(&chg, &rechg_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_CHG_STAGE_CC, out.stage);
    TEST_ASSERT_EQUAL_UINT32(1u, out.power_enable);

    /* 2) 温度电压补偿 + 高温降额（60 °C 位于 [50, 70] 中点，df = 0.6） */
    dpc_charger_in_f32_t hot_in = {48.0f, 10.0f, 60.0f, 1u, 1u, 1u};
    dpc_charger_fast_step_f32(&chg, &hot_in, &out);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.6f, out.derate_factor);
    TEST_ASSERT_FLOAT_WITHIN(1e-2f, 54.6f - 0.08f * 35.0f, out.v_ref);
    TEST_ASSERT_FLOAT_WITHIN(1e-2f, 20.0f * 0.6f, out.i_ref);
    TEST_ASSERT_NOT_EQUAL(0u, out.alarm_flags & DPC_CHG_ALARM_DERATING);

    /* 3) 浮充阶段配置验证 */
    cfg = make_charger_cfg(53.5f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_init_f32(&chg, &cfg));
    dpc_charger_in_f32_t fl_in = {54.5f, 0.8f, 25.0f, 1u, 1u, 1u};
    for (int k = 0; k < 10; ++k)
    {
        dpc_charger_fast_step_f32(&chg, &fl_in, &out);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_CHG_STAGE_FLOAT, out.stage);
    TEST_ASSERT_FLOAT_WITHIN(1e-2f, 53.5f, out.v_ref);
    TEST_ASSERT_FLOAT_WITHIN(1e-2f, 3.0f, out.i_ref);

    /* 4) 低温、高温、涓流超时、过压与过流跳闸 + 恢复 */
    dpc_charger_in_f32_t cold_in = {48.0f, 2.0f, -5.0f, 1u, 1u, 1u};
    dpc_charger_fast_step_f32(&chg, &cold_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_BUS, out.faults);
    TEST_ASSERT_NOT_EQUAL(0u, out.alarm_flags & DPC_CHG_ALARM_UNDERTEMP);
    cold_in.enable = 0u;
    dpc_charger_fast_step_f32(&chg, &cold_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_clear_f32(&chg));

    dpc_charger_in_f32_t ot_in = {48.0f, 2.0f, 80.0f, 1u, 1u, 1u};
    dpc_charger_fast_step_f32(&chg, &ot_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_BUS, out.faults);
    TEST_ASSERT_NOT_EQUAL(0u, out.alarm_flags & DPC_CHG_ALARM_OVERTEMP);
    ot_in.enable = 0u;
    dpc_charger_fast_step_f32(&chg, &ot_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_clear_f32(&chg));

    cfg               = make_charger_cfg(0.0f);
    cfg.max_trickle_s = 0.05f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_init_f32(&chg, &cfg));
    dpc_charger_in_f32_t trk_in = {35.0f, 1.0f, 25.0f, 1u, 1u, 1u};
    for (int k = 0; k < 10; ++k)
    {
        dpc_charger_fast_step_f32(&chg, &trk_in, &out);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_BUS, out.faults);
    TEST_ASSERT_NOT_EQUAL(0u, out.alarm_flags & DPC_CHG_ALARM_TIMEOUT);
    trk_in.enable = 0u;
    dpc_charger_fast_step_f32(&chg, &trk_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_clear_f32(&chg));

    dpc_charger_in_f32_t ov_in = {60.0f, 1.0f, 25.0f, 1u, 1u, 1u};
    dpc_charger_fast_step_f32(&chg, &ov_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERVOLTAGE, out.faults);
    dpc_charger_fast_step_f32(NULL, &ov_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_charger_fast_step_f32(&chg, NULL, &out);
    TEST_ASSERT_NOT_EQUAL(0u, out.faults & DPC_FAULT_INPUT);
    dpc_charger_fast_step_f32(&chg, &ov_in, NULL);
}

/* ========================== 3. APP_BIDIR_DCDC 双向 DC-DC 测试 ========================== */

static dpc_bidir_dcdc_cfg_f32_t make_bidir_cfg(void)
{
    dpc_bidir_dcdc_cfg_f32_t cfg = {0};
    cfg.ts                       = 5.0e-5f;
    cfg.hv_min                   = 300.0f;
    cfg.hv_trip                  = 460.0f;
    cfg.lv_min                   = 36.0f;
    cfg.lv_trip                  = 62.0f;
    cfg.i_charge_max             = 30.0f;
    cfg.i_discharge_max          = 30.0f;
    cfg.i_trip                   = 45.0f;
    cfg.p_charge_max             = 1200.0f;
    cfg.p_discharge_max          = 1200.0f;
    cfg.i_slew                   = 2000.0f;
    cfg.duty_min                 = 0.02f;
    cfg.duty_max                 = 0.95f;

    cfg.i_pi.kp      = 1.5f;
    cfg.i_pi.ki      = 1200.0f;
    cfg.i_pi.ts      = cfg.ts;
    cfg.i_pi.out_min = -350.0f;
    cfg.i_pi.out_max = 350.0f;

    cfg.v_hv_pi.kp      = 2.0f;
    cfg.v_hv_pi.ki      = 400.0f;
    cfg.v_hv_pi.ts      = cfg.ts;
    cfg.v_hv_pi.out_min = -35.0f;
    cfg.v_hv_pi.out_max = 35.0f;

    cfg.v_lv_pi.kp      = 2.0f;
    cfg.v_lv_pi.ki      = 400.0f;
    cfg.v_lv_pi.ts      = cfg.ts;
    cfg.v_lv_pi.out_min = -35.0f;
    cfg.v_lv_pi.out_max = 35.0f;
    return cfg;
}

static void test_bidir_dcdc_zero_cross_hv_reg_and_power_limit(void)
{
    dpc_bidir_dcdc_f32_t     dc;
    dpc_bidir_dcdc_cfg_f32_t cfg = make_bidir_cfg();
    dpc_bidir_dcdc_out_f32_t out;

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_bidir_dcdc_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_bidir_dcdc_init_f32(&dc, NULL));
    cfg.lv_min = 350.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_bidir_dcdc_init_f32(&dc, &cfg));
    cfg = make_bidir_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_bidir_dcdc_init_f32(&dc, &cfg));

    /* 1) 恒流模式：+15 A 充电（Buck）平滑过零切换至 -15 A 放电（Boost） */
    const dpc_f32_t ind_l = 1.0e-4f;
    const dpc_f32_t r_l   = 0.05f;
    dpc_f32_t       v_hv  = 400.0f;
    dpc_f32_t       v_lv  = 48.0f;
    dpc_f32_t       i_l   = 0.0f;

    for (int k = 0; k < 400; ++k)
    {
        dpc_bidir_dcdc_in_f32_t in = {v_hv, v_lv, i_l, 15.0f, 400.0f, 48.0f, DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
        dpc_bidir_dcdc_fast_step_f32(&dc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        i_l += ((out.duty_high * v_hv - v_lv - r_l * i_l) / ind_l) * cfg.ts;
    }
    TEST_ASSERT_FLOAT_WITHIN(0.3f, 15.0f, i_l);
    TEST_ASSERT_EQUAL_UINT32(DPC_BIDIR_FLOW_CHARGE, out.flow_dir);

    /* 直接反转指令至 -15 A，验证连续单占空比平滑过零无毛刺 */
    dpc_f32_t prev_d = out.duty_high;
    dpc_f32_t max_dd = 0.0f;
    for (int k = 0; k < 600; ++k)
    {
        dpc_bidir_dcdc_in_f32_t in = {v_hv, v_lv, i_l, -15.0f, 400.0f, 48.0f, DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
        dpc_bidir_dcdc_fast_step_f32(&dc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        const dpc_f32_t dd = fabsf(out.duty_high - prev_d);
        if (dd > max_dd)
        {
            max_dd = dd;
        }
        prev_d = out.duty_high;
        i_l += ((out.duty_high * v_hv - v_lv - r_l * i_l) / ind_l) * cfg.ts;
    }
    TEST_ASSERT_FLOAT_WITHIN(0.3f, -15.0f, i_l);
    TEST_ASSERT_EQUAL_UINT32(DPC_BIDIR_FLOW_DISCHARGE, out.flow_dir);
    TEST_ASSERT_LESS_THAN_FLOAT(0.05f, max_dd);

    /* 2) 功率限幅校验：V_lv = 50 V, P_max = 1200 W -> 电流参考上限应自动钳在 24 A（< i_charge_max=30 A） */
    dpc_bidir_dcdc_in_f32_t plim_in = {400.0f, 50.0f, 20.0f, 30.0f, 400.0f, 50.0f, DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
    for (int k = 0; k < 500; ++k)
    {
        dpc_bidir_dcdc_fast_step_f32(&dc, &plim_in, &out);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 24.0f, out.i_ref_active);

    /* 3) 高压母线稳压模式（HV_REG）：母线负载在 +800 W（放电）与 -600 W（回馈充电）间跳变 */
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_bidir_dcdc_init_f32(&dc, &cfg));
    const dpc_f32_t c_hv = 2.0e-3f;
    v_hv                 = 395.0f;
    v_lv                 = 48.0f;
    i_l                  = 0.0f;
    for (int k = 0; k < 1600; ++k)
    {
        const dpc_f32_t         p_bus_load = (k < 800) ? 800.0f : -600.0f;
        dpc_bidir_dcdc_in_f32_t in = {v_hv, v_lv, i_l, 0.0f, 400.0f, 48.0f, DPC_BIDIR_MODE_HV_REG, 1u, 1u, 1u};
        dpc_bidir_dcdc_fast_step_f32(&dc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        const dpc_f32_t i_hv_conv = -out.duty_high * i_l;
        const dpc_f32_t i_hv_load = p_bus_load / v_hv;
        i_l += ((out.duty_high * v_hv - v_lv - r_l * i_l) / ind_l) * cfg.ts;
        v_hv += ((i_hv_conv - i_hv_load) / c_hv) * cfg.ts;
        if (k == 799)
        {
            TEST_ASSERT_FLOAT_WITHIN(2.0f, 400.0f, v_hv);
            TEST_ASSERT_EQUAL_UINT32(DPC_BIDIR_FLOW_DISCHARGE, out.flow_dir);
        }
    }
    TEST_ASSERT_FLOAT_WITHIN(2.0f, 400.0f, v_hv);
    TEST_ASSERT_EQUAL_UINT32(DPC_BIDIR_FLOW_CHARGE, out.flow_dir);

    /* 4) 切换至低压稳压模式（LV_REG）无扰运行，再注入过流与过压故障并恢复 */
    const dpc_f32_t c_lv = 2.0e-3f;
    v_hv                 = 400.0f;
    v_lv                 = 48.0f;
    for (int k = 0; k < 1000; ++k)
    {
        dpc_bidir_dcdc_in_f32_t in = {v_hv, v_lv, i_l, 0.0f, 400.0f, 54.0f, DPC_BIDIR_MODE_LV_REG, 1u, 1u, 1u};
        dpc_bidir_dcdc_fast_step_f32(&dc, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        i_l += ((out.duty_high * v_hv - v_lv - r_l * i_l) / ind_l) * cfg.ts;
        v_lv += ((i_l - v_lv / 10.0f) / c_lv) * cfg.ts;
    }
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 54.0f, v_lv);

    dpc_bidir_dcdc_in_f32_t oc_in = {400.0f, 48.0f, -50.0f, 0.0f, 400.0f, 48.0f, DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
    dpc_bidir_dcdc_fast_step_f32(&dc, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, out.faults);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    oc_in.enable = 0u;
    dpc_bidir_dcdc_fast_step_f32(&dc, &oc_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_bidir_dcdc_clear_f32(&dc));
    dpc_bidir_dcdc_fast_step_f32(NULL, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_bidir_dcdc_fast_step_f32(&dc, NULL, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_bidir_dcdc_fast_step_f32(&dc, &oc_in, NULL);
}

/* ========================== 4. APP_VIENNA_PFC 三相三电平 Vienna 整流器测试 ========================== */

static dpc_vienna_pfc_cfg_f32_t make_vienna_cfg(void)
{
    dpc_vienna_pfc_cfg_f32_t cfg = {0};
    cfg.ts                       = 5.0e-5f;
    cfg.grid_nominal             = 311.127f;
    cfg.grid_min                 = 220.0f;
    cfg.grid_max                 = 390.0f;
    cfg.bus_min                  = 600.0f;
    cfg.bus_trip                 = 920.0f;
    cfg.half_bus_trip            = 480.0f;
    cfg.np_imbalance_trip        = 100.0f;
    cfg.np_inject_limit          = 0.25f;
    cfg.current_limit            = 40.0f;
    cfg.iq_limit                 = 5.0f;
    cfg.current_trip             = 60.0f;
    cfg.v_ref_slew               = 2000.0f;
    cfg.boost_l                  = 1.5e-3f;
    cfg.duty_guard               = 0.02f;
    cfg.lock_tol                 = 0.05f;
    cfg.lock_samples             = 100u;

    cfg.pll.ts        = cfg.ts;
    cfg.pll.kp        = 120.0f;
    cfg.pll.ki        = 6000.0f;
    cfg.pll.omega_nom = 314.159265f;
    cfg.pll.omega_min = 250.0f;
    cfg.pll.omega_max = 380.0f;

    cfg.vbus_pi.kp      = 0.35f;
    cfg.vbus_pi.ki      = 12.0f;
    cfg.vbus_pi.ts      = cfg.ts;
    cfg.vbus_pi.out_min = -5.0f;
    cfg.vbus_pi.out_max = 45.0f;

    cfg.np_pi.kp      = 0.008f;
    cfg.np_pi.ki      = 0.2f;
    cfg.np_pi.ts      = cfg.ts;
    cfg.np_pi.out_min = -0.25f;
    cfg.np_pi.out_max = 0.25f;

    cfg.id_pi.kp      = 12.0f;
    cfg.id_pi.ki      = 1500.0f;
    cfg.id_pi.ts      = cfg.ts;
    cfg.id_pi.out_min = -400.0f;
    cfg.id_pi.out_max = 400.0f;

    cfg.iq_pi.kp      = 12.0f;
    cfg.iq_pi.ki      = 1500.0f;
    cfg.iq_pi.ts      = cfg.ts;
    cfg.iq_pi.out_min = -400.0f;
    cfg.iq_pi.out_max = 400.0f;
    return cfg;
}

static void test_vienna_pfc_closed_loop_np_balance_and_faults(void)
{
    dpc_vienna_pfc_f32_t     vn;
    dpc_vienna_pfc_cfg_f32_t cfg = make_vienna_cfg();
    dpc_vienna_pfc_out_f32_t out;

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_vienna_pfc_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_vienna_pfc_init_f32(&vn, NULL));
    cfg.np_inject_limit = 0.6f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_vienna_pfc_init_f32(&vn, &cfg));
    cfg = make_vienna_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vienna_pfc_init_f32(&vn, &cfg));

    /* 三相 380 Vrms 电网 + 分裂母线（初始严重失衡：+430 V / -370 V，压差 60 V），目标 800 V，负载 ~10 kW */
    const dpc_f32_t ind_l  = 1.5e-3f;
    const dpc_f32_t r_l    = 0.1f;
    const dpc_f32_t c_half = 2.2e-3f;
    const dpc_f32_t r_load = 64.0f;
    const dpc_f32_t omega  = 314.159265f;
    const dpc_f32_t two_pi_3 = 2.09439510f;

    dpc_f32_t     v_pos = 430.0f;
    dpc_f32_t     v_neg = 370.0f;
    dpc_abc_f32_t i_abc = {0.0f, 0.0f, 0.0f};
    dpc_f32_t     theta = 0.35f;

    for (int k = 0; k < 6000; ++k)
    {
        dpc_abc_f32_t vg;
        vg.a = cfg.grid_nominal * cosf(theta);
        vg.b = cfg.grid_nominal * cosf(theta - two_pi_3);
        vg.c = cfg.grid_nominal * cosf(theta + two_pi_3);

        dpc_vienna_pfc_in_f32_t in = {vg, i_abc, v_pos, v_neg, 800.0f, 0.0f, 1u, 1u, 1u, 1u};
        dpc_vienna_pfc_fast_step_f32(&vn, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        if (out.pwm_enable != 0u)
        {
            /* 物理三电平 Vienna 平均模型：相端对中点电压由开关占空比 (1 - d_sw) 与电流极性决定。 */
            const dpc_f32_t m_a  = 1.0f - out.duty_sw.a;
            const dpc_f32_t m_b  = 1.0f - out.duty_sw.b;
            const dpc_f32_t m_c  = 1.0f - out.duty_sw.c;
            const dpc_f32_t va_n = (i_abc.a >= 0.0f) ? (m_a * v_pos) : (-m_a * v_neg);
            const dpc_f32_t vb_n = (i_abc.b >= 0.0f) ? (m_b * v_pos) : (-m_b * v_neg);
            const dpc_f32_t vc_n = (i_abc.c >= 0.0f) ? (m_c * v_pos) : (-m_c * v_neg);
            const dpc_f32_t v_cm = -(va_n + vb_n + vc_n) * (1.0f / 3.0f);

            i_abc.a += ((vg.a - (va_n + v_cm) - r_l * i_abc.a) / ind_l) * cfg.ts;
            i_abc.b += ((vg.b - (vb_n + v_cm) - r_l * i_abc.b) / ind_l) * cfg.ts;
            i_abc.c += ((vg.c - (vc_n + v_cm) - r_l * i_abc.c) / ind_l) * cfg.ts;

            dpc_f32_t i_p = 0.0f;
            dpc_f32_t i_m = 0.0f;
            if (i_abc.a >= 0.0f)
            {
                i_p += m_a * i_abc.a;
            }
            else
            {
                i_m += m_a * (-i_abc.a);
            }
            if (i_abc.b >= 0.0f)
            {
                i_p += m_b * i_abc.b;
            }
            else
            {
                i_m += m_b * (-i_abc.b);
            }
            if (i_abc.c >= 0.0f)
            {
                i_p += m_c * i_abc.c;
            }
            else
            {
                i_m += m_c * (-i_abc.c);
            }
            const dpc_f32_t i_load = (v_pos + v_neg) / r_load;
            v_pos += ((i_p - i_load) / c_half) * cfg.ts;
            v_neg += ((i_m - i_load) / c_half) * cfg.ts;
        }
        theta += omega * cfg.ts;
    }

    TEST_ASSERT_EQUAL_UINT32(1u, out.locked);
    TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
    /* 总母线电压收敛至 800 V ± 6 V */
    TEST_ASSERT_FLOAT_WITHIN(6.0f, 800.0f, v_pos + v_neg);
    /* 分裂母线中点压差从初始 60 V 收敛至 < 3 V */
    TEST_ASSERT_LESS_THAN_FLOAT(3.0f, fabsf(v_pos - v_neg));
    /* 高功率因数（有功 > 9000 W，无功占比 < 5%） */
    TEST_ASSERT_GREATER_THAN_FLOAT(9000.0f, out.active_p);
    TEST_ASSERT_LESS_THAN_FLOAT(0.05f * out.active_p, fabsf(out.reactive_q));

    /* 中点严重失衡故障（|v_pos - v_neg| >= 100 V）与恢复验证 */
    dpc_abc_f32_t           vg_ok    = {311.0f, -155.5f, -155.5f};
    dpc_abc_f32_t           i_zero   = {0.0f, 0.0f, 0.0f};
    dpc_vienna_pfc_in_f32_t imb_in   = {vg_ok, i_zero, 460.0f, 340.0f, 800.0f, 0.0f, 1u, 1u, 1u, 1u};
    dpc_vienna_pfc_fast_step_f32(&vn, &imb_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_BUS, out.faults);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_vienna_pfc_clear_f32(&vn));

    imb_in.enable = 0u;
    dpc_vienna_pfc_fast_step_f32(&vn, &imb_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vienna_pfc_clear_f32(&vn));

    /* 半母线过压、相过流、电网欠压与空指针防护 */
    dpc_vienna_pfc_in_f32_t ov_in = {vg_ok, i_zero, 490.0f, 400.0f, 800.0f, 0.0f, 1u, 1u, 1u, 1u};
    dpc_vienna_pfc_fast_step_f32(&vn, &ov_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERVOLTAGE, out.faults);
    ov_in.enable = 0u;
    dpc_vienna_pfc_fast_step_f32(&vn, &ov_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vienna_pfc_clear_f32(&vn));

    dpc_abc_f32_t           i_oc  = {65.0f, -32.5f, -32.5f};
    dpc_vienna_pfc_in_f32_t oc_in = {vg_ok, i_oc, 400.0f, 400.0f, 800.0f, 0.0f, 1u, 1u, 1u, 1u};
    dpc_vienna_pfc_fast_step_f32(&vn, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, out.faults);
    oc_in.enable = 0u;
    dpc_vienna_pfc_fast_step_f32(&vn, &oc_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vienna_pfc_clear_f32(&vn));

    dpc_abc_f32_t           vg_low = {100.0f, -50.0f, -50.0f};
    dpc_vienna_pfc_in_f32_t uv_in  = {vg_low, i_zero, 400.0f, 400.0f, 800.0f, 0.0f, 1u, 1u, 1u, 1u};
    dpc_vienna_pfc_fast_step_f32(&vn, &uv_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_BUS, out.faults);
    dpc_vienna_pfc_fast_step_f32(NULL, &uv_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_vienna_pfc_fast_step_f32(&vn, NULL, &out);
    TEST_ASSERT_NOT_EQUAL(0u, out.faults & DPC_FAULT_INPUT);
    dpc_vienna_pfc_fast_step_f32(&vn, &uv_in, NULL);
}

static void test_v160_energy_audit_regressions(void)
{
    /* 1. DPCK-06: 64-bit tick safety timeout must fire cleanly beyond f32 stagnation (2048 s @ 100 us). */
    dpc_charger_f32_t     chg;
    dpc_charger_cfg_f32_t ccfg = make_charger_cfg(0.0f);
    ccfg.ts                    = 1.0e-4f;
    ccfg.max_charge_s          = 2500.0f;
    ccfg.max_trickle_s         = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_init_f32(&chg, &ccfg));
    TEST_ASSERT_EQUAL_UINT64(25000000ULL, chg.max_chg_ticks);
    chg.elapsed_ticks          = 24999995ULL;
    dpc_charger_out_f32_t cout = {0};
    for (int k = 0; k < 10; ++k)
    {
        dpc_charger_in_f32_t cin = {48.0f, 5.0f, 25.0f, 1u, 1u, 1u};
        dpc_charger_fast_step_f32(&chg, &cin, &cout);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_BUS, cout.faults);
    TEST_ASSERT_NOT_EQUAL(0u, cout.alarm_flags & DPC_CHG_ALARM_TIMEOUT);
    TEST_ASSERT_GREATER_OR_EQUAL_FLOAT(2500.0f, chg.elapsed_s);

    /* 2. R03: High-temperature compensation must shift recharge threshold below v_cv_t (no COMPLETE->CC chatter). */
    ccfg = make_charger_cfg(0.0f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_init_f32(&chg, &ccfg));
    /* At 65 C: v_cv_t = 54.6 - 0.08 * 40 = 51.4 V (< nominal v_recharge=52.0 V!). */
    const dpc_f32_t v_cv_hot = 51.4f;
    for (int k = 0; k < 12; ++k)
    {
        dpc_charger_in_f32_t cin = {v_cv_hot, 0.5f, 65.0f, 1u, 1u, 1u};
        dpc_charger_fast_step_f32(&chg, &cin, &cout);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_CHG_STAGE_COMPLETE, cout.stage);
    /* Staying at v_cv_hot in COMPLETE must NOT bounce back to CC. */
    dpc_charger_in_f32_t rest_hot = {v_cv_hot, 0.0f, 65.0f, 1u, 1u, 1u};
    dpc_charger_fast_step_f32(&chg, &rest_hot, &cout);
    TEST_ASSERT_EQUAL_UINT32(DPC_CHG_STAGE_COMPLETE, cout.stage);

    /* 3. DPCK-15: Negative battery current during CV must NOT falsely terminate charging. */
    ccfg = make_charger_cfg(0.0f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_init_f32(&chg, &ccfg));
    dpc_charger_in_f32_t cv_enter = {54.5f, 5.0f, 25.0f, 1u, 1u, 1u};
    dpc_charger_fast_step_f32(&chg, &cv_enter, &cout); /* IDLE -> CC */
    dpc_charger_fast_step_f32(&chg, &cv_enter, &cout); /* CC -> CV */
    TEST_ASSERT_EQUAL_UINT32(DPC_CHG_STAGE_CV, cout.stage);
    for (int k = 0; k < 20; ++k)
    {
        dpc_charger_in_f32_t neg_i = {54.5f, -1.0f, 25.0f, 1u, 1u, 1u};
        dpc_charger_fast_step_f32(&chg, &neg_i, &cout);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_CHG_STAGE_CV, cout.stage);

    /* 4. R04: FLOAT stage must accumulate Wh and Ah. */
    ccfg = make_charger_cfg(53.5f);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_charger_init_f32(&chg, &ccfg));
    for (int k = 0; k < 10; ++k)
    {
        dpc_charger_in_f32_t fl_in = {54.5f, 0.8f, 25.0f, 1u, 1u, 1u};
        dpc_charger_fast_step_f32(&chg, &fl_in, &cout);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_CHG_STAGE_FLOAT, cout.stage);
    const dpc_f32_t wh_before = cout.energy_wh;
    const dpc_f32_t ah_before = cout.charge_ah;
    for (int k = 0; k < 200; ++k)
    {
        dpc_charger_in_f32_t fl_in = {53.5f, 2.0f, 25.0f, 1u, 1u, 1u};
        dpc_charger_fast_step_f32(&chg, &fl_in, &cout);
    }
    TEST_ASSERT_GREATER_THAN_FLOAT(wh_before + 0.01f, cout.energy_wh);
    TEST_ASSERT_GREATER_THAN_FLOAT(ah_before + 1.0e-4f, cout.charge_ah);

    /* 5. R07 + R08 + R09: Bidir DC-DC dynamic power limit on arming & ramp + bumpless mode switch + gain cap. */
    dpc_bidir_dcdc_f32_t     dc;
    dpc_bidir_dcdc_cfg_f32_t bcfg = make_bidir_cfg();
    bcfg.i_pi.kp                  = 1.0e9f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_bidir_dcdc_init_f32(&dc, &bcfg));
    bcfg = make_bidir_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_bidir_dcdc_init_f32(&dc, &bcfg));
    dpc_bidir_dcdc_out_f32_t bout = {0};
    /* Arming at i_l=28A, v_lv=50V, p_max=1200W -> i_hi = 24A must cap i_ref_active immediately! */
    dpc_bidir_dcdc_in_f32_t bin = {400.0f, 50.0f, 28.0f, 30.0f, 400.0f, 50.0f, DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
    dpc_bidir_dcdc_fast_step_f32(&dc, &bin, &bout);
    TEST_ASSERT_LESS_OR_EQUAL_FLOAT(24.01f, bout.i_ref_active);
    /* Sudden v_lv rise to 60 V -> p_max / 60 = 20 A; ramp output must immediately obey 20 A cap. */
    bin.v_lv = 60.0f;
    dpc_bidir_dcdc_fast_step_f32(&dc, &bin, &bout);
    TEST_ASSERT_LESS_OR_EQUAL_FLOAT(20.01f, bout.i_ref_active);
    /* Bumpless switch to HV_REG with non-zero voltage error (v_hv=395 vs ref=400, within PI integ bounds). */
    const dpc_f32_t prev_iref = bout.i_ref_active;
    bin.mode                  = DPC_BIDIR_MODE_HV_REG;
    bin.v_hv                  = 395.0f;
    dpc_bidir_dcdc_fast_step_f32(&dc, &bin, &bout);
    TEST_ASSERT_FLOAT_WITHIN(0.25f, prev_iref, bout.i_ref_active);
    TEST_ASSERT_TRUE((dc.v_hv_pi.integ >= dc.v_hv_pi.out_min) && (dc.v_hv_pi.integ <= dc.v_hv_pi.out_max));

    /* 6. NEW-06: MPPT slow-slew scan must wait for v_ramp to reach v_min before capturing best_scan_v. */
    dpc_mppt_f32_t     mppt;
    dpc_mppt_cfg_f32_t mcfg = make_mppt_cfg(DPC_MPPT_ALGO_PO);
    mcfg.v_init             = 300.0f;
    mcfg.v_slew             = 1000.0f; /* 1 V/tick -> takes 180 ticks to reach v_min=120 V */
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mppt_init_f32(&mppt, &mcfg));
    dpc_mppt_out_f32_t mout = {0};
    for (int k = 0; k < 50; ++k)
    {
        dpc_mppt_in_f32_t min = {mppt.v_ramp.value, pv_single_peak_i(mppt.v_ramp.value), 0.0f, (k < 15) ? 1u : 0u, 1u,
                                 1u, 1u};
        dpc_mppt_fast_step_f32(&mppt, &min, &mout);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_MPPT_STATE_SCAN, mout.state);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-3f, mcfg.v_min, mout.v_target);
}

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_mppt_po_inc_scan_curtail_and_faults);
    RUN_TEST(test_charger_full_profile_derate_energy_and_faults);
    RUN_TEST(test_bidir_dcdc_zero_cross_hv_reg_and_power_limit);
    RUN_TEST(test_vienna_pfc_closed_loop_np_balance_and_faults);
    RUN_TEST(test_v160_energy_audit_regressions);
    return UNITY_END();
}
