/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 多相交错并联 Buck（48V -> 12V，3 相均流 + 轻载切相）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_buck_il_f32_t s_buck_il;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t       ts  = 10.0e-6f;
    dpc_buck_il_cfg_f32_t cfg = {0};
    cfg.phase_count           = 3u;
    cfg.min_phases            = 1u;
    cfg.shed_dwell_ticks      = 40u;
    cfg.ts                    = ts;
    cfg.slew                  = 4000.0f;
    cfg.v_in_min              = 36.0f;
    cfg.v_in_max              = 60.0f;
    cfg.v_out_trip            = 16.0f;
    cfg.phase_current_trip    = 15.0f;
    cfg.shed_down_per_phase   = 1.5f;
    cfg.shed_up_per_phase     = 3.5f;
    cfg.outer                 = (dpc_pi_cfg_f32_t){6.0f, 6000.0f, ts, 0.0f, 30.0f};
    cfg.inner                 = (dpc_pi_cfg_f32_t){0.08f, 600.0f, ts, 0.0f, 0.90f};
    return dpc_buck_il_init_f32(&s_buck_il, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测 Vin / Vout 与 3 相电感电流，将 out.duty[0..2] 与 out.phase_enable[0..2] 写入交错 PWM */
    const dpc_f32_t            v_ref = (ref > 0.1f) ? ref : 12.0f;
    const dpc_buck_il_in_f32_t in    = {48.0f, fbk, {4.0f, 4.0f, 4.0f, 0.0f}, v_ref, 1u, 1u};
    dpc_buck_il_out_f32_t      out   = {0};
    dpc_buck_il_fast_step_f32(&s_buck_il, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty[0];
}

const char *dpck_app_title(void)
{
    return "DPCK_BUCK_IL";
}
