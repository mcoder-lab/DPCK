/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 三路霍尔有感 PMSM FOC（边沿测速 + 扇区预测）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_mc_hall_f32_t s_mc_hall;
static uint32_t          s_hall_div = 0u;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    dpc_mc_hall_cfg_f32_t cfg = {0};
    cfg.current.d             = (dpc_pi_cfg_f32_t){2.5f, 450.0f, ts, -24.0f, 24.0f};
    cfg.current.q             = cfg.current.d;
    cfg.current.ld            = 2.0e-3f;
    cfg.current.lq            = 2.0e-3f;
    cfg.current.flux          = 0.04f;
    cfg.current.duty_guard    = 0.02f;
    cfg.current.dead_band     = 0.1f;
    cfg.speed                 = (dpc_pi_cfg_f32_t){0.11f, 2.0f, ts * 20.0f, -6.0f, 6.0f};
    cfg.hall.ts               = ts;
    cfg.hall.omega_max        = 5000.0f;
    cfg.hall.pole_pairs       = 4u;
    cfg.hall.min_edge_ticks   = 2u;
    cfg.hall.timeout_ticks    = 200u;
    cfg.hall.direction        = 1;
    cfg.speed_limit           = 250.0f;
    cfg.current_trip          = 15.0f;
    cfg.bus_min               = 20.0f;
    cfg.bus_max               = 65.0f;
    return dpc_mc_hall_init_f32(&s_mc_hall, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 读取真实三相电流、母线电压与 3 位霍尔 GPIO 码（1..6） */
    const dpc_f32_t            w_ref = (ref > 0.1f) ? ref : 60.0f;
    const dpc_abc_f32_t        i_abc = {fbk, -0.5f * fbk, -0.5f * fbk};
    const dpc_mc_hall_in_f32_t in    = {i_abc, 48.0f, 1u, 1u, 1u};
    dpc_mc_hall_out_f32_t      out   = {0};
    dpc_mc_hall_fast_step_f32(&s_mc_hall, &in, &out);
    if ((++s_hall_div % 20u) == 0u)
    {
        dpc_mc_hall_slow_step_f32(&s_mc_hall, w_ref);
    }
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.control.duty.a;
}

const char *dpck_app_title(void)
{
    return "DPCK_MC_HALL";
}
