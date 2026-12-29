/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 三相两电平双向 PWM 整流器 / 有源前端（AFE，380Vac <-> 700Vdc，SVPWM 四象限回馈）。
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_afe_3ph_f32_t s_afe;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t       ts  = 100.0e-6f;
    dpc_afe_3ph_cfg_f32_t cfg = {0};
    cfg.ts                    = ts;
    cfg.grid_nominal          = 311.127f;
    cfg.grid_min              = 220.0f;
    cfg.grid_max              = 390.0f;
    cfg.bus_min               = 580.0f;
    cfg.bus_trip              = 850.0f;
    cfg.current_limit_rect    = 40.0f;
    cfg.current_limit_regen   = 40.0f;
    cfg.iq_limit              = 15.0f;
    cfg.current_trip          = 60.0f;
    cfg.v_ref_slew            = 1500.0f;
    cfg.line_l                = 3.0e-3f;
    cfg.duty_guard            = 0.02f;
    cfg.lock_tol              = 0.05f;
    cfg.lock_samples          = 30u;
    cfg.pll                   = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 2400.0f, 314.159265f, 250.0f, 380.0f};
    cfg.vbus_pi               = (dpc_pi_cfg_f32_t){0.35f, 12.0f, ts, -40.0f, 40.0f};
    cfg.id_pi                 = (dpc_pi_cfg_f32_t){12.0f, 300.0f, ts, -400.0f, 400.0f};
    cfg.iq_pi                 = (dpc_pi_cfg_f32_t){12.0f, 300.0f, ts, -400.0f, 400.0f};
    return dpc_afe_3ph_init_f32(&s_afe, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为三相网压、三相输入电流与直流母线采样，将 out.duty_abc 写入三相六管 PWM */
    const dpc_f32_t            vdc_ref = (ref > 100.0f) ? ref : 700.0f;
    const dpc_f32_t            vdc     = (fbk > 100.0f) ? fbk : 680.0f;
    const dpc_abc_f32_t        vg      = {311.127f, -155.563f, -155.563f};
    const dpc_abc_f32_t        ig      = {10.0f, -5.0f, -5.0f};
    const dpc_afe_3ph_in_f32_t in      = {vg, ig, vdc, vdc_ref, 0.0f, 1u, 1u, 1u, 1u};
    dpc_afe_3ph_out_f32_t      out     = {0};
    dpc_afe_3ph_fast_step_f32(&s_afe, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty_abc.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_AFE_3PH";
}
