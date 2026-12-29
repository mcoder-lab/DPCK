/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 四开关升降压 FSBB（10~60V -> 24V，Buck/BB/Boost 三区平滑切换）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_fsbb_f32_t s_fsbb;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_fsbb_cfg_f32_t cfg = {0};
    cfg.ts                 = ts;
    cfg.slew               = 4800.0f;
    cfg.v_in_min           = 10.0f;
    cfg.v_in_max           = 60.0f;
    cfg.v_out_trip         = 35.0f;
    cfg.current_trip       = 25.0f;
    cfg.duty_min           = 0.02f;
    cfg.duty_buck_max      = 0.96f;
    cfg.duty_boost_max     = 0.75f;
    cfg.blend_band         = 0.08f;
    cfg.outer              = (dpc_pi_cfg_f32_t){0.6f, 600.0f, ts, 0.0f, 20.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.08f, 400.0f, ts, 0.0f, 1.75f};
    return dpc_fsbb_init_f32(&s_fsbb, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测 Vin / Vout / IL，将 out.duty_buck 与 out.duty_boost 写入四开关两对互补桥臂 */
    const dpc_f32_t         v_ref = (ref > 0.1f) ? ref : 24.0f;
    const dpc_fsbb_in_f32_t in    = {24.0f, fbk, 3.0f, v_ref, 1u, 1u};
    dpc_fsbb_out_f32_t      out   = {0};
    dpc_fsbb_fast_step_f32(&s_fsbb, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty_buck;
}

const char *dpck_app_title(void)
{
    return "DPCK_FSBB";
}
