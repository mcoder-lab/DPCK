/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 半桥 LLC 谐振变换器（400V -> 48V，PFM 变频 + 轻载 Burst）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_llc_f32_t s_llc;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t   ts  = 50.0e-6f;
    dpc_llc_cfg_f32_t cfg = {0};
    cfg.voltage           = (dpc_pi_cfg_f32_t){1200.0f, 35000.0f, ts, 0.0f, 60000.0f};
    cfg.frequency         = (dpc_pfm_cfg_f32_t){ts, 150000.0f, 90000.0f, 150000.0f, 400000.0f};
    cfg.burst             = (dpc_burst_cfg_f32_t){0.08f, 0.14f, 5u, 5u};
    cfg.slew              = 400.0f;
    cfg.v_in_min          = 340.0f;
    cfg.v_in_max          = 430.0f;
    cfg.v_out_min         = 20.0f;
    cfg.v_out_trip        = 60.0f;
    cfg.current_trip      = 25.0f;
    cfg.inductive_floor   = 88000.0f;
    return dpc_llc_init_f32(&s_llc, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测 400V 母线、Vout、谐振腔电流与负载指示，将 out.frequency 写入 HRTIM/ePWM 周期寄存器 */
    const dpc_f32_t        v_ref = (ref > 1.0f) ? ref : 48.0f;
    const dpc_f32_t        v_out = (fbk > 1.0f) ? fbk : 36.0f;
    const dpc_llc_in_f32_t in    = {400.0f, v_out, 4.0f, v_ref, 0.5f, 1u, 1u, 1u};
    dpc_llc_out_f32_t      out   = {0};
    dpc_llc_fast_step_f32(&s_llc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.frequency;
}

const char *dpck_app_title(void)
{
    return "DPCK_LLC";
}
