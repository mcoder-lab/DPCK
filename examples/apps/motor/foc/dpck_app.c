/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 编码器 PMSM FOC 速度/电流双环
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_mc_foc_f32_t s_foc;
static dpc_ratediv_t    s_div_speed;
static uint32_t         s_enc_cnt = 0u;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t      ts  = 50.0e-6f;
    dpc_mc_foc_cfg_f32_t cfg = {0};
    cfg.current.d            = (dpc_pi_cfg_f32_t){2.5f, 450.0f, ts, -24.0f, 24.0f};
    cfg.current.q            = cfg.current.d;
    cfg.current.ld           = 2.0e-3f;
    cfg.current.lq           = 2.0e-3f;
    cfg.current.flux         = 0.04f;
    cfg.current.duty_guard   = 0.02f;
    cfg.current.dead_band    = 0.1f;
    cfg.speed                = (dpc_pi_cfg_f32_t){0.12f, 2.5f, ts * 20.0f, -8.0f, 8.0f};
    cfg.encoder              = (dpc_enc_inc_cfg_f32_t){4096u, 0u, 4u, 1};
    cfg.speed_tau            = 2.0e-3f;
    cfg.speed_limit          = 250.0f;
    cfg.current_trip         = 15.0f;
    cfg.bus_min              = 20.0f;
    cfg.bus_max              = 65.0f;
    if (dpc_mc_foc_init_f32(&s_foc, &cfg) != DPC_OK)
    {
        return DPC_ERR_RANGE;
    }
    const dpc_ratediv_cfg_t rcfg = {20u, 0u};
    return dpc_ratediv_init(&s_div_speed, &rcfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 读取真实三相电流采样、母线电压与 QEP/TIM 编码器计数 */
    const dpc_f32_t     w_ref = (ref > 0.1f) ? ref : 60.0f;
    const dpc_abc_f32_t i_abc = {fbk, -0.5f * fbk, -0.5f * fbk};
    s_enc_cnt                 = (s_enc_cnt + 2u) % 4096u;
    if (dpc_ratediv_step(&s_div_speed) != 0u)
    {
        dpc_mc_foc_slow_step_f32(&s_foc, s_enc_cnt, w_ref, 1u);
    }
    const dpc_mc_foc_in_f32_t in  = {i_abc, 48.0f, s_enc_cnt, 1u, 1u};
    dpc_mc_foc_out_f32_t      out = {0};
    dpc_mc_foc_fast_step_f32(&s_foc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.control.duty.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_FOC";
}
