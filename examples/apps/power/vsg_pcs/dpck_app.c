/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 三相构网型储能 PCS（VSG + 虚拟阻抗 + 预同步）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_vsg_pcs_f32_t s_pcs;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t       ts   = 100.0e-6f;
    const dpc_f32_t       w0   = 314.159265f;
    dpc_vsg_pcs_cfg_f32_t cfg  = {0};
    cfg.ts                     = ts;
    cfg.omega_nom              = w0;
    cfg.omega_min              = 295.0f;
    cfg.omega_max              = 335.0f;
    cfg.v_nom                  = 311.127f;
    cfg.v_min                  = 260.0f;
    cfg.v_max                  = 350.0f;
    cfg.inertia_j              = 0.08f;
    cfg.damping_dp             = 1500.0f;
    cfg.droop_kq               = 1.0e-3f;
    cfg.virt_r                 = 0.2f;
    cfg.virt_l                 = 1.0e-3f;
    cfg.filter_l               = 2.0e-3f;
    cfg.power_tau              = 0.005f;
    cfg.sync_kp_angle          = 25.0f;
    cfg.sync_kp_volt           = 0.5f;
    cfg.sync_angle_tol         = 0.08f;
    cfg.sync_volt_tol          = 10.0f;
    cfg.sync_confirm           = 30u;
    cfg.bus_min                = 620.0f;
    cfg.bus_trip               = 850.0f;
    cfg.vac_trip               = 450.0f;
    cfg.current_trip           = 60.0f;
    cfg.current_limit          = 40.0f;
    cfg.duty_guard             = 0.02f;
    cfg.v_pi                   = (dpc_pi_cfg_f32_t){0.08f, 15.0f, ts, -40.0f, 40.0f};
    cfg.i_pi                   = (dpc_pi_cfg_f32_t){6.0f, 400.0f, ts, -380.0f, 380.0f};
    cfg.grid_pll.srf           = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 2500.0f, w0, 260.0f, 370.0f};
    cfg.grid_pll.k             = 1.4142135f;
    cfg.grid_pll.min_amplitude = 0.5f;
    cfg.grid_pll.q_tolerance   = 0.08f;
    cfg.grid_pll.confirm_ticks = 30u;
    return dpc_vsg_pcs_init_f32(&s_pcs, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为滤波电容电压、输出电流、网侧电压与母线电压采样 */
    const dpc_f32_t            p_ref = (ref > 1.0f) ? ref : 2000.0f;
    const dpc_f32_t            vdc   = (fbk > 100.0f) ? fbk : 750.0f;
    const dpc_abc_f32_t        vc    = {311.127f, -155.563f, -155.563f};
    const dpc_abc_f32_t        io    = {8.0f, -4.0f, -4.0f};
    const dpc_vsg_pcs_in_f32_t in    = {vc, io, vc, vdc, p_ref, 0.0f, DPC_VSG_MODE_ISLAND, 1u, 1u, 1u};
    dpc_vsg_pcs_out_f32_t      out   = {0};
    dpc_vsg_pcs_fast_step_f32(&s_pcs, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_VSG_PCS";
}
