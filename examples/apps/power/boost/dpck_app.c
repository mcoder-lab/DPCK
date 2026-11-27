/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 同步升压变换器（Boost，24V -> 48V，双环 + 解析占空比前馈 + RHPZ 限幅）。
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_boost_f32_t s_boost;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t     ts  = 20.0e-6f;
    dpc_boost_cfg_f32_t cfg = {0};
    cfg.ts                  = ts;
    cfg.slew                = 3000.0f;
    cfg.v_in_min            = 10.0f;
    cfg.v_in_max            = 40.0f;
    cfg.v_out_trip          = 65.0f;
    cfg.current_trip        = 30.0f;
    cfg.duty_min            = 0.02f;
    cfg.duty_max            = 0.85f;
    cfg.ff_enable           = 1u;
    cfg.outer               = (dpc_pi_cfg_f32_t){0.6f, 120.0f, ts, 0.0f, 20.0f};
    cfg.inner               = (dpc_pi_cfg_f32_t){0.04f, 120.0f, ts, -0.5f, 0.5f};
    return dpc_boost_init_f32(&s_boost, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测输入电压 Vin、输出母线 Vout 与电感电流 IL */
    const dpc_f32_t          v_ref = (ref > 1.0f) ? ref : 48.0f;
    const dpc_f32_t          v_out = (fbk > 10.0f) ? fbk : 30.0f;
    const dpc_boost_in_f32_t in    = {24.0f, v_out, 4.0f, v_ref, 1u, 1u, 1u};
    dpc_boost_out_f32_t      out   = {0};
    dpc_boost_fast_step_f32(&s_boost, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty;
}

const char *dpck_app_title(void)
{
    return "DPCK_BOOST";
}
