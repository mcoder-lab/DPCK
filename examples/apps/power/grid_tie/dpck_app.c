/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 三相并网逆变器（SRF-PLL + dq 解耦 + LCL 阻尼 + LVRT）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_grid_tie_f32_t s_grid_tie;

dpc_status_t dpck_app_init(void)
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
    return dpc_grid_tie_init_f32(&s_grid_tie, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为三相网压、并网电流、LCL 电容电流与直流母线采样 */
    const dpc_f32_t             id_ref = (ref > 0.1f) ? ref : 12.0f;
    const dpc_f32_t             vdc    = (fbk > 100.0f) ? fbk : 700.0f;
    const dpc_abc_f32_t         vg     = {311.127f, -155.563f, -155.563f};
    const dpc_abc_f32_t         ig     = {10.0f, -5.0f, -5.0f};
    const dpc_abc_f32_t         icap   = {0.0f, 0.0f, 0.0f};
    const dpc_grid_tie_in_f32_t in     = {vg, ig, icap, vdc, id_ref, 0.0f, 1u, 1u, 1u, 1u};
    dpc_grid_tie_out_f32_t      out    = {0};
    dpc_grid_tie_fast_step_f32(&s_grid_tie, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_GRID_TIE";
}
