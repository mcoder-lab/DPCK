/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 双向 CLLC 谐振变换器（400V <-> 48V，正反向 PFM+PSM + 换向死区消磁 + 互斥 SR）。
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_cllc_f32_t s_cllc;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t    ts    = 50.0e-6f;
    dpc_cllc_cfg_f32_t cfg   = {0};
    cfg.voltage              = (dpc_pi_cfg_f32_t){0.03f, 50.0f, ts, 0.0f, 1.0f};
    cfg.frequency            = (dpc_pfm_cfg_f32_t){ts, 180000.0f, 75000.0f, 180000.0f, 4.0e6f};
    cfg.slew                 = 6000.0f;
    cfg.v_pri_min            = 250.0f;
    cfg.v_pri_trip           = 460.0f;
    cfg.v_sec_min            = 30.0f;
    cfg.v_sec_trip           = 62.0f;
    cfg.i_pri_trip           = 30.0f;
    cfg.i_sec_trip           = 120.0f;
    cfg.inductive_floor      = 70000.0f;
    cfg.psm_split            = 0.20f;
    cfg.psm_min              = 0.10f;
    cfg.sr_enable_load       = 0.25f;
    cfg.sr_disable_load      = 0.15f;
    cfg.reversal_dwell_ticks = 12u;
    return dpc_cllc_init_f32(&s_cllc, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为双侧实测电压/谐振电流与方向指令；按 out.pri_pwm_en/sec_pwm_en 互斥使能桥臂 */
    const dpc_f32_t         v_ref = (ref > 10.0f) ? ref : 48.0f;
    const dpc_f32_t         v_sec = (fbk > 30.0f) ? fbk : 44.0f;
    const dpc_cllc_in_f32_t in    = {400.0f, v_sec, 5.0f, 40.0f, v_ref, 0.50f, DPC_CLLC_DIR_FORWARD, 1u, 1u, 1u};
    dpc_cllc_out_f32_t      out   = {0};
    dpc_cllc_fast_step_f32(&s_cllc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.frequency;
}

const char *dpck_app_title(void)
{
    return "DPCK_CLLC";
}
