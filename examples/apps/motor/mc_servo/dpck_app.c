/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 工业三环位置伺服（S 曲线 + 双机械谐振陷波 + 无扰切模）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_mc_servo_f32_t s_servo;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t        ts  = 100.0e-6f;
    dpc_mc_servo_cfg_f32_t cfg = {0};
    cfg.ts                     = ts;
    cfg.pole_pairs             = 4u;
    cfg.kp_pos                 = 80.0f;
    cfg.kff_vel                = 0.95f;
    cfg.kff_acc                = 6.0e-4f;
    cfg.vel_limit              = 120.0f;
    cfg.vel_trip               = 200.0f;
    cfg.pos_err_trip           = 5.0f;
    cfg.i_limit                = 15.0f;
    cfg.i_trip                 = 25.0f;
    cfg.bus_min                = 24.0f;
    cfg.bus_max                = 70.0f;
    cfg.current.d              = (dpc_pi_cfg_f32_t){2.5f, 450.0f, ts, -24.0f, 24.0f};
    cfg.current.q              = cfg.current.d;
    cfg.current.ld             = 2.0e-3f;
    cfg.current.lq             = 2.0e-3f;
    cfg.current.flux           = 0.04f;
    cfg.current.duty_guard     = 0.02f;
    cfg.current.dead_band      = 0.1f;
    cfg.traj                   = (dpc_scurve_cfg_f32_t){ts, 40.0f, 200.0f, 1000.0f};
    cfg.vel_pi                 = (dpc_pi_cfg_f32_t){0.25f, 12.0f, ts, -15.0f, 15.0f};
    cfg.notch1_enable          = 1u;
    cfg.notch1                 = (dpc_notch_cfg_f32_t){ts, 180.0f, 0.05f, 0.35f};
    return dpc_mc_servo_init_f32(&s_servo, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为编码器实测位置 pos_fb / 速度 vel_fb / 电角度 theta_e 与三相电流 */
    const dpc_abc_f32_t         i_abc = {0.0f, 0.0f, 0.0f};
    const dpc_mc_servo_in_f32_t in    = {i_abc, fbk, 0.0f, 0.0f, 48.0f, ref, 0.0f, 0.0f,
                                         DPC_SERVO_MODE_POSITION, 1u, 1u, 1u};
    dpc_mc_servo_out_f32_t      out   = {0};
    dpc_mc_servo_fast_step_f32(&s_servo, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.control.duty.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_MC_SERVO";
}
