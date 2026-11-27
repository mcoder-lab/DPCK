/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 全桥 LLC 谐振变换器（400V -> 48V，PFM+PSM 混合调制 + 半桥切模 + 同步整流门控）。
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_llc_fb_f32_t s_llc_fb;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t      ts  = 50.0e-6f;
    dpc_llc_fb_cfg_f32_t cfg = {0};
    cfg.voltage              = (dpc_pi_cfg_f32_t){0.04f, 60.0f, ts, 0.0f, 1.0f};
    cfg.frequency            = (dpc_pfm_cfg_f32_t){ts, 180000.0f, 75000.0f, 180000.0f, 4.0e6f};
    cfg.burst                = (dpc_burst_cfg_f32_t){0.03f, 0.08f, 4u, 4u};
    cfg.slew                 = 4000.0f;
    cfg.v_in_min             = 320.0f;
    cfg.v_in_max             = 460.0f;
    cfg.v_out_min            = 0.0f;
    cfg.v_out_trip           = 60.0f;
    cfg.current_trip         = 35.0f;
    cfg.inductive_floor      = 70000.0f;
    cfg.psm_split            = 0.25f;
    cfg.psm_min              = 0.10f;
    cfg.ss_phase_slew        = 500.0f;
    cfg.sr_enable_load       = 0.20f;
    cfg.sr_disable_load      = 0.12f;
    cfg.enable_hb_switch     = 1u;
    cfg.hb_enter_psm         = 0.60f;
    cfg.hb_exit_freq         = 95000.0f;
    cfg.hb_debounce_ticks    = 10u;
    return dpc_llc_fb_init_f32(&s_llc_fb, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测 400V 母线、副边输出电压、谐振电流与归一化负载；
     * 将 out.frequency / out.phase_shift / out.bridge_mode / out.sr_enable 写入 ePWM/HRTIM。 */
    const dpc_f32_t           v_ref = (ref > 1.0f) ? ref : 48.0f;
    const dpc_f32_t           v_out = (fbk > 1.0f) ? fbk : 36.0f;
    const dpc_llc_fb_in_f32_t in    = {400.0f, v_out, 5.0f, v_ref, 0.50f, 1u, 1u, 1u};
    dpc_llc_fb_out_f32_t      out   = {0};
    dpc_llc_fb_fast_step_f32(&s_llc_fb, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.frequency;
}

const char *dpck_app_title(void)
{
    return "DPCK_LLC_FB";
}
