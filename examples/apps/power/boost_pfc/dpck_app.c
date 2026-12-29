/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 单相桥式 Boost PFC 整流器（220Vac -> 400Vdc）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_boost_pfc_f32_t s_boost_pfc;

dpc_status_t dpck_app_init(void)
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
    return dpc_boost_pfc_init_f32(&s_boost_pfc, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测交流网压 Vac、直流母线 Vbus 与电感电流 IL */
    const dpc_f32_t              vbus_ref = (ref > 100.0f) ? ref : 400.0f;
    const dpc_f32_t              vbus     = (fbk > 100.0f) ? fbk : 380.0f;
    const dpc_boost_pfc_in_f32_t in       = {220.0f, vbus, 4.0f, vbus_ref, 1u, 1u, 1u};
    dpc_boost_pfc_out_f32_t      out      = {0};
    dpc_boost_pfc_fast_step_f32(&s_boost_pfc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty;
}

const char *dpck_app_title(void)
{
    return "DPCK_BOOST_PFC";
}
