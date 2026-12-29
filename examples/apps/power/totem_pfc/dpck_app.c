/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 单相图腾柱无桥 PFC（过零消隐 + 工频臂换向）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_totem_pfc_f32_t s_totem_pfc;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t         ts   = 50.0e-6f;
    const dpc_f32_t         w0   = 314.159265f;
    dpc_boost_pfc_cfg_f32_t bcfg = {0};
    bcfg.ts                      = ts;
    bcfg.ac_peak                 = 311.127f;
    bcfg.ac_limit                = 380.0f;
    bcfg.bus_min                 = 250.0f;
    bcfg.bus_trip                = 480.0f;
    bcfg.current_trip            = 30.0f;
    bcfg.duty_max                = 0.95f;
    bcfg.zero_band               = 8.0f;
    bcfg.slew                    = 800.0f;
    bcfg.voltage_div             = 10u;
    bcfg.grid.srf                = (dpc_srf_pll_cfg_f32_t){ts, 90.0f, 2000.0f, w0, 260.0f, 370.0f};
    bcfg.grid.k                  = 1.4142135f;
    bcfg.grid.input_scale        = 1.0f / 311.127f;
    bcfg.voltage                 = (dpc_pi_cfg_f32_t){0.08f, 1.8f, ts * 10.0f, 0.0f, 20.0f};
    bcfg.current                 = (dpc_pi_cfg_f32_t){0.03f, 20.0f, ts, -0.5f, 0.5f};
    const dpc_totem_pfc_cfg_f32_t tcfg = {bcfg, 12.0f, 3.0f, 4u};
    return dpc_totem_pfc_init_f32(&s_totem_pfc, &tcfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测网压 Vac、母线 Vbus 与有符号电感电流，按 out.lf_positive/lf_negative/blanking 控桥臂 */
    const dpc_f32_t              vbus_ref = (ref > 100.0f) ? ref : 400.0f;
    const dpc_f32_t              vbus     = (fbk > 100.0f) ? fbk : 390.0f;
    const dpc_totem_pfc_in_f32_t in       = {220.0f, vbus, 3.0f, vbus_ref, 1u, 1u, 1u, 1u};
    dpc_totem_pfc_out_f32_t      out      = {0};
    dpc_totem_pfc_fast_step_f32(&s_totem_pfc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty;
}

const char *dpck_app_title(void)
{
    return "DPCK_TOTEM_PFC";
}
