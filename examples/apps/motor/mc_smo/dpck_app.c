/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief PMSM 滑模观测器（SMO）无感 FOC（ALIGN -> I/f -> CLOSED）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_mc_smo_f32_t s_smo;
static uint32_t         s_slow_cnt = 0u;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t      ts    = 50.0e-6f;
    dpc_mc_smo_cfg_f32_t cfg   = {0};
    cfg.current.d              = (dpc_pi_cfg_f32_t){2.5f, 450.0f, ts, -24.0f, 24.0f};
    cfg.current.q              = cfg.current.d;
    cfg.current.ld             = 2.0e-3f;
    cfg.current.lq             = 2.0e-3f;
    cfg.current.flux           = 0.04f;
    cfg.current.duty_guard     = 0.02f;
    cfg.current.dead_band      = 0.1f;
    cfg.observer.pll           = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 3400.0f, 120.0f, 20.0f, 600.0f};
    cfg.observer.rs            = 0.35f;
    cfg.observer.ls            = 2.0e-3f;
    cfg.observer.slide_gain    = 12.0f;
    cfg.observer.boundary      = 0.8f;
    cfg.observer.emf_tau       = 0.6e-3f;
    cfg.observer.emf_scale     = 0.12f;
    cfg.observer.emf_min       = 3.0f;
    cfg.observer.q_tolerance   = 0.38f;
    cfg.observer.confirm_ticks = 100u;
    cfg.speed                  = (dpc_pi_cfg_f32_t){0.09f, 2.5f, ts * 20.0f, -6.0f, 6.0f};
    cfg.current_trip           = 15.0f;
    cfg.bus_min                = 20.0f;
    cfg.bus_max                = 65.0f;
    cfg.align_current          = 1.5f;
    cfg.if_current             = 0.55f;
    cfg.if_accel               = 150.0f;
    cfg.if_omega_max           = 340.0f;
    cfg.speed_limit            = 250.0f;
    cfg.transfer_angle         = 0.85f;
    cfg.transfer_speed         = 140.0f;
    cfg.pole_pairs             = 4u;
    cfg.align_ticks            = 300u;
    cfg.transfer_ticks         = 100u;
    cfg.if_timeout             = 35000u;
    return dpc_mc_smo_init_f32(&s_smo, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测三相电流与上一拍施加的 alpha/beta 电压 */
    const dpc_f32_t           w_ref = (ref > 0.1f) ? ref : 75.0f;
    const dpc_abc_f32_t       i_abc = {fbk, -0.5f * fbk, -0.5f * fbk};
    const dpc_ab_f32_t        v_ab  = {0.0f, 0.0f};
    const dpc_mc_smo_in_f32_t in    = {i_abc, v_ab, 48.0f, 1u, 1u};
    dpc_mc_smo_out_f32_t      out   = {0};
    dpc_mc_smo_fast_step_f32(&s_smo, &in, &out);
    if ((++s_slow_cnt % 20u) == 0u)
    {
        dpc_mc_smo_slow_step_f32(&s_smo, w_ref);
    }
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.control.duty.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_MC_SMO";
}
