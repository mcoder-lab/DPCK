/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 高频方波注入（HFI）零低速无感 + SMO 平滑融合
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_mc_hfi_f32_t s_mc_hfi;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t      ts  = 50.0e-6f;
    dpc_mc_hfi_cfg_f32_t cfg = {0};
    cfg.ts                   = ts;
    cfg.ld                   = 0.8e-3f;
    cfg.lq                   = 2.4e-3f;
    cfg.flux                 = 0.06f;
    cfg.pole_pairs           = 4u;
    cfg.v_hfi                = 6.0f;
    cfg.v_pol                = 6.0f;
    cfg.pol_margin           = 0.02f;
    cfg.lock_ticks           = 300u;
    cfg.polarity_ticks       = 160u;
    cfg.omega_blend_lo       = 80.0f;
    cfg.omega_blend_hi       = 160.0f;
    cfg.i_limit              = 12.0f;
    cfg.i_trip               = 25.0f;
    cfg.bus_min              = 24.0f;
    cfg.bus_max              = 70.0f;
    cfg.speed_limit          = 150.0f;
    cfg.duty_guard           = 0.02f;
    cfg.dead_band            = 0.1f;
    cfg.id_pi                = (dpc_pi_cfg_f32_t){1.5f, 300.0f, ts, -30.0f, 30.0f};
    cfg.iq_pi                = (dpc_pi_cfg_f32_t){3.0f, 300.0f, ts, -30.0f, 30.0f};
    cfg.speed_pi             = (dpc_pi_cfg_f32_t){0.25f, 8.0f, ts, -12.0f, 12.0f};
    cfg.ato                  = (dpc_ato_cfg_f32_t){ts, 450.0f, 30000.0f, 600.0f};
    cfg.smo.pll              = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 5000.0f, 120.0f, 20.0f, 600.0f};
    cfg.smo.rs               = 0.3f;
    cfg.smo.ls               = 1.6e-3f;
    cfg.smo.slide_gain       = 18.0f;
    cfg.smo.boundary         = 0.6f;
    cfg.smo.emf_tau          = 1.5e-3f;
    cfg.smo.emf_scale        = 0.1f;
    cfg.smo.emf_min          = 1.5f;
    cfg.smo.q_tolerance      = 0.25f;
    cfg.smo.confirm_ticks    = 40u;
    return dpc_mc_hfi_init_f32(&s_mc_hfi, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测三相电流与直流母线电压，输出 out.duty 至三相逆变桥 PWM */
    const dpc_f32_t           iq_cmd = (ref != 0.0f) ? ref : 3.0f;
    const dpc_abc_f32_t       i_abc  = {fbk, -0.5f * fbk, -0.5f * fbk};
    const dpc_mc_hfi_in_f32_t in     = {i_abc, 48.0f, 0.0f, iq_cmd, DPC_HFI_MODE_TORQUE, 1u, 1u, 1u};
    dpc_mc_hfi_out_f32_t      out    = {0};
    dpc_mc_hfi_fast_step_f32(&s_mc_hfi, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_MC_HFI";
}
