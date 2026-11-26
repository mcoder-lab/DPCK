/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief 新能源与储能 L3 全部 3 个应用模块可运行闭环示例套件（MPPT / Charger / Bidir DC-DC）。
 */
#include "L3/app/power/energy/dpc_bidir_dcdc_f32.h"
#include "L3/app/power/energy/dpc_charger_f32.h"
#include "L3/app/power/energy/dpc_mppt_f32.h"

#include <math.h>
#include <stdio.h>

/* 近似光伏阵列 I-V 特性（Voc ≈ 400 V, Isc = 10 A, Vmpp ≈ 330 V, Pmpp ≈ 3000 W）。 */
static dpc_f32_t pv_array_current(dpc_f32_t v)
{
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

/* 1. 光伏 MPPT：P&O 最大功率点追踪 + 1500W 限功率回退。 */
static int demo_mppt(void)
{
    dpc_mppt_cfg_f32_t cfg = {0};
    cfg.ts                 = 1.0e-3f;
    cfg.update_div         = 10u;
    cfg.algo               = DPC_MPPT_ALGO_INC;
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

    dpc_mppt_f32_t     mppt;
    dpc_mppt_out_f32_t out = {0};
    if (dpc_mppt_init_f32(&mppt, &cfg) != DPC_OK)
    {
        return 1;
    }
    dpc_f32_t v_pv    = cfg.v_init;
    dpc_f32_t p_track = 0.0f;
    for (int k = 0; k < 2500; ++k)
    {
        const dpc_f32_t   i_pv = pv_array_current(v_pv);
        const dpc_f32_t   plim = (k < 1500) ? 0.0f : 1500.0f;
        dpc_mppt_in_f32_t in   = {v_pv, i_pv, plim, 0u, 1u, 1u, 1u};
        dpc_mppt_fast_step_f32(&mppt, &in, &out);
        if (out.faults != 0u)
        {
            return 2;
        }
        v_pv += 0.4f * (out.v_ref - v_pv);
        if (k == 1499)
        {
            p_track = v_pv * pv_array_current(v_pv);
        }
    }
    const dpc_f32_t p_curtail = v_pv * pv_array_current(v_pv);
    if ((p_track < 2700.0f) || (p_curtail > 1650.0f))
    {
        return 3;
    }
    printf("  [PASS] APP_MPPT       : INC P_mpp=%.1fW -> Curtail P=%.1fW (Vpv=%.1fV)\n", (double)p_track,
           (double)p_curtail, (double)v_pv);
    return 0;
}

/* 2. 多段电池充电器：PRECHARGE -> CC -> CV -> FLOAT 全流程 + 温补与能量累计。 */
static int demo_charger(void)
{
    dpc_charger_cfg_f32_t cfg = {0};
    cfg.ts                    = 0.01f;
    cfg.v_min_detect          = 20.0f;
    cfg.v_precharge           = 42.0f;
    cfg.v_cv                  = 54.6f;
    cfg.v_float               = 53.5f;
    cfg.v_recharge            = 52.0f;
    cfg.v_cv_enter_tol        = 0.2f;
    cfg.v_trip                = 58.0f;
    cfg.i_trickle             = 2.0f;
    cfg.i_cc                  = 20.0f;
    cfg.i_term                = 1.5f;
    cfg.i_float               = 3.0f;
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

    dpc_charger_f32_t     chg;
    dpc_charger_out_f32_t out = {0};
    if (dpc_charger_init_f32(&chg, &cfg) != DPC_OK)
    {
        return 10;
    }

    dpc_f32_t v_bat     = 38.0f; /* 深度放电电芯 -> 先走预充 */
    dpc_f32_t i_bat     = 2.0f;
    uint32_t  saw_pre   = 0u;
    uint32_t  saw_cc    = 0u;
    uint32_t  saw_cv    = 0u;
    uint32_t  saw_float = 0u;
    for (int k = 0; k < 200; ++k)
    {
        dpc_charger_in_f32_t in = {v_bat, i_bat, 25.0f, 1u, 1u, 1u};
        dpc_charger_fast_step_f32(&chg, &in, &out);
        if (out.faults != 0u)
        {
            return 11;
        }
        if (out.stage == DPC_CHG_STAGE_TRICKLE)
        {
            saw_pre = 1u;
            i_bat   = out.i_ref;
            v_bat += 0.35f;
        }
        else if (out.stage == DPC_CHG_STAGE_CC)
        {
            saw_cc = 1u;
            i_bat  = out.i_ref;
            v_bat += 0.45f;
        }
        else if (out.stage == DPC_CHG_STAGE_CV)
        {
            saw_cv = 1u;
            v_bat  = out.v_ref;
            i_bat *= 0.72f;
        }
        else if (out.stage == DPC_CHG_STAGE_FLOAT)
        {
            saw_float = 1u;
            v_bat     = out.v_ref;
            i_bat     = 0.2f;
        }
    }
    if ((saw_pre == 0u) || (saw_cc == 0u) || (saw_cv == 0u) || (saw_float == 0u))
    {
        return 12;
    }
    printf("  [PASS] APP_CHARGER    : TRICKLE->CC->CV->FLOAT complete (V=%.2fV, Ah=%.4f, Wh=%.2f)\n", (double)out.v_ref,
           (double)out.charge_ah, (double)out.energy_wh);
    return 0;
}

/* 3. 双向同步半桥 DC-DC：+10A 充电无缝过零切至 -10A 放电。 */
static int demo_bidir_dcdc(void)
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
    cfg.i_pi                     = (dpc_pi_cfg_f32_t){1.5f, 1200.0f, cfg.ts, -350.0f, 350.0f};
    cfg.v_hv_pi                  = (dpc_pi_cfg_f32_t){2.0f, 400.0f, cfg.ts, -35.0f, 35.0f};
    cfg.v_lv_pi                  = (dpc_pi_cfg_f32_t){2.0f, 400.0f, cfg.ts, -35.0f, 35.0f};

    dpc_bidir_dcdc_f32_t     dc;
    dpc_bidir_dcdc_out_f32_t out = {0};
    if (dpc_bidir_dcdc_init_f32(&dc, &cfg) != DPC_OK)
    {
        return 20;
    }

    const dpc_f32_t v_hv  = 400.0f;
    const dpc_f32_t v_lv  = 48.0f;
    dpc_f32_t       i_l   = 0.0f;
    dpc_f32_t       i_chg = 0.0f;
    for (int k = 0; k < 2000; ++k)
    {
        const dpc_f32_t         i_cmd = (k < 1000) ? 10.0f : -10.0f;
        dpc_bidir_dcdc_in_f32_t in    = {v_hv, v_lv, i_l, i_cmd, 400.0f, 48.0f, DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
        dpc_bidir_dcdc_fast_step_f32(&dc, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 21;
        }
        /* 连续半桥电感模型：L = 100 uH, rL = 0.05 Ohm */
        i_l += cfg.ts * (out.duty_high * v_hv - v_lv - 0.05f * i_l) / 100.0e-6f;
        if (k == 999)
        {
            i_chg = i_l;
        }
    }
    if ((i_chg < 9.0f) || (i_l > -9.0f))
    {
        return 22;
    }
    printf("  [PASS] APP_BIDIR_DCDC : Charge +%.2fA <-> Discharge %.2fA (duty_hi=%.3f)\n", (double)i_chg, (double)i_l,
           (double)out.duty_high);
    return 0;
}

int main(void)
{
    printf("=== DPCK v2.0.0 Energy & Storage Suite (3/3 L3 modules) ===\n");
    if (demo_mppt() != 0)
    {
        return 1;
    }
    if (demo_charger() != 0)
    {
        return 2;
    }
    if (demo_bidir_dcdc() != 0)
    {
        return 3;
    }
    printf("PASS host_energy_suite: all 3 energy topologies verified.\n");
    return 0;
}
