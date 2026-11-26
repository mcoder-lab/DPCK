/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief DC-DC 变换器 L3 全部 7 个应用模块可运行闭环示例套件。
 *  @details 依次演示 Buck（含预偏置启动）、交错 Buck（含均流与切相）、FSBB（三区平滑切换）、
 *           PSFB（含轻载 Burst）、DAB SPS、DAB EPS 与 LLC 谐振变频闭环。
 */
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "L3/app/power/dcdc/dpc_buck_il_f32.h"
#include "L3/app/power/dcdc/dpc_dab_eps_f32.h"
#include "L3/app/power/dcdc/dpc_dab_sps_f32.h"
#include "L3/app/power/dcdc/dpc_fsbb_f32.h"
#include "L3/app/power/dcdc/dpc_llc_f32.h"
#include "L3/app/power/dcdc/dpc_psfb_f32.h"

#include <stdio.h>

/* 1. 同步 Buck：演示 6V 输出预偏置无冲击启动至 12V（v2.0.0 L3-11 特性）。 */
static int demo_buck_prebiased(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_buck_cfg_f32_t cfg = {0};
    cfg.mode               = DPC_BUCK_CURRENT_MODE;
    cfg.ts                 = ts;
    cfg.slew               = 2000.0f;
    cfg.v_in_min           = 20.0f;
    cfg.v_in_max           = 65.0f;
    cfg.v_out_trip         = 18.0f;
    cfg.current_trip       = 15.0f;
    cfg.outer              = (dpc_pi_cfg_f32_t){0.8f, 600.0f, ts, 0.0f, 12.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.04f, 400.0f, ts, 0.0f, 0.90f};

    dpc_buck_f32_t     buck;
    dpc_buck_out_f32_t out = {0};
    if (dpc_buck_init_f32(&buck, &cfg) != DPC_OK)
    {
        return 1;
    }

    dpc_f32_t vout       = 6.0f; /* 预充电容初始 6V */
    dpc_f32_t il         = 0.0f;
    dpc_f32_t first_ramp = 0.0f;
    for (uint32_t k = 0u; k < 2000u; ++k)
    {
        const dpc_buck_in_f32_t in = {48.0f, vout, il, 12.0f, 1u, 1u};
        dpc_buck_fast_step_f32(&buck, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 2;
        }
        if (k == 0u)
        {
            first_ramp = out.ramp_ref;
        }
        il += ts * (out.duty * 48.0f - vout - 0.15f * il) / 47.0e-6f;
        vout += ts * (il - vout / 2.0f) / 100.0e-6f;
    }
    if ((first_ramp < 5.9f) || (vout < 11.6f) || (vout > 12.4f))
    {
        return 3;
    }
    printf("  [PASS] APP_BUCK       : Pre-biased %.2fV -> %.2fV (IL=%.2fA, duty=%.3f)\n", (double)first_ramp,
           (double)vout, (double)il, (double)out.duty);
    return 0;
}

/* 2. 三相交错并联 Buck：非对称 DCR 精确均流 + 轻载自动切相至 1 相。 */
static int demo_buck_interleaved(void)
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

    dpc_buck_il_f32_t     ilb;
    dpc_buck_il_out_f32_t out = {0};
    if (dpc_buck_il_init_f32(&ilb, &cfg) != DPC_OK)
    {
        return 10;
    }
    const dpc_f32_t dcr[3] = {0.10f, 0.20f, 0.30f};
    dpc_f32_t       iph[3] = {0.0f, 0.0f, 0.0f};
    dpc_f32_t       vout   = 0.0f;
    uint32_t        ph_hi  = 0u;
    uint32_t        ph_lo  = 0u;
    for (uint32_t k = 0u; k < 6000u; ++k)
    {
        const dpc_f32_t      r_ld = (k < 3000u) ? 1.0f : 12.0f;
        dpc_buck_il_in_f32_t in   = {48.0f, vout, {iph[0], iph[1], iph[2], 0.0f}, 12.0f, 1u, 1u};
        dpc_buck_il_fast_step_f32(&ilb, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 11;
        }
        dpc_f32_t isum = 0.0f;
        for (uint32_t p = 0u; p < 3u; ++p)
        {
            if (out.phase_enable[p] != 0u)
            {
                iph[p] += ts * ((out.duty[p] * 48.0f - vout - dcr[p] * iph[p]) / 47.0e-6f);
            }
            else
            {
                iph[p] *= 0.90f;
            }
            isum += iph[p];
        }
        vout += ts * ((isum - vout / r_ld) / 1000.0e-6f);
        if (k == 2999u)
        {
            ph_hi = out.active_phases;
        }
        if (k == 5999u)
        {
            ph_lo = out.active_phases;
        }
    }
    if ((ph_hi != 3u) || (ph_lo != 1u) || (vout < 11.5f) || (vout > 12.5f))
    {
        return 12;
    }
    printf("  [PASS] APP_BUCK_IL    : Vout=%.2fV, phase shedding %u -> %u active phases\n", (double)vout,
           (unsigned)ph_hi, (unsigned)ph_lo);
    return 0;
}

/* 3. 四开关升降压（FSBB）：48V(Buck) -> 24V(Buck-Boost) -> 16V(Boost) 全区稳压 24V。 */
static int demo_fsbb(void)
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

    dpc_fsbb_f32_t     fsbb;
    dpc_fsbb_out_f32_t out = {0};
    if (dpc_fsbb_init_f32(&fsbb, &cfg) != DPC_OK)
    {
        return 20;
    }
    dpc_f32_t il = 0.0f, vout = 0.0f;
    uint32_t  seen = 0u;
    for (uint32_t k = 0u; k < 9000u; ++k)
    {
        const dpc_f32_t         vin = (k < 3000u) ? 48.0f : ((k < 6000u) ? 24.0f : 16.0f);
        const dpc_fsbb_in_f32_t in  = {vin, vout, il, 24.0f, 1u, 1u};
        dpc_fsbb_fast_step_f32(&fsbb, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 21;
        }
        seen |= (UINT32_C(1) << out.region);
        il += ts * (out.duty_buck * vin - (1.0f - out.duty_boost) * vout - 0.1f * il) / 47.0e-6f;
        vout += ts * ((1.0f - out.duty_boost) * il - vout / 6.0f) / 100.0e-6f;
    }
    if ((seen != 7u) || (vout < 23.4f) || (vout > 24.6f))
    {
        return 22;
    }
    printf("  [PASS] APP_FSBB       : Buck/BB/Boost all 3 regions visited, Vout=%.2fV (d_bk=%.2f, d_bs=%.2f)\n",
           (double)vout, (double)out.duty_buck, (double)out.duty_boost);
    return 0;
}

/* 4. 移相全桥（PSFB）：400V -> 48V 稳压 + 轻载 Burst 节能。 */
static int demo_psfb(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_psfb_cfg_f32_t cfg = {0};
    cfg.ts                 = ts;
    cfg.slew               = 9600.0f;
    cfg.v_in_min           = 320.0f;
    cfg.v_in_max           = 450.0f;
    cfg.v_out_trip         = 68.0f;
    cfg.i_pri_trip         = 15.0f;
    cfg.i_out_trip         = 30.0f;
    cfg.duty_eff_max       = 0.85f;
    cfg.burst_ref_max      = 20.0f;
    cfg.burst_enable       = 1u;
    cfg.burst              = (dpc_burst_cfg_f32_t){0.08f, 0.16f, 20u, 20u};
    cfg.outer              = (dpc_pi_cfg_f32_t){0.5f, 400.0f, ts, 0.0f, 20.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.05f, 300.0f, ts, 0.0f, 0.85f};

    dpc_psfb_f32_t     psfb;
    dpc_psfb_out_f32_t out = {0};
    if (dpc_psfb_init_f32(&psfb, &cfg) != DPC_OK)
    {
        return 30;
    }
    dpc_f32_t i_out = 0.0f, vout = 0.0f;
    uint32_t  burst_offs = 0u;
    for (uint32_t k = 0u; k < 6000u; ++k)
    {
        const dpc_f32_t         r_ld = (k < 3500u) ? 4.8f : 80.0f;
        const dpc_psfb_in_f32_t in   = {400.0f, vout, 0.20f * i_out, i_out, 48.0f, 1u, 1u, 1u};
        dpc_psfb_fast_step_f32(&psfb, &in, &out);
        if (out.faults != 0u)
        {
            return 31;
        }
        if (out.burst_gate == 0u)
        {
            ++burst_offs;
        }
        const dpc_f32_t v_sec = (out.pwm_enable != 0u) ? (0.20f * 400.0f * out.effective_duty) : 0.0f;
        i_out += ts * (v_sec - vout - 0.1f * i_out) / 40.0e-6f;
        if (i_out < 0.0f)
        {
            i_out = 0.0f;
        }
        vout += ts * (i_out - vout / r_ld) / 470.0e-6f;
    }
    if ((vout < 46.5f) || (vout > 49.5f) || (burst_offs == 0u))
    {
        return 32;
    }
    printf("  [PASS] APP_PSFB       : 400V->%.2fV, phase=%.3f, light-load burst_off=%u ticks\n", (double)vout,
           (double)out.lagging_phase, (unsigned)burst_offs);
    return 0;
}

/* 5 & 6. 双有源桥（DAB SPS 与 DAB EPS）：单移相与扩展移相闭环稳压。 */
static int demo_dab_sps_and_eps(void)
{
    const dpc_f32_t       ts   = 50.0e-6f;
    dpc_dab_sps_cfg_f32_t scfg = {0};
    scfg.ts                    = ts;
    scfg.slew                  = 350.0f;
    scfg.primary_min           = 30.0f;
    scfg.primary_max           = 60.0f;
    scfg.secondary_min         = 10.0f;
    scfg.secondary_trip        = 75.0f;
    scfg.current_trip          = 20.0f;
    scfg.phase_limit           = 0.20f;
    scfg.voltage               = (dpc_pi_cfg_f32_t){0.012f, 2.5f, ts, -0.20f, 0.20f};

    dpc_dab_sps_f32_t     sps;
    dpc_dab_sps_out_f32_t sout = {0};
    if (dpc_dab_sps_init_f32(&sps, &scfg) != DPC_OK)
    {
        return 40;
    }
    dpc_f32_t v_sec = 36.0f;
    for (uint32_t k = 0u; k < 6000u; ++k)
    {
        const dpc_dab_sps_in_f32_t in = {48.0f, v_sec, 3.0f, 44.0f, 1u, 1u, 1u};
        dpc_dab_sps_fast_step_f32(&sps, &in, &sout);
        if ((sout.faults != 0u) || (sout.pwm_enable == 0u))
        {
            return 41;
        }
        const dpc_f32_t phi = sout.phase.shift;
        const dpc_f32_t ap  = (phi < 0.0f) ? -phi : phi;
        const dpc_f32_t pwr = (48.0f * v_sec * phi * (1.0f - 2.0f * ap)) / (2.0f * 50000.0f * 10.0e-6f);
        v_sec += ts * (pwr / v_sec - v_sec / 10.0f) / 0.005f;
    }
    if ((v_sec < 43.0f) || (v_sec > 45.0f))
    {
        return 42;
    }
    printf("  [PASS] APP_DAB_SPS    : 48V->%.2fV (outer phase=%.4f)\n", (double)v_sec, (double)sout.phase.shift);

    dpc_dab_eps_cfg_f32_t ecfg = {scfg, 0.04f};
    dpc_dab_eps_f32_t     eps;
    dpc_dab_eps_out_f32_t eout = {0};
    if (dpc_dab_eps_init_f32(&eps, &ecfg) != DPC_OK)
    {
        return 43;
    }
    v_sec = 36.0f;
    for (uint32_t k = 0u; k < 6000u; ++k)
    {
        const dpc_dab_sps_in_f32_t in = {48.0f, v_sec, 3.0f, 44.0f, 1u, 1u, 1u};
        dpc_dab_eps_fast_step_f32(&eps, &in, &eout);
        if ((eout.faults != 0u) || (eout.pwm_enable == 0u))
        {
            return 44;
        }
        const dpc_f32_t phi = eout.bridge.outer;
        const dpc_f32_t ap  = (phi < 0.0f) ? -phi : phi;
        const dpc_f32_t pwr = (48.0f * v_sec * phi * (1.0f - 2.0f * ap)) / (2.0f * 50000.0f * 10.0e-6f);
        v_sec += ts * (pwr / v_sec - v_sec / 10.0f) / 0.005f;
    }
    if ((v_sec < 43.0f) || (v_sec > 45.0f))
    {
        return 45;
    }
    printf("  [PASS] APP_DAB_EPS    : 48V->%.2fV (inner=%.3f, outer=%.4f)\n", (double)v_sec,
           (double)eout.bridge.inner, (double)eout.bridge.outer);
    return 0;
}

/* 7. LLC 谐振变换器：感性区变频调压（PFM）+ 轻载 Burst 门控。 */
static int demo_llc(void)
{
    const dpc_f32_t   ts  = 50.0e-6f;
    dpc_llc_cfg_f32_t cfg = {0};
    cfg.voltage           = (dpc_pi_cfg_f32_t){1200.0f, 35000.0f, ts, 0.0f, 60000.0f};
    cfg.frequency         = (dpc_pfm_cfg_f32_t){ts, 150000.0f, 90000.0f, 150000.0f, 400000.0f};
    cfg.burst             = (dpc_burst_cfg_f32_t){0.08f, 0.14f, 5u, 5u};
    cfg.slew              = 400.0f;
    cfg.v_in_min          = 340.0f;
    cfg.v_in_max          = 430.0f;
    cfg.v_out_min         = 20.0f;
    cfg.v_out_trip        = 60.0f;
    cfg.current_trip      = 25.0f;
    cfg.inductive_floor   = 88000.0f;

    dpc_llc_f32_t     llc;
    dpc_llc_out_f32_t out = {0};
    if (dpc_llc_init_f32(&llc, &cfg) != DPC_OK)
    {
        return 50;
    }
    dpc_f32_t vout = 36.0f;
    for (uint32_t k = 0u; k < 10000u; ++k)
    {
        const dpc_llc_in_f32_t in = {400.0f, vout, 4.0f, 48.0f, 0.5f, 1u, 1u, 1u};
        dpc_llc_fast_step_f32(&llc, &in, &out);
        if (out.faults != 0u)
        {
            return 51;
        }
        /* 简化感性区单调增益模型：f_sw 越低增益越高（f_r = 100 kHz 时 M=1.0 -> 48V） */
        const dpc_f32_t fn     = (out.frequency > 1.0f) ? (out.frequency / 100000.0f) : 1.5f;
        const dpc_f32_t v_open = (out.pwm_enable != 0u) ? (48.0f / (0.25f + 0.75f * fn)) : vout;
        vout += ts * ((v_open - vout) / 0.4f - vout / 12.0f) / 0.002f;
    }
    if ((out.pwm_enable == 0u) || (vout < 47.0f) || (vout > 49.0f))
    {
        return 52;
    }
    printf("  [PASS] APP_LLC        : 400V->%.2fV (f_sw=%.1f kHz, burst_on=%u)\n", (double)vout,
           (double)(out.frequency * 1.0e-3f), (unsigned)out.burst_on);
    return 0;
}

int main(void)
{
    printf("=== DPCK v2.0.0 DC-DC Converter Suite (7/7 L3 modules) ===\n");
    if (demo_buck_prebiased() != 0)
    {
        return 1;
    }
    if (demo_buck_interleaved() != 0)
    {
        return 2;
    }
    if (demo_fsbb() != 0)
    {
        return 3;
    }
    if (demo_psfb() != 0)
    {
        return 4;
    }
    if (demo_dab_sps_and_eps() != 0)
    {
        return 5;
    }
    if (demo_llc() != 0)
    {
        return 6;
    }
    printf("PASS host_dcdc_suite: all 7 DC-DC topologies verified.\n");
    return 0;
}
