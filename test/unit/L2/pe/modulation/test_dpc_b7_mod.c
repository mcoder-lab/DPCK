/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b7_mod.c
 *  @brief B7 通用调制 13 模块 f32/f64 黄金向量、物理守恒、过调制基波与边界验收。
 */
#include "dpc_b7_guards.h"
#include "dpc_b7_vectors.h"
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
#if DPC_CFG_ENABLE_F64
#include "L2/pe/modulation/dpc_burst_f64.h"
#include "L2/pe/modulation/dpc_deadtime_comp_f64.h"
#include "L2/pe/modulation/dpc_dither_f64.h"
#include "L2/pe/modulation/dpc_dpwm_f64.h"
#include "L2/pe/modulation/dpc_interleave_f64.h"
#include "L2/pe/modulation/dpc_minpulse_f64.h"
#include "L2/pe/modulation/dpc_overmod_f64.h"
#include "L2/pe/modulation/dpc_pfm_f64.h"
#include "L2/pe/modulation/dpc_phase_shift_eps_f64.h"
#include "L2/pe/modulation/dpc_phase_shift_f64.h"
#include "L2/pe/modulation/dpc_spwm_f64.h"
#include "L2/pe/modulation/dpc_svpwm_f64.h"
#include "L2/pe/modulation/dpc_thi_f64.h"
#endif
#include "dpc_test_fp.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_svpwm_spwm_dpwm_thi_golden_f32(void)
{
    const dpc_f32_t guard = 0.02f;
    for (uint32_t k = 0u; k < 12u; ++k)
    {
        const dpc_ab_f32_t vec = {dpc_b7_ab_in_f32[2u * k], dpc_b7_ab_in_f32[2u * k + 1u]};
        dpc_abc_f32_t      raw;
        dpc_abc_f32_t      d7;
        dpc_abc_f32_t      d5min;
        dpc_abc_f32_t      d5max;
        dpc_abc_f32_t      dsp;
        dpc_abc_f32_t      dthi;
        dpc_abc_f32_t      dthi_ang;
        dpc_svpwm_sector_out_f32_t sec;

        dpc_svpwm_run_f32(&vec, guard, &raw);
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_run_checked_f32(&vec, guard, DPC_SVPWM_MODE_7SEG, &d7));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_run_checked_f32(&vec, guard, DPC_SVPWM_MODE_5SEG_MIN, &d5min));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_run_checked_f32(&vec, guard, DPC_SVPWM_MODE_5SEG_MAX, &d5max));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_sector_f32(&vec, guard, &sec));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_spwm_3ph_ab_run_f32(&vec, guard, &dsp));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_thi_ab_run_f32(&vec, DPC_THI_K3_OPT_F32, guard, &dthi));
        TEST_ASSERT_EQUAL_INT16(
            DPC_OK, dpc_thi_angle_run_f32(0.5f, dpc_b7_angles_f32[k], DPC_THI_K3_OPT_F32, guard, &dthi_ang));

        const uint32_t b = 3u * k;
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv7_f32[b], raw.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv7_f32[b + 1u], raw.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv7_f32[b + 2u], raw.c);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv7_f32[b], d7.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv7_f32[b + 1u], d7.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv7_f32[b + 2u], d7.c);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv5_min_f32[b], d5min.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv5_min_f32[b + 1u], d5min.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv5_min_f32[b + 2u], d5min.c);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv5_max_f32[b], d5max.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv5_max_f32[b + 1u], d5max.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_sv5_max_f32[b + 2u], d5max.c);

        /* 扇区法七段式与 min-max 零序注入线性区完全一致。 */
        TEST_ASSERT_EQUAL_UINT16((uint16_t)(k / 2u + 1u), sec.sector);
        TEST_ASSERT_EQUAL_UINT16(0u, sec.overmod);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 1.0f, sec.t1 + sec.t2 + sec.t0);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, d7.a, sec.duty.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, d7.b, sec.duty.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, d7.c, sec.duty.c);

        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_spwm3_f32[b], dsp.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_spwm3_f32[b + 1u], dsp.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_spwm3_f32[b + 2u], dsp.c);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_thi_out_f32[b], dthi.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_thi_out_f32[b + 1u], dthi.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_thi_out_f32[b + 2u], dthi.c);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dthi.a, dthi_ang.a);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dthi.b, dthi_ang.b);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, dthi.c, dthi_ang.c);

        /* 验证 6 种 DPWM 黄金向量及线电压守恒。 */
        dpc_dpwm_out_f32_t dp_min;
        dpc_dpwm_out_f32_t dp_max;
        dpc_dpwm_out_f32_t dp0;
        dpc_dpwm_out_f32_t dp1;
        dpc_dpwm_out_f32_t dp2;
        dpc_dpwm_out_f32_t dp3;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dpwm_run_f32(&vec, guard, DPC_DPWM_MIN, &dp_min));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dpwm_run_f32(&vec, guard, DPC_DPWM_MAX, &dp_max));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dpwm_run_f32(&vec, guard, DPC_DPWM_0, &dp0));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dpwm_run_f32(&vec, guard, DPC_DPWM_1, &dp1));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dpwm_run_f32(&vec, guard, DPC_DPWM_2, &dp2));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dpwm_run_f32(&vec, guard, DPC_DPWM_3, &dp3));

        TEST_ASSERT_EQUAL_UINT16(0u, dp_min.clamp_high);
        TEST_ASSERT_EQUAL_UINT16(1u, dp_max.clamp_high);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, d5min.a, dp_min.duty.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, d5max.b, dp_max.duty.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm0_f32[b], dp0.duty.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm0_f32[b + 1u], dp0.duty.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm0_f32[b + 2u], dp0.duty.c);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm1_f32[b], dp1.duty.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm1_f32[b + 1u], dp1.duty.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm1_f32[b + 2u], dp1.duty.c);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm2_f32[b], dp2.duty.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm2_f32[b + 1u], dp2.duty.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm2_f32[b + 2u], dp2.duty.c);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm3_f32[b], dp3.duty.a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm3_f32[b + 1u], dp3.duty.b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_dpwm3_f32[b + 2u], dp3.duty.c);

        /* 线电压守恒：SVPWM / DPWM1 / THI 线间占空比差与反 Clarke 一致。 */
        const dpc_f32_t vab = d7.a - d7.b;
        const dpc_f32_t vbc = d7.b - d7.c;
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, vab, dp1.duty.a - dp1.duty.b);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, vbc, dp1.duty.b - dp1.duty.c);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, vab, dthi.a - dthi.b);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-5f, vbc, dthi.b - dthi.c);
    }

    /* SVPWM 零矢量默认分支与超六边形比例缩放分支；THI 零矢量分母保护分支。 */
    const dpc_ab_f32_t         zero_ab = {0.0f, 0.0f};
    const dpc_ab_f32_t         over_ab = {0.9f, 0.4f};
    dpc_svpwm_sector_out_f32_t sec;
    dpc_abc_f32_t              duty;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_sector_f32(&zero_ab, 0.0f, &sec));
    TEST_ASSERT_EQUAL_UINT16(1u, sec.sector);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, sec.t0);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_sector_f32(&over_ab, 0.0f, &sec));
    TEST_ASSERT_EQUAL_UINT16(1u, sec.overmod);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, sec.t1 + sec.t2);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_thi_ab_run_f32(&zero_ab, DPC_THI_K3_OPT_F32, 0.0f, &duty));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.5f, duty.a);

    /* SPWM 单相双极性/单极性与三相 abc。 */
    for (uint32_t i = 0u; i < 6u; ++i)
    {
        dpc_spwm_1ph_out_f32_t bi;
        dpc_spwm_1ph_out_f32_t uni;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_spwm_1ph_run_f32(dpc_b7_spwm1_mods_f32[i], 0.05f, DPC_SPWM_BIPOLAR, &bi));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_spwm_1ph_run_f32(dpc_b7_spwm1_mods_f32[i], 0.05f, DPC_SPWM_UNIPOLAR, &uni));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_spwm1_bi_f32[2u * i], bi.leg_a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_spwm1_bi_f32[2u * i + 1u], bi.leg_b);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_spwm1_uni_f32[2u * i], uni.leg_a);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b7_spwm1_uni_f32[2u * i + 1u], uni.leg_b);
    }
    const dpc_abc_f32_t abc_mod = {0.6f, -0.4f, 0.0f};
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_spwm_3ph_abc_run_f32(&abc_mod, 0.02f, &duty));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.8f, duty.a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.3f, duty.b);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.5f, duty.c);
}

static void test_minpulse_deadtime_sps_eps_interleave_pfm_burst_dither_f32(void)
{
    /* Minpulse clamp & snap */
    const dpc_minpulse_cfg_f32_t mc_cfg = {0.08f, DPC_MINPULSE_CLAMP, 0u};
    const dpc_minpulse_cfg_f32_t ms_cfg = {0.08f, DPC_MINPULSE_SNAP, 0u};
    dpc_minpulse_f32_t           mc;
    dpc_minpulse_f32_t           ms;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_minpulse_init_f32(&mc, &mc_cfg));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_minpulse_init_f32(&ms, &ms_cfg));
    for (uint32_t i = 0u; i < 8u; ++i)
    {
        dpc_f32_t oc = 0.0f;
        dpc_f32_t os = 0.0f;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_minpulse_run_f32(&mc, dpc_b7_mp_in_f32[i], &oc));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_minpulse_run_f32(&ms, dpc_b7_mp_in_f32[i], &os));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, dpc_b7_mp_clamp_f32[i], oc);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, dpc_b7_mp_snap_f32[i], os);
    }
    const dpc_abc_f32_t d_in = {0.02f, 0.5f, 0.98f};
    dpc_abc_f32_t       d_out;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_minpulse_run3_f32(&ms, &d_in, &d_out));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, d_out.a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.5f, d_out.b);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, d_out.c);

    /* Deadtime 3-phase checked */
    dpc_deadtime_comp_f32_t dt;
    const dpc_abc_f32_t     dt_d = {0.5f, 0.5f, 0.5f};
    const dpc_abc_f32_t     dt_i = {1.0f, -0.25f, -2.0f};
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_deadtime_comp_init_f32(&dt, 0.02f, 0.5f));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_deadtime_comp_run3_f32(&dt, &dt_d, &dt_i, 0.02f, &d_out));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.52f, d_out.a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.49f, d_out.b);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.48f, d_out.c);

    /* SPS & EPS checked + 退化一致性 + EPS 内联全部回绕分支 */
    dpc_phase_shift_out_f32_t     sps;
    dpc_phase_shift_eps_out_f32_t eps;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_phase_shift_run_checked_f32(0.15f, &sps));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.15f, sps.secondary);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_phase_shift_run_checked_f32(-0.15f, &sps));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.85f, sps.secondary);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_phase_shift_eps_run_checked_f32(-0.15f, 0.0f, &eps));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, sps.secondary, eps.secondary_a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.35f, eps.secondary_b);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_phase_shift_eps_run_checked_f32(0.2f, 0.1f, &eps));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.3f, eps.secondary_a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.6f, eps.secondary_b);
    dpc_phase_shift_eps_run_f32(0.9f, 0.2f, &eps);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.1f, eps.secondary_a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.2f, eps.secondary_b);
    dpc_phase_shift_eps_run_f32(-0.4f, 0.2f, &eps);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.8f, eps.secondary_a);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.9f, eps.secondary_b);

    /* Interleave 动态切相 + checked + run */
    dpc_interleave_f32_t il;
    dpc_f32_t            phases[4];
    dpc_f32_t            ph = 0.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_interleave_init_f32(&il, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_interleave_run_f32(&il, 0.3f, phases, 4u));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.3f, phases[0]);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.55f, phases[1]);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.8f, phases[2]);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.05f, phases[3]);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_interleave_set_count_f32(&il, 1u));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_interleave_phase_checked_f32(&il, 0u, 0.4f, &ph));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.4f, ph);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_interleave_set_count_f32(&il, 2u));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_interleave_phase_checked_f32(&il, 1u, 0.7f, &ph));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.2f, ph);

    /* PFM 黄金序列 + reset */
    const dpc_pfm_cfg_f32_t pcfg = {1.0e-4f, 150000.0f, 80000.0f, 200000.0f, 1.0e7f};
    dpc_pfm_f32_t           pfm;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_pfm_init_f32(&pfm, &pcfg));
    for (uint32_t i = 0u; i < 6u; ++i)
    {
        dpc_f32_t freq   = 0.0f;
        dpc_f32_t period = 0.0f;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_pfm_step_f32(&pfm, dpc_b7_pfm_req_f32[i], &freq, &period));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-2f, dpc_b7_pfm_f_f32[i], freq);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-9f, dpc_b7_pfm_p_f32[i], period);
    }
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_pfm_reset_f32(&pfm, 190000.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-2f, 190000.0f, pfm.frequency);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-2f, 190000.0f, dpc_pfm_run_f32(&pfm, 190000.0f));

    /* Burst 迟滞、最短驻留与复位 */
    const dpc_burst_cfg_f32_t bcfg = {0.2f, 0.5f, 2u, 2u};
    dpc_burst_f32_t           burst;
    uint32_t                  gate = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_init_f32(&burst, &bcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.6f, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(0u, gate);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.6f, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(1u, gate);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.1f, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(1u, gate);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.3f, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(1u, gate);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.1f, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(0u, gate);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.1f, 1u, &gate));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.1f, 1u, &gate));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.8f, 1u, &gate));
    TEST_ASSERT_EQUAL_UINT32(1u, gate);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_burst_step_f32(&burst, 0.8f, 0u, &gate));
    TEST_ASSERT_EQUAL_UINT32(0u, gate);
    dpc_burst_reset_f32(&burst);
    TEST_ASSERT_EQUAL_UINT32(0u, burst.dwell);

    /* Dither 三角波与 PRBS 黄金序列、enable=0 保持与复位复现性 */
    const dpc_dither_cfg_f32_t dt_cfg = {100000.0f, 0.05f, 90000.0f, 110000.0f, 4u, 0u, DPC_DITHER_TRIANGLE, 0u};
    const dpc_dither_cfg_f32_t dp_cfg = {100000.0f, 0.05f, 90000.0f, 110000.0f, 1u, 0x12345678u, DPC_DITHER_PRBS, 0u};
    dpc_dither_f32_t           dt_mod;
    dpc_dither_f32_t           dp_mod;
    dpc_f32_t                  df = 0.0f;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_init_f32(&dt_mod, &dt_cfg));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_init_f32(&dp_mod, &dp_cfg));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_run_f32(&dt_mod, 0u, &df));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-2f, 100000.0f, df);
    for (uint32_t i = 0u; i < 10u; ++i)
    {
        dpc_f32_t ft = 0.0f;
        dpc_f32_t fp = 0.0f;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_run_f32(&dt_mod, 1u, &ft));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_run_f32(&dp_mod, 1u, &fp));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-1f, dpc_b7_dither_tri_f32[i], ft);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-1f, dpc_b7_dither_prbs_f32[i], fp);
    }
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_reset_f32(&dp_mod));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_run_f32(&dp_mod, 1u, &df));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-1f, dpc_b7_dither_prbs_f32[0], df);
}

static void test_overmod_golden_and_fundamental_f32(void)
{
    const dpc_overmod_cfg_f32_t cfg = {1.0f, 1u, 0u};
    dpc_overmod_f32_t           om;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_overmod_init_f32(&om, &cfg));
    for (uint32_t i = 0u; i < 8u; ++i)
    {
        const dpc_ab_f32_t    vec = {dpc_b7_om_in_f32[2u * i], dpc_b7_om_in_f32[2u * i + 1u]};
        dpc_overmod_out_f32_t res;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_overmod_run_f32(&om, &vec, &res));
        TEST_ASSERT_EQUAL_UINT16(dpc_b7_om_region[i], res.region);
        TEST_ASSERT_FLOAT_WITHIN(1.0e-4f, dpc_b7_om_mi_f32[i], res.mi);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-4f, dpc_b7_om_out_f32[2u * i], res.out.alpha);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-4f, dpc_b7_om_out_f32[2u * i + 1u], res.out.beta);
    }

    /* 仅限模式 I 限制验证与六步负角/扇区边缘覆盖。 */
    const dpc_overmod_cfg_f32_t cfg_m1 = {1.0f, 0u, 0u};
    dpc_overmod_f32_t           om_m1;
    dpc_overmod_out_f32_t       res;
    const dpc_ab_f32_t          high_v = {0.7f, -0.0001f};
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_overmod_init_f32(&om_m1, &cfg_m1));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_overmod_run_f32(&om_m1, &high_v, &res));
    TEST_ASSERT_EQUAL_UINT16(DPC_OVERMOD_MODE1, res.region);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-4f, DPC_OVERMOD_MI_MODE12_F32, res.mi);

    /* 72 点整周期离散傅里叶基波检验：Mode I / Mode II / 六步基波幅值误差 < 0.3%，且下游 SVPWM 不溢出。 */
    const dpc_f32_t targets[3] = {0.93f, 0.975f, 1.0f};
    for (uint32_t t = 0u; t < 3u; ++t)
    {
        const dpc_f32_t radius = targets[t] * (2.0f / DPC_PI_F32);
        dpc_f32_t       acc    = 0.0f;
        for (uint32_t k = 0u; k < 72u; ++k)
        {
            const dpc_f32_t  ang = ((dpc_f32_t)k + 0.5f) * (DPC_TWO_PI_F32 / 72.0f);
            dpc_sincos_f32_t sc;
            dpc_trig_sincos_f32(dpc_angle_wrap_pm_pi_f32(ang), &sc);
            const dpc_ab_f32_t vec = {radius * sc.cos, radius * sc.sin};
            TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_overmod_run_f32(&om, &vec, &res));
            acc += res.out.alpha * sc.cos + res.out.beta * sc.sin;

            dpc_svpwm_sector_out_f32_t sec;
            TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_sector_f32(&res.out, 0.0f, &sec));
            TEST_ASSERT_TRUE(sec.t1 + sec.t2 <= 1.001f);
        }
        const dpc_f32_t mi_meas = (acc / 72.0f) * DPC_HALF_PI_F32;
        TEST_ASSERT_FLOAT_WITHIN(0.003f, targets[t], mi_meas);
    }
}

#if DPC_CFG_ENABLE_F64
static void test_b7_golden_f64(void)
{
    for (uint32_t k = 0u; k < 12u; ++k)
    {
        const dpc_ab_f64_t vec = {dpc_b7_ab_in_f64[2u * k], dpc_b7_ab_in_f64[2u * k + 1u]};
        dpc_abc_f64_t      d7;
        dpc_abc_f64_t      dthi;
        dpc_dpwm_out_f64_t dp1;
        dpc_svpwm_sector_out_f64_t sec;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_run_checked_f64(&vec, 0.02, DPC_SVPWM_MODE_7SEG, &d7));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_svpwm_sector_f64(&vec, 0.02, &sec));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dpwm_run_f64(&vec, 0.02, DPC_DPWM_1, &dp1));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_thi_ab_run_f64(&vec, DPC_THI_K3_OPT_F64, 0.02, &dthi));
        const uint32_t b = 3u * k;
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, dpc_b7_sv7_f64[b], d7.a);
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, dpc_b7_sv7_f64[b + 1u], sec.duty.b);
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, dpc_b7_dpwm1_f64[b + 2u], dp1.duty.c);
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, dpc_b7_thi_out_f64[b], dthi.a);
    }

    const dpc_overmod_cfg_f64_t ocfg = {1.0, 1u, 0u};
    dpc_overmod_f64_t           om;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_overmod_init_f64(&om, &ocfg));
    for (uint32_t i = 0u; i < 8u; ++i)
    {
        const dpc_ab_f64_t    vec = {dpc_b7_om_in_f64[2u * i], dpc_b7_om_in_f64[2u * i + 1u]};
        dpc_overmod_out_f64_t res;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_overmod_run_f64(&om, &vec, &res));
        TEST_ASSERT_EQUAL_UINT16(dpc_b7_om_region[i], res.region);
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, dpc_b7_om_out_f64[2u * i], res.out.alpha);
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, dpc_b7_om_out_f64[2u * i + 1u], res.out.beta);
    }

    const dpc_dither_cfg_f64_t dp_cfg = {100000.0, 0.05, 90000.0, 110000.0, 1u, 0x12345678u, DPC_DITHER_PRBS, 0u};
    dpc_dither_f64_t           dp_mod;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_init_f64(&dp_mod, &dp_cfg));
    for (uint32_t i = 0u; i < 10u; ++i)
    {
        dpc_f64_t fp = 0.0;
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_dither_run_f64(&dp_mod, 1u, &fp));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b7_dither_prbs_f64[i], fp);
    }

    dpc_spwm_1ph_out_f64_t s1;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_spwm_1ph_run_f64(0.5, 0.05, DPC_SPWM_BIPOLAR, &s1));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, 0.75, s1.leg_a);
    const dpc_minpulse_cfg_f64_t mcfg = {0.08, DPC_MINPULSE_SNAP, 0u};
    dpc_minpulse_f64_t           mp;
    dpc_f64_t                    mo = 0.0;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_minpulse_init_f64(&mp, &mcfg));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_minpulse_run_f64(&mp, 0.06, &mo));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, 0.08, mo);
}
#endif

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_svpwm_spwm_dpwm_thi_golden_f32);
    RUN_TEST(test_minpulse_deadtime_sps_eps_interleave_pfm_burst_dither_f32);
    RUN_TEST(test_overmod_golden_and_fundamental_f32);
    RUN_TEST(test_b7_guards_existing);
    RUN_TEST(test_b7_guards_new);
#if DPC_CFG_ENABLE_F64
    RUN_TEST(test_b7_golden_f64);
#endif
    return UNITY_END();
}
