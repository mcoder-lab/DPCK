/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 三相三电平 Vienna PFC 整流器（SRF-PLL + 中点平衡）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_vienna_pfc_f32_t s_vienna;

dpc_status_t dpck_app_init(void)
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
    return dpc_vienna_pfc_init_f32(&s_vienna, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为三相网压、三相电感电流与上下分裂母线 V_pos/V_neg 采样 */
    const dpc_f32_t               vbus_ref = (ref > 100.0f) ? ref : 720.0f;
    const dpc_f32_t               v_half   = (fbk > 100.0f) ? (0.5f * fbk) : 360.0f;
    const dpc_abc_f32_t           vg       = {311.127f, -155.563f, -155.563f};
    const dpc_abc_f32_t           ig       = {10.0f, -5.0f, -5.0f};
    const dpc_vienna_pfc_in_f32_t in       = {vg, ig, v_half, v_half, vbus_ref, 0.0f, 1u, 1u, 1u, 1u};
    dpc_vienna_pfc_out_f32_t      out      = {0};
    dpc_vienna_pfc_fast_step_f32(&s_vienna, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty_sw.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_VIENNA_PFC";
}
