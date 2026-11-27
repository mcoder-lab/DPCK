/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 双有源桥 DAB 单移相（SPS，48V <-> 44V）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_dab_sps_f32_t s_dab_sps;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    dpc_dab_sps_cfg_f32_t cfg = {0};
    cfg.ts                    = ts;
    cfg.slew                  = 350.0f;
    cfg.primary_min           = 30.0f;
    cfg.primary_max           = 60.0f;
    cfg.secondary_min         = 10.0f;
    cfg.secondary_trip        = 75.0f;
    cfg.current_trip          = 20.0f;
    cfg.phase_limit           = 0.20f;
    cfg.voltage               = (dpc_pi_cfg_f32_t){0.012f, 2.5f, ts, -0.20f, 0.20f};
    return dpc_dab_sps_init_f32(&s_dab_sps, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测原边/副边电压与电感电流，将 out.phase.shift 写入副边桥移相寄存器 */
    const dpc_f32_t            v_ref = (ref > 1.0f) ? ref : 44.0f;
    const dpc_f32_t            v_sec = (fbk > 1.0f) ? fbk : 36.0f;
    const dpc_dab_sps_in_f32_t in    = {48.0f, v_sec, 3.0f, v_ref, 1u, 1u, 1u};
    dpc_dab_sps_out_f32_t      out   = {0};
    dpc_dab_sps_fast_step_f32(&s_dab_sps, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.phase.shift;
}

const char *dpck_app_title(void)
{
    return "DPCK_DAB_SPS";
}
