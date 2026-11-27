/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief BLDC 六步方波驱动（霍尔 / 反电势过零无感换相）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_mc_bldc_f32_t s_bldc;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    dpc_mc_bldc_cfg_f32_t cfg = {0};
    cfg.speed_pi              = (dpc_pi_cfg_f32_t){0.08f, 3.0f, ts, 0.0f, 12.0f};
    cfg.current_pi            = (dpc_pi_cfg_f32_t){0.06f, 250.0f, ts, 0.0f, 0.92f};
    cfg.ts                    = ts;
    cfg.mode                  = DPC_BLDC_MODE_HALL;
    cfg.pole_pairs            = 4u;
    cfg.align_duty            = 0.15f;
    cfg.align_ticks           = 200u;
    cfg.ramp_duty             = 0.20f;
    cfg.omega_e_start         = 20.0f;
    cfg.omega_e_handover      = 100.0f;
    cfg.ramp_accel            = 200.0f;
    cfg.zcd_hyst_v            = 0.2f;
    cfg.demag_blank_ticks     = 5u;
    cfg.zcd_timeout_ticks     = 2000u;
    cfg.speed_slew            = 800.0f;
    cfg.speed_limit           = 300.0f;
    cfg.i_limit               = 12.0f;
    cfg.i_trip                = 20.0f;
    cfg.bus_min               = 20.0f;
    cfg.bus_max               = 80.0f;
    cfg.duty_min              = 0.02f;
    cfg.duty_max              = 0.92f;
    return dpc_mc_bldc_init_f32(&s_bldc, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测三相端电压、母线电流与 3 位霍尔 GPIO 编码 (1..6)，并输出 out.gate_mask */
    const dpc_f32_t            w_ref = (ref > 0.1f) ? ref : 80.0f;
    const dpc_abc_f32_t        vp    = {24.0f, 24.0f, 24.0f};
    const dpc_mc_bldc_in_f32_t in    = {vp, fbk, 48.0f, w_ref, 5u, 1u, 1u, 1u};
    dpc_mc_bldc_out_f32_t      out   = {0};
    dpc_mc_bldc_fast_step_f32(&s_bldc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty;
}

const char *dpck_app_title(void)
{
    return "DPCK_MC_BLDC";
}
