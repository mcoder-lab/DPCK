/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 双向同步 Buck/Boost 储能 DC-DC（400V <-> 48V，无扰过零充放电）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_bidir_dcdc_f32_t s_bidir;

dpc_status_t dpck_app_init(void)
{
    dpc_bidir_dcdc_cfg_f32_t cfg = {0};
    cfg.ts                       = 5.0e-5f;
    cfg.hv_min                   = 300.0f;
    cfg.hv_trip                  = 460.0f;
    cfg.lv_min                   = 36.0f;
    cfg.lv_trip                  = 62.0f;
    cfg.i_charge_max             = 30.0f;
    cfg.i_discharge_max          = 30.0f;
    cfg.i_trip                   = 45.0f;
    cfg.p_charge_max             = 1200.0f;
    cfg.p_discharge_max          = 1200.0f;
    cfg.i_slew                   = 2000.0f;
    cfg.duty_min                 = 0.02f;
    cfg.duty_max                 = 0.95f;
    cfg.i_pi                     = (dpc_pi_cfg_f32_t){1.5f, 1200.0f, cfg.ts, -350.0f, 350.0f};
    cfg.v_hv_pi                  = (dpc_pi_cfg_f32_t){2.0f, 400.0f, cfg.ts, -35.0f, 35.0f};
    cfg.v_lv_pi                  = (dpc_pi_cfg_f32_t){2.0f, 400.0f, cfg.ts, -35.0f, 35.0f};
    return dpc_bidir_dcdc_init_f32(&s_bidir, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测高压母线 Vhv、低压电池 Vlv 与双向电感电流 IL，将 out.duty_high 写入互补半桥 PWM */
    const dpc_f32_t               i_cmd = (ref != 0.0f) ? ref : 10.0f;
    const dpc_bidir_dcdc_in_f32_t in    = {400.0f, 48.0f, fbk, i_cmd, 400.0f, 48.0f,
                                           DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
    dpc_bidir_dcdc_out_f32_t      out   = {0};
    dpc_bidir_dcdc_fast_step_f32(&s_bidir, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty_high;
}

const char *dpck_app_title(void)
{
    return "DPCK_BIDIR_DCDC";
}
