/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief PFC 与 DC-AC 逆变并网/构网 L3 全部 6 个应用模块可运行示例套件。
 *  @details 覆盖 Boost PFC、图腾柱 PFC、三相 Vienna 整流器、三相并网逆变器（含 LVRT）、
 *           单相离/并网逆变器与三相构网 VSG PCS。
 */
#include "L3/app/power/dcac/dpc_grid_tie_f32.h"
#include "L3/app/power/dcac/dpc_inv_1ph_f32.h"
#include "L3/app/power/dcac/dpc_vsg_pcs_f32.h"
#include "L3/app/power/pfc/dpc_boost_pfc_f32.h"
#include "L3/app/power/pfc/dpc_totem_pfc_f32.h"
#include "L3/app/power/pfc/dpc_vienna_pfc_f32.h"

#include <math.h>
#include <stdio.h>

static dpc_abc_f32_t make_3ph(dpc_f32_t amp, dpc_f32_t theta)
{
    const dpc_f32_t s = 2.094395102f;
    dpc_abc_f32_t   v = {amp * cosf(theta), amp * cosf(theta - s), amp * cosf(theta + s)};
    return v;
}

static dpc_boost_pfc_cfg_f32_t make_boost_pfc_cfg(void)
{
    const dpc_f32_t         ts  = 50.0e-6f;
    const dpc_f32_t         w0  = 314.159265f;
    dpc_boost_pfc_cfg_f32_t cfg = {0};
    cfg.ts                      = ts;
    cfg.ac_peak                 = 311.127f;
    cfg.ac_limit                = 380.0f;
    cfg.bus_min                 = 250.0f;
    cfg.bus_trip                = 480.0f;
    cfg.current_trip            = 30.0f;
    cfg.duty_max                = 0.95f;
    cfg.zero_band               = 8.0f;
    cfg.slew                    = 800.0f;
    cfg.voltage_div             = 10u;
    cfg.grid.srf                = (dpc_srf_pll_cfg_f32_t){ts, 90.0f, 2000.0f, w0, 260.0f, 370.0f};
    cfg.grid.k                  = 1.4142135f;
    cfg.grid.input_scale        = 1.0f / 311.127f;
    cfg.voltage                 = (dpc_pi_cfg_f32_t){0.08f, 1.8f, ts * 10.0f, 0.0f, 20.0f};
    cfg.current                 = (dpc_pi_cfg_f32_t){0.03f, 20.0f, ts, -0.5f, 0.5f};
    return cfg;
}

/* 1 & 2. 单相 Boost PFC 与无桥图腾柱 Totem-Pole PFC。 */
static int demo_boost_and_totem_pfc(void)
{
    const dpc_boost_pfc_cfg_f32_t bcfg = make_boost_pfc_cfg();
    dpc_boost_pfc_f32_t           pfc;
    dpc_boost_pfc_out_f32_t       bout = {0};
    if (dpc_boost_pfc_init_f32(&pfc, &bcfg) != DPC_OK)
    {
        return 1;
    }
    dpc_f32_t vbus = 350.0f, il = 0.0f;
    for (uint32_t k = 0u; k < 2000u; ++k)
    {
        const dpc_f32_t         vac = 311.127f * sinf(314.159265f * (dpc_f32_t)k * bcfg.ts);
        const dpc_f32_t         av  = (vac < 0.0f) ? -vac : vac;
        dpc_boost_pfc_in_f32_t  in  = {vac, vbus, il, 400.0f, 1u, 1u, 1u};
        dpc_boost_pfc_fast_step_f32(&pfc, &in, &bout);
        if (bout.faults != 0u)
        {
            return 2;
        }
        const dpc_f32_t d = (bout.pwm_enable != 0u) ? bout.duty : 0.0f;
        il += bcfg.ts * (av - (1.0f - d) * vbus) / 1.5e-3f;
        if (il < 0.0f)
        {
            il = 0.0f;
        }
        vbus += bcfg.ts * ((1.0f - d) * il - vbus / 200.0f) / 1000.0e-6f;
    }
    if ((vbus < 360.0f) || (vbus > 440.0f))
    {
        return 3;
    }
    printf("  [PASS] APP_BOOST_PFC  : 220Vrms -> Vbus=%.1fV, duty=%.3f\n", (double)vbus, (double)bout.duty);

    /* 图腾柱 PFC：演示工频过零消隐与正/负半周低频臂换向 */
    dpc_totem_pfc_cfg_f32_t tcfg = {bcfg, 12.0f, 3.0f, 4u};
    dpc_totem_pfc_f32_t     totem;
    dpc_totem_pfc_out_f32_t tout = {0};
    if (dpc_totem_pfc_init_f32(&totem, &tcfg) != DPC_OK)
    {
        return 4;
    }
    uint32_t saw_pos = 0u, saw_neg = 0u, saw_blank = 0u;
    for (uint32_t k = 0u; k < 600u; ++k)
    {
        const dpc_f32_t        vac = 311.127f * sinf(314.159265f * (dpc_f32_t)k * bcfg.ts);
        const dpc_f32_t        isg = (vac >= 0.0f) ? 3.0f : -3.0f;
        dpc_totem_pfc_in_f32_t in  = {vac, 400.0f, isg, 400.0f, 1u, 1u, 1u, 1u};
        dpc_totem_pfc_fast_step_f32(&totem, &in, &tout);
        if (tout.faults != 0u)
        {
            return 5;
        }
        if (tout.blanking != 0u)
        {
            saw_blank = 1u;
        }
        if (tout.lf_positive != 0u)
        {
            saw_pos = 1u;
        }
        if (tout.lf_negative != 0u)
        {
            saw_neg = 1u;
        }
    }
    if ((saw_pos == 0u) || (saw_neg == 0u) || (saw_blank == 0u))
    {
        return 6;
    }
    printf("  [PASS] APP_TOTEM_PFC  : Positive/Negative LF legs & zero-cross blanking verified\n");
    return 0;
}

/* 3. 三相三电平 Vienna 整流器：SRF-PLL 锁相 + 700V 分裂母线中点平衡。 */
static int demo_vienna_pfc(void)
{
    const dpc_f32_t          ts  = 50.0e-6f;
    dpc_vienna_pfc_cfg_f32_t cfg = {0};
    cfg.ts                       = ts;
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
    cfg.lock_samples             = 60u;
    cfg.pll                      = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 6000.0f, 314.159265f, 250.0f, 380.0f};
    cfg.vbus_pi                  = (dpc_pi_cfg_f32_t){0.35f, 12.0f, ts, -5.0f, 45.0f};
    cfg.np_pi                    = (dpc_pi_cfg_f32_t){0.008f, 0.2f, ts, -0.25f, 0.25f};
    cfg.id_pi                    = (dpc_pi_cfg_f32_t){12.0f, 1500.0f, ts, -400.0f, 400.0f};
    cfg.iq_pi                    = (dpc_pi_cfg_f32_t){12.0f, 1500.0f, ts, -400.0f, 400.0f};

    dpc_vienna_pfc_f32_t     vn;
    dpc_vienna_pfc_out_f32_t out = {0};
    if (dpc_vienna_pfc_init_f32(&vn, &cfg) != DPC_OK)
    {
        return 10;
    }
    dpc_f32_t v_pos = 370.0f, v_neg = 330.0f; /* 初始存在 40V 中点不平衡 */
    uint32_t  locked_ticks = 0u;
    for (uint32_t k = 0u; k < 1500u; ++k)
    {
        const dpc_f32_t           th  = 314.159265f * (dpc_f32_t)k * ts;
        const dpc_abc_f32_t       vg  = make_3ph(311.127f, th);
        const dpc_abc_f32_t       ig  = make_3ph(12.0f, th);
        dpc_vienna_pfc_in_f32_t   in  = {vg, ig, v_pos, v_neg, 720.0f, 0.0f, 1u, 1u, 1u, 1u};
        dpc_vienna_pfc_fast_step_f32(&vn, &in, &out);
        if (out.faults != 0u)
        {
            return 11;
        }
        if (out.pwm_enable != 0u)
        {
            ++locked_ticks;
            /* 正零序 m_np 使上母线电压回升、下母线回落，模拟中点收敛 */
            v_pos += 0.25f * out.m_np;
            v_neg -= 0.25f * out.m_np;
        }
    }
    if ((locked_ticks < 800u) || (fabsf(v_pos - v_neg) > 15.0f))
    {
        return 12;
    }
    printf("  [PASS] APP_VIENNA_PFC : Locked %u ticks, Vnp imbalance 40.0V -> %.1fV\n", (unsigned)locked_ticks,
           (double)(v_pos - v_neg));
    return 0;
}

/* 4. 三相并网逆变器：SRF-PLL 锁定 + 电网跌落 LVRT 无功优先穿越 + 欧氏圆有功分配。 */
static int demo_grid_tie(void)
{
    const dpc_f32_t        ts  = 50.0e-6f;
    dpc_grid_tie_cfg_f32_t cfg = {0};
    cfg.ts                     = ts;
    cfg.pll                    = (dpc_srf_pll_cfg_f32_t){ts, 0.8f, 25.0f, 314.159265f, 250.0f, 380.0f};
    cfg.d                      = (dpc_pi_cfg_f32_t){8.0f, 1200.0f, ts, -350.0f, 350.0f};
    cfg.q                      = (dpc_pi_cfg_f32_t){8.0f, 1200.0f, ts, -350.0f, 350.0f};
    cfg.grid_nominal           = 311.127f;
    cfg.grid_min               = 160.0f;
    cfg.grid_max               = 390.0f;
    cfg.bus_min                = 600.0f;
    cfg.bus_trip               = 850.0f;
    cfg.current_trip           = 50.0f;
    cfg.current_limit          = 25.0f;
    cfg.reference_slew         = 1000.0f;
    cfg.filter_l               = 2.0e-3f;
    cfg.active_damping         = 1.0f;
    cfg.ride_reactive          = 0.15f;
    cfg.duty_guard             = 0.02f;
    cfg.lock_tol               = 0.08f;
    cfg.lock_samples           = 50u;

    dpc_grid_tie_f32_t     gt;
    dpc_grid_tie_out_f32_t out = {0};
    if (dpc_grid_tie_init_f32(&gt, &cfg) != DPC_OK)
    {
        return 20;
    }
    const dpc_abc_f32_t icap = {0.0f, 0.0f, 0.0f};
    uint32_t            saw_lvrt = 0u;
    for (uint32_t k = 0u; k < 1200u; ++k)
    {
        const dpc_f32_t        amp = (k < 800u) ? 311.127f : 220.0f; /* 后段跌落至 0.71 Un 触发 LVRT */
        const dpc_f32_t        th  = 314.159265f * (dpc_f32_t)k * ts;
        dpc_grid_tie_in_f32_t  in  = {make_3ph(amp, th), make_3ph(10.0f, th), icap, 700.0f, 15.0f, 0.0f, 1u, 1u, 1u, 1u};
        dpc_grid_tie_fast_step_f32(&gt, &in, &out);
        if (out.faults != 0u)
        {
            return 21;
        }
        if ((out.pwm_enable != 0u) && (out.ride_mode == 1u))
        {
            saw_lvrt = 1u;
        }
    }
    if (saw_lvrt == 0u)
    {
        return 22;
    }
    printf("  [PASS] APP_GRID_TIE   : PLL locked & LVRT ride-through active (ride_mode=%u, dutyA=%.3f)\n",
           (unsigned)out.ride_mode, (double)out.duty.a);
    return 0;
}

/* 5. 单相全桥逆变器：离网 PR 电压双环 + 并网 SOGI-PLL 电流环。 */
static int demo_inv_1ph(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    const dpc_f32_t       w0  = 314.159265f;
    dpc_inv_1ph_cfg_f32_t cfg = {0};
    cfg.mode                  = DPC_INV_1PH_OFFGRID;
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
    cfg.pll.input_scale       = 1.0f / 311.127f;

    dpc_inv_1ph_f32_t     inv;
    dpc_inv_1ph_out_f32_t out = {0};
    if (dpc_inv_1ph_init_f32(&inv, &cfg) != DPC_OK)
    {
        return 30;
    }
    dpc_f32_t il = 0.0f, vc = 0.0f, vpk = 0.0f;
    for (uint32_t k = 0u; k < 2400u; ++k)
    {
        dpc_inv_1ph_in_f32_t in = {400.0f, vc, il, 150.0f, 0.0f, 0.0f, 1u, 1u, 1u, 1u};
        dpc_inv_1ph_fast_step_f32(&inv, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 31;
        }
        il += ts * (out.mod * 400.0f - vc - 0.15f * il) / 1.5e-3f;
        vc += ts * (il - vc / 25.0f) / 30.0e-6f;
        if ((k >= 2000u) && (fabsf(vc) > vpk))
        {
            vpk = fabsf(vc);
        }
    }
    if ((vpk < 140.0f) || (vpk > 160.0f))
    {
        return 32;
    }
    printf("  [PASS] APP_INV_1PH    : Off-grid 50Hz PR inverter Vpeak=%.1fV (target 150V)\n", (double)vpk);
    return 0;
}

/* 6. 三相构网型储能 PCS（VSG）：孤岛虚拟惯量建压运行。 */
static int demo_vsg_pcs(void)
{
    const dpc_f32_t       ts  = 100.0e-6f;
    const dpc_f32_t       w0  = 314.159265f;
    dpc_vsg_pcs_cfg_f32_t cfg = {0};
    cfg.ts                    = ts;
    cfg.omega_nom             = w0;
    cfg.omega_min             = 295.0f;
    cfg.omega_max             = 335.0f;
    cfg.v_nom                 = 311.127f;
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

    dpc_vsg_pcs_f32_t     pcs;
    dpc_vsg_pcs_out_f32_t out = {0};
    if (dpc_vsg_pcs_init_f32(&pcs, &cfg) != DPC_OK)
    {
        return 40;
    }
    for (uint32_t k = 0u; k < 1000u; ++k)
    {
        const dpc_f32_t        th = out.theta;
        const dpc_abc_f32_t    vc = make_3ph(311.127f, th);
        const dpc_abc_f32_t    io = make_3ph(10.0f, th);
        dpc_vsg_pcs_in_f32_t   in = {vc, io, vc, 750.0f, 2000.0f, 0.0f, DPC_VSG_MODE_ISLAND, 1u, 1u, 1u};
        dpc_vsg_pcs_fast_step_f32(&pcs, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 41;
        }
    }
    printf("  [PASS] APP_VSG_PCS    : Island VSG omega=%.2f rad/s, P=%.0fW (dutyA=%.3f)\n", (double)out.omega,
           (double)out.p_meas, (double)out.duty.a);
    return 0;
}

int main(void)
{
    printf("=== DPCK v2.0.0 PFC & DC-AC Suite (6/6 L3 modules) ===\n");
    if (demo_boost_and_totem_pfc() != 0)
    {
        return 1;
    }
    if (demo_vienna_pfc() != 0)
    {
        return 2;
    }
    if (demo_grid_tie() != 0)
    {
        return 3;
    }
    if (demo_inv_1ph() != 0)
    {
        return 4;
    }
    if (demo_vsg_pcs() != 0)
    {
        return 5;
    }
    printf("PASS host_pfc_dcac_suite: all 6 PFC & DC-AC topologies verified.\n");
    return 0;
}
