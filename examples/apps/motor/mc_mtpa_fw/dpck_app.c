/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 凸极 IPMSM MTPA 与电压圆闭环弱磁扩速
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_mc_mtpa_fw_f32_t s_mtpa_fw;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t          ts  = 50.0e-6f;
    dpc_mc_mtpa_fw_cfg_f32_t cfg = {0};
    cfg.ts                       = ts;
    cfg.ld                       = 1.8e-3f;
    cfg.lq                       = 3.8e-3f;
    cfg.flux                     = 0.08f;
    cfg.pole_pairs               = 4u;
    cfg.i_max                    = 25.0f;
    cfg.id_fw_min                = -22.0f;
    cfg.fw_v_ratio               = 0.54f;
    cfg.i_trip                   = 40.0f;
    cfg.bus_min                  = 24.0f;
    cfg.bus_max                  = 80.0f;
    cfg.speed_limit              = 250.0f;
    cfg.duty_guard               = 0.02f;
    cfg.dead_band                = 0.1f;
    cfg.id_pi                    = (dpc_pi_cfg_f32_t){2.4f, 600.0f, ts, -40.0f, 40.0f};
    cfg.iq_pi                    = (dpc_pi_cfg_f32_t){6.0f, 600.0f, ts, -40.0f, 40.0f};
    cfg.fw_pi                    = (dpc_pi_cfg_f32_t){0.15f, 120.0f, ts, -22.0f, 0.0f};
    cfg.speed_pi                 = (dpc_pi_cfg_f32_t){0.35f, 8.0f, 5.0e-4f, -25.0f, 25.0f};
    cfg.overmod                  = (dpc_overmod_cfg_f32_t){0.98f, 1u, 0u};
    return dpc_mc_mtpa_fw_init_f32(&s_mtpa_fw, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测三相电流、转子电角度 theta_e、机械转速 omega_m 与直流母线电压 */
    const dpc_f32_t               is_cmd = (ref != 0.0f) ? ref : 10.0f;
    const dpc_abc_f32_t           i_abc  = {fbk, -0.5f * fbk, -0.5f * fbk};
    const dpc_mc_mtpa_fw_in_f32_t in     = {i_abc, 0.0f, 120.0f, 48.0f, is_cmd, DPC_MTPA_MODE_TORQUE, 1u, 1u, 1u};
    dpc_mc_mtpa_fw_out_f32_t      out    = {0};
    dpc_mc_mtpa_fw_fast_step_f32(&s_mtpa_fw, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_MC_MTPA_FW";
}
