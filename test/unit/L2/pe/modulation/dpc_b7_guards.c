/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_b7_guards.c
 *  @brief B7 全部 13 个调制模块的逐字段非法参数、NaN/Inf、未初始化与安全输出检验。
 */
#include "dpc_b7_guards.h"
#include "L2/pe/modulation/dpc_burst_f32.h"
#include "L2/pe/modulation/dpc_deadtime_comp_f32.h"
#include "L2/pe/modulation/dpc_dither_f32.h"
#include "L2/pe/modulation/dpc_dpwm_f32.h"
#include "L2/pe/modulation/dpc_interleave_f32.h"
#include "L2/pe/modulation/dpc_minpulse_f32.h"
#include "L2/pe/modulation/dpc_overmod_f32.h"
#include "L2/pe/modulation/dpc_pfm_f32.h"
#include "L2/pe/modulation/dpc_phase_shift_eps_f32.h"
#include "L2/pe/modulation/dpc_phase_shift_f32.h"
#include "L2/pe/modulation/dpc_spwm_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/modulation/dpc_thi_f32.h"
#include "dpc_test_nonfinite_f32.h"
#include "unity.h"
#include <stddef.h>

static void assert_neutral_abc(const dpc_abc_f32_t *duty)
{
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.5f, duty->a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.5f, duty->b);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.5f, duty->c);
}

void test_b7_guards_existing(void)
{
    const dpc_f32_t    nan_v = DPC_TEST_NAN_F32;
    const dpc_f32_t    inf_v = DPC_TEST_INF_F32;
    const dpc_ab_f32_t ok_ab = {0.2f, 0.1f};
    const dpc_ab_f32_t bad_a = {nan_v, 0.0f};
    const dpc_ab_f32_t bad_b = {0.0f, inf_v};
    const dpc_ab_f32_t big_a = {2.1f, 0.0f};
    const dpc_ab_f32_t big_b = {0.0f, -2.1f};
    dpc_abc_f32_t      duty;

    /* SVPWM checked & sector */
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_svpwm_run_checked_f32(&ok_ab, 0.0f, DPC_SVPWM_MODE_7SEG, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_svpwm_run_checked_f32(NULL, 0.0f, DPC_SVPWM_MODE_7SEG, &duty));
    assert_neutral_abc(&duty);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_svpwm_run_checked_f32(&bad_a, 0.0f, DPC_SVPWM_MODE_7SEG, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_svpwm_run_checked_f32(&bad_b, 0.0f, DPC_SVPWM_MODE_7SEG, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_svpwm_run_checked_f32(&ok_ab, nan_v, DPC_SVPWM_MODE_7SEG, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_svpwm_run_checked_f32(&big_a, 0.0f, DPC_SVPWM_MODE_7SEG, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_svpwm_run_checked_f32(&big_b, 0.0f, DPC_SVPWM_MODE_7SEG, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_svpwm_run_checked_f32(&ok_ab, -0.01f, DPC_SVPWM_MODE_7SEG, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_svpwm_run_checked_f32(&ok_ab, 0.5f, DPC_SVPWM_MODE_7SEG, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_svpwm_run_checked_f32(&ok_ab, 0.0f, 3u, &duty));

    dpc_svpwm_sector_out_f32_t sec_out;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_svpwm_sector_f32(&ok_ab, 0.0f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_svpwm_sector_f32(NULL, 0.0f, &sec_out));
    assert_neutral_abc(&sec_out.duty);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, sec_out.t0);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_svpwm_sector_f32(&ok_ab, 0.5f, &sec_out));

    /* Deadtime Comp */
    dpc_deadtime_comp_f32_t dt = {0.0f, 0.0f};
    dpc_f32_t               d1 = 0.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_init_f32(NULL, 0.02f, 0.5f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_init_f32(&dt, nan_v, 0.5f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_init_f32(&dt, 0.02f, inf_v));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_init_f32(&dt, -0.01f, 0.5f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_init_f32(&dt, 0.11f, 0.5f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_init_f32(&dt, 0.02f, 0.5e-6f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_init_f32(&dt, 0.02f, 2.0e6f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 1.0f, 0.02f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run_checked_f32(NULL, 0.5f, 1.0f, 0.02f, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 1.0f, 0.02f, &d1));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.5f, d1);
    dt.amount   = nan_v;
    dt.inv_band = 1.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 1.0f, 0.02f, &d1));
    dt.amount   = 0.01f;
    dt.inv_band = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 1.0f, 0.02f, &d1));
    dt.amount   = -0.01f;
    dt.inv_band = 1.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 1.0f, 0.02f, &d1));
    dt.amount = 0.2f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 1.0f, 0.02f, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_deadtime_comp_init_f32(&dt, 0.02f, 0.5f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run_checked_f32(&dt, nan_v, 0.5f, 0.02f, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, inf_v, 0.02f, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 0.5f, nan_v, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_run_checked_f32(&dt, -0.01f, 0.5f, 0.02f, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_run_checked_f32(&dt, 1.01f, 0.5f, 0.02f, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 2.0e6f, 0.02f, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 0.5f, -0.01f, &d1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_run_checked_f32(&dt, 0.5f, 0.5f, 0.5f, &d1));

    const dpc_abc_f32_t ok_abc   = {0.5f, 0.5f, 0.5f};
    const dpc_abc_f32_t ok_cur   = {1.0f, -1.0f, 0.0f};
    const dpc_abc_f32_t bad_b_d  = {0.5f, 1.5f, 0.5f};
    const dpc_abc_f32_t bad_c_d  = {0.5f, 0.5f, -0.1f};
    const dpc_abc_f32_t bad_a_d  = {nan_v, 0.5f, 0.5f};
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run3_f32(&dt, &ok_abc, &ok_cur, 0.02f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run3_f32(&dt, NULL, &ok_cur, 0.02f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run3_f32(&dt, &ok_abc, NULL, 0.02f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_deadtime_comp_run3_f32(&dt, &bad_a_d, &ok_cur, 0.02f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_run3_f32(&dt, &bad_b_d, &ok_cur, 0.02f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_deadtime_comp_run3_f32(&dt, &bad_c_d, &ok_cur, 0.02f, &duty));
    assert_neutral_abc(&duty);

    /* Phase Shift SPS & EPS */
    dpc_phase_shift_out_f32_t sps_out;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_phase_shift_run_checked_f32(0.1f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_phase_shift_run_checked_f32(nan_v, &sps_out));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, sps_out.duty);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_phase_shift_run_checked_f32(-0.26f, &sps_out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_phase_shift_run_checked_f32(0.26f, &sps_out));

    dpc_phase_shift_eps_out_f32_t eps_out;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_phase_shift_eps_run_checked_f32(0.1f, 0.05f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_phase_shift_eps_run_checked_f32(nan_v, 0.05f, &eps_out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_phase_shift_eps_run_checked_f32(0.1f, inf_v, &eps_out));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, eps_out.duty);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_phase_shift_eps_run_checked_f32(-0.26f, 0.05f, &eps_out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_phase_shift_eps_run_checked_f32(0.26f, 0.05f, &eps_out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_phase_shift_eps_run_checked_f32(0.1f, -0.01f, &eps_out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_phase_shift_eps_run_checked_f32(0.1f, 0.21f, &eps_out));

    /* PFM */
    dpc_pfm_f32_t           pfm    = {0};
    const dpc_pfm_cfg_f32_t pcfg   = {1.0e-4f, 150000.0f, 80000.0f, 200000.0f, 1.0e7f};
    dpc_pfm_cfg_f32_t       bad_pc = pcfg;
    dpc_f32_t               pf     = 0.0f;
    dpc_f32_t               pp     = 0.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_init_f32(NULL, &pcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_init_f32(&pfm, NULL));
    bad_pc.ts = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc         = pcfg;
    bad_pc.initial = inf_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc          = pcfg;
    bad_pc.freq_min = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc          = pcfg;
    bad_pc.freq_max = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc      = pcfg;
    bad_pc.slew = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc    = pcfg;
    bad_pc.ts = 0.5e-6f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc    = pcfg;
    bad_pc.ts = 0.02f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc          = pcfg;
    bad_pc.freq_min = 50.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc          = pcfg;
    bad_pc.freq_max = 600000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc          = pcfg;
    bad_pc.freq_max = 80000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc         = pcfg;
    bad_pc.initial = 70000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc         = pcfg;
    bad_pc.initial = 210000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc      = pcfg;
    bad_pc.slew = 0.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));
    bad_pc      = pcfg;
    bad_pc.slew = 2.0e8f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_init_f32(&pfm, &bad_pc));

    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_pfm_run_f32(NULL, 100000.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_pfm_run_f32(&pfm, 100000.0f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_reset_f32(NULL, 100000.0f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_pfm_reset_f32(&pfm, 100000.0f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_step_f32(&pfm, 100000.0f, NULL, &pp));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_step_f32(&pfm, 100000.0f, &pf, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_step_f32(NULL, 100000.0f, &pf, &pp));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_pfm_step_f32(&pfm, 100000.0f, &pf, &pp));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_pfm_init_f32(&pfm, &pcfg));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-3f, 150000.0f, dpc_pfm_run_f32(&pfm, nan_v));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_reset_f32(&pfm, nan_v));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_reset_f32(&pfm, 70000.0f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_pfm_reset_f32(&pfm, 210000.0f));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_pfm_step_f32(&pfm, inf_v, &pf, &pp));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, pf);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, pp);

    /* Interleave */
    dpc_interleave_f32_t il = {0};
    dpc_f32_t            ph = 0.0f;
    dpc_f32_t            arr[4];
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_interleave_init_f32(NULL, 3u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_init_f32(&il, 1u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_init_f32(&il, 17u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_interleave_set_count_f32(NULL, 2u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_interleave_set_count_f32(&il, 2u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_interleave_phase_checked_f32(&il, 0u, 0.0f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_interleave_phase_checked_f32(NULL, 0u, 0.0f, &ph));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_interleave_phase_checked_f32(&il, 0u, 0.0f, &ph));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_interleave_run_f32(&il, 0.0f, NULL, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_interleave_run_f32(NULL, 0.0f, arr, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_interleave_run_f32(&il, 0.0f, arr, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_interleave_init_f32(&il, 3u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_set_count_f32(&il, 0u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_set_count_f32(&il, 17u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_interleave_phase_checked_f32(&il, 0u, nan_v, &ph));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_phase_checked_f32(&il, 3u, 0.0f, &ph));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_phase_checked_f32(&il, 0u, -0.01f, &ph));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_phase_checked_f32(&il, 0u, 1.0f, &ph));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_interleave_run_f32(&il, inf_v, arr, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_run_f32(&il, 0.0f, arr, 2u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_run_f32(&il, -0.1f, arr, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_interleave_run_f32(&il, 1.0f, arr, 4u));

    /* Burst */
    dpc_burst_f32_t           burst = {0};
    const dpc_burst_cfg_f32_t bcfg  = {0.2f, 0.4f, 2u, 2u};
    dpc_burst_cfg_f32_t       bad_bcfg;
    uint32_t                  gate = 1u;
    dpc_burst_reset_f32(NULL);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_burst_init_f32(NULL, &bcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_burst_init_f32(&burst, NULL));
    bad_bcfg           = bcfg;
    bad_bcfg.enter_off = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_burst_init_f32(&burst, &bad_bcfg));
    bad_bcfg         = bcfg;
    bad_bcfg.exit_on = inf_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_burst_init_f32(&burst, &bad_bcfg));
    bad_bcfg           = bcfg;
    bad_bcfg.enter_off = -0.1f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_init_f32(&burst, &bad_bcfg));
    bad_bcfg           = bcfg;
    bad_bcfg.enter_off = 0.4f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_init_f32(&burst, &bad_bcfg));
    bad_bcfg         = bcfg;
    bad_bcfg.exit_on = 1.1f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_init_f32(&burst, &bad_bcfg));
    bad_bcfg        = bcfg;
    bad_bcfg.min_on = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_init_f32(&burst, &bad_bcfg));
    bad_bcfg        = bcfg;
    bad_bcfg.min_on = 1000001u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_init_f32(&burst, &bad_bcfg));
    bad_bcfg         = bcfg;
    bad_bcfg.min_off = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_init_f32(&burst, &bad_bcfg));
    bad_bcfg         = bcfg;
    bad_bcfg.min_off = 1000001u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_init_f32(&burst, &bad_bcfg));

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_burst_step_f32(&burst, 0.5f, 1u, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_burst_step_f32(NULL, 0.5f, 1u, &gate));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_burst_step_f32(&burst, 0.5f, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(0u, gate);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_init_f32(&burst, &bcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.8f, 1u, &gate));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.8f, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(1u, gate);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_burst_step_f32(&burst, nan_v, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(0u, gate);
    TEST_ASSERT_EQUAL_UINT32(0u, burst.gate);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_step_f32(&burst, -0.01f, 1u, &gate));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_step_f32(&burst, 1.01f, 1u, &gate));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_burst_step_f32(&burst, 0.5f, 2u, &gate));
}

void test_b7_guards_new(void)
{
    const dpc_f32_t     nan_v  = DPC_TEST_NAN_F32;
    const dpc_f32_t     inf_v  = DPC_TEST_INF_F32;
    const dpc_ab_f32_t  ok_ab  = {0.3f, 0.1f};
    const dpc_abc_f32_t ok_abc = {0.3f, -0.1f, -0.2f};
    dpc_abc_f32_t       duty;

    /* SPWM */
    dpc_spwm_1ph_out_f32_t s1;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_1ph_run_f32(0.0f, 0.0f, DPC_SPWM_BIPOLAR, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_1ph_run_f32(nan_v, 0.0f, DPC_SPWM_BIPOLAR, &s1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_1ph_run_f32(0.0f, inf_v, DPC_SPWM_BIPOLAR, &s1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_1ph_run_f32(2.1f, 0.0f, DPC_SPWM_BIPOLAR, &s1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_1ph_run_f32(0.0f, -0.01f, DPC_SPWM_BIPOLAR, &s1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_1ph_run_f32(0.0f, 0.5f, DPC_SPWM_BIPOLAR, &s1));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_1ph_run_f32(0.0f, 0.0f, 2u, &s1));

    const dpc_abc_f32_t bad_abc_a = {nan_v, 0.0f, 0.0f};
    const dpc_abc_f32_t bad_abc_b = {0.0f, inf_v, 0.0f};
    const dpc_abc_f32_t bad_abc_c = {0.0f, 0.0f, nan_v};
    const dpc_abc_f32_t big_abc_a = {2.1f, 0.0f, 0.0f};
    const dpc_abc_f32_t big_abc_b = {0.0f, -2.1f, 0.0f};
    const dpc_abc_f32_t big_abc_c = {0.0f, 0.0f, 2.1f};
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_abc_run_f32(&ok_abc, 0.0f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_abc_run_f32(NULL, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_abc_run_f32(&bad_abc_a, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_abc_run_f32(&bad_abc_b, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_abc_run_f32(&bad_abc_c, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_abc_run_f32(&ok_abc, nan_v, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_abc_run_f32(&big_abc_a, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_abc_run_f32(&big_abc_b, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_abc_run_f32(&big_abc_c, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_abc_run_f32(&ok_abc, -0.01f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_abc_run_f32(&ok_abc, 0.5f, &duty));

    const dpc_ab_f32_t bad_ab_a = {nan_v, 0.0f};
    const dpc_ab_f32_t bad_ab_b = {0.0f, inf_v};
    const dpc_ab_f32_t big_ab_a = {2.1f, 0.0f};
    const dpc_ab_f32_t big_ab_b = {0.0f, -2.1f};
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_ab_run_f32(&ok_ab, 0.0f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_ab_run_f32(NULL, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_ab_run_f32(&bad_ab_a, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_ab_run_f32(&bad_ab_b, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_spwm_3ph_ab_run_f32(&ok_ab, nan_v, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_ab_run_f32(&big_ab_a, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_ab_run_f32(&big_ab_b, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_ab_run_f32(&ok_ab, -0.01f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_spwm_3ph_ab_run_f32(&ok_ab, 0.5f, &duty));

    /* Minpulse */
    dpc_minpulse_f32_t           mp    = {0};
    const dpc_minpulse_cfg_f32_t mcfg  = {0.05f, DPC_MINPULSE_SNAP, 0u};
    dpc_minpulse_cfg_f32_t       bad_m = mcfg;
    dpc_f32_t                    mo    = 0.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_init_f32(NULL, &mcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_init_f32(&mp, NULL));
    bad_m.min_duty = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_init_f32(&mp, &bad_m));
    bad_m.min_duty = -0.01f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_minpulse_init_f32(&mp, &bad_m));
    bad_m.min_duty = 0.26f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_minpulse_init_f32(&mp, &bad_m));
    bad_m      = mcfg;
    bad_m.mode = 2u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_minpulse_init_f32(&mp, &bad_m));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_run_f32(&mp, 0.5f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_run_f32(NULL, 0.5f, &mo));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_minpulse_run_f32(&mp, 0.5f, &mo));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_minpulse_init_f32(&mp, &mcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_run_f32(&mp, nan_v, &mo));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_minpulse_run_f32(&mp, -0.01f, &mo));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_minpulse_run_f32(&mp, 1.01f, &mo));
    const dpc_abc_f32_t d_ok    = {0.5f, 0.5f, 0.5f};
    const dpc_abc_f32_t d_bad_a = {1.1f, 0.5f, 0.5f};
    const dpc_abc_f32_t d_bad_b = {0.5f, -0.1f, 0.5f};
    const dpc_abc_f32_t d_bad_c = {0.5f, 0.5f, nan_v};
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_run3_f32(&mp, &d_ok, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_run3_f32(&mp, NULL, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_minpulse_run3_f32(&mp, &d_bad_a, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_minpulse_run3_f32(&mp, &d_bad_b, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_minpulse_run3_f32(&mp, &d_bad_c, &duty));

    /* DPWM */
    dpc_dpwm_out_f32_t dout;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dpwm_run_f32(&ok_ab, 0.0f, DPC_DPWM_1, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dpwm_run_f32(NULL, 0.0f, DPC_DPWM_1, &dout));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dpwm_run_f32(&bad_ab_a, 0.0f, DPC_DPWM_1, &dout));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dpwm_run_f32(&bad_ab_b, 0.0f, DPC_DPWM_1, &dout));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dpwm_run_f32(&ok_ab, nan_v, DPC_DPWM_1, &dout));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dpwm_run_f32(&big_ab_a, 0.0f, DPC_DPWM_1, &dout));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dpwm_run_f32(&big_ab_b, 0.0f, DPC_DPWM_1, &dout));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dpwm_run_f32(&ok_ab, -0.01f, DPC_DPWM_1, &dout));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dpwm_run_f32(&ok_ab, 0.5f, DPC_DPWM_1, &dout));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dpwm_run_f32(&ok_ab, 0.0f, 6u, &dout));

    /* THI */
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_ab_run_f32(&ok_ab, DPC_THI_K3_OPT_F32, 0.0f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_ab_run_f32(NULL, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_ab_run_f32(&bad_ab_a, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_ab_run_f32(&bad_ab_b, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_ab_run_f32(&ok_ab, nan_v, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_ab_run_f32(&ok_ab, DPC_THI_K3_OPT_F32, inf_v, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_ab_run_f32(&big_ab_a, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_ab_run_f32(&big_ab_b, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_ab_run_f32(&ok_ab, -0.01f, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_ab_run_f32(&ok_ab, 0.26f, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_ab_run_f32(&ok_ab, DPC_THI_K3_OPT_F32, -0.01f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_ab_run_f32(&ok_ab, DPC_THI_K3_OPT_F32, 0.5f, &duty));

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_angle_run_f32(0.5f, 0.1f, DPC_THI_K3_OPT_F32, 0.0f, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_angle_run_f32(nan_v, 0.1f, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_angle_run_f32(0.5f, inf_v, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_angle_run_f32(0.5f, 0.1f, nan_v, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_thi_angle_run_f32(0.5f, 0.1f, DPC_THI_K3_OPT_F32, nan_v, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_angle_run_f32(-0.01f, 0.1f, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_angle_run_f32(1.01f, 0.1f, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_angle_run_f32(0.5f, 7.0f, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_angle_run_f32(0.5f, 0.1f, -0.01f, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_angle_run_f32(0.5f, 0.1f, 0.26f, 0.0f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_angle_run_f32(0.5f, 0.1f, DPC_THI_K3_OPT_F32, -0.01f, &duty));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_thi_angle_run_f32(0.5f, 0.1f, DPC_THI_K3_OPT_F32, 0.5f, &duty));

    /* Overmod */
    dpc_overmod_f32_t           om    = {0};
    const dpc_overmod_cfg_f32_t ocfg  = {1.0f, 1u, 0u};
    dpc_overmod_cfg_f32_t       bad_o = ocfg;
    dpc_overmod_out_f32_t       ores;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_overmod_init_f32(NULL, &ocfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_overmod_init_f32(&om, NULL));
    bad_o.max_mi = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_overmod_init_f32(&om, &bad_o));
    bad_o.max_mi = 0.8f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_overmod_init_f32(&om, &bad_o));
    bad_o.max_mi = 1.05f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_overmod_init_f32(&om, &bad_o));
    bad_o              = ocfg;
    bad_o.enable_mode2 = 2u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_overmod_init_f32(&om, &bad_o));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_overmod_run_f32(&om, &ok_ab, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_overmod_run_f32(NULL, &ok_ab, &ores));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_overmod_run_f32(&om, &ok_ab, &ores));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_overmod_init_f32(&om, &ocfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_overmod_run_f32(&om, NULL, &ores));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_overmod_run_f32(&om, &bad_ab_a, &ores));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_overmod_run_f32(&om, &bad_ab_b, &ores));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_overmod_run_f32(&om, &big_ab_a, &ores));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_overmod_run_f32(&om, &big_ab_b, &ores));

    /* Dither */
    dpc_dither_f32_t           dither = {0};
    const dpc_dither_cfg_f32_t dcfg   = {100000.0f, 0.05f, 90000.0f, 110000.0f, 4u, 1u, DPC_DITHER_TRIANGLE, 0u};
    dpc_dither_cfg_f32_t       bad_d;
    dpc_f32_t                  df = 0.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_init_f32(NULL, &dcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_init_f32(&dither, NULL));
    bad_d       = dcfg;
    bad_d.f_nom = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.depth = inf_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_min = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_max = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_nom = 50.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_nom = 600000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.depth = 0.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.depth = 0.11f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_min = 50.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_max = 600000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_max = 90000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_nom = 85000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d       = dcfg;
    bad_d.f_nom = 115000.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d      = dcfg;
    bad_d.mode = 2u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d             = dcfg;
    bad_d.half_period = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d             = dcfg;
    bad_d.half_period = 10001u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));
    bad_d      = dcfg;
    bad_d.mode = DPC_DITHER_PRBS;
    bad_d.seed = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_init_f32(&dither, &bad_d));

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_reset_f32(NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_dither_reset_f32(&dither));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_run_f32(&dither, 1u, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_dither_run_f32(NULL, 1u, &df));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_dither_run_f32(&dither, 1u, &df));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_init_f32(&dither, &dcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_dither_run_f32(&dither, 2u, &df));
}
