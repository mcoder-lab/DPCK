/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 移相全桥隔离 DC-DC（PSFB，400V -> 48V + 轻载 Burst）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_psfb_f32_t s_psfb;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_psfb_cfg_f32_t cfg = {0};
    cfg.ts                 = ts;
    cfg.slew               = 9600.0f;
    cfg.v_in_min           = 320.0f;
    cfg.v_in_max           = 450.0f;
    cfg.v_out_trip         = 68.0f;
    cfg.i_pri_trip         = 15.0f;
    cfg.i_out_trip         = 30.0f;
    cfg.duty_eff_max       = 0.85f;
    cfg.burst_ref_max      = 20.0f;
    cfg.burst_enable       = 1u;
    cfg.burst              = (dpc_burst_cfg_f32_t){0.08f, 0.16f, 20u, 20u};
    cfg.outer              = (dpc_pi_cfg_f32_t){0.5f, 400.0f, ts, 0.0f, 20.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.05f, 300.0f, ts, 0.0f, 0.85f};
    return dpc_psfb_init_f32(&s_psfb, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测 400V 母线、Vout、原副边电流，将 out.lagging_phase 与 out.burst_gate 写入移相 PWM */
    const dpc_f32_t         v_ref = (ref > 0.1f) ? ref : 48.0f;
    const dpc_psfb_in_f32_t in    = {400.0f, fbk, 2.0f, 10.0f, v_ref, 1u, 1u, 1u};
    dpc_psfb_out_f32_t      out   = {0};
    dpc_psfb_fast_step_f32(&s_psfb, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.lagging_phase;
}

const char *dpck_app_title(void)
{
    return "DPCK_PSFB";
}
