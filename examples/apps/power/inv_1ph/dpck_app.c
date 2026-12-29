/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 单相全桥逆变器（离网 50Hz PR 双环 / 并网 SOGI-PLL）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_inv_1ph_f32_t s_inv_1ph;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    const dpc_f32_t       w0  = 314.159265f;
    dpc_inv_1ph_cfg_f32_t cfg = {0};
    cfg.mode                  = DPC_INV_1PH_OFFGRID;
    cfg.spwm_mode             = DPC_SPWM_UNIPOLAR;
    cfg.ts                    = ts;
    cfg.freq_hz               = 50.0f;
    cfg.v_slew                = 4000.0f;
    cfg.bus_min               = 320.0f;
    cfg.bus_trip              = 460.0f;
    cfg.vac_trip              = 380.0f;
    cfg.current_trip          = 30.0f;
    cfg.current_limit         = 20.0f;
    cfg.duty_guard            = 0.02f;
    cfg.lock_tol              = 0.08f;
    cfg.lock_samples          = 40u;
    cfg.v_pr                  = (dpc_pr_cfg_f32_t){ts, 0.12f, 25.0f, w0, 6.0f, -20.0f, 20.0f};
    cfg.i_pr                  = (dpc_pr_cfg_f32_t){ts, 12.0f, 800.0f, w0, 8.0f, -360.0f, 360.0f};
    cfg.pll.srf               = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 2500.0f, w0, 260.0f, 370.0f};
    cfg.pll.k                 = 1.4142135f;
    cfg.pll.input_scale       = 1.0f / 311.127f;
    return dpc_inv_1ph_init_f32(&s_inv_1ph, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测直流母线 400V、滤波电容输出电压 Vac 与电感电流 IL */
    const dpc_f32_t            v_amp = (ref > 10.0f) ? ref : 150.0f;
    const dpc_inv_1ph_in_f32_t in    = {400.0f, fbk, 0.0f, v_amp, 0.0f, 0.0f, 1u, 1u, 1u, 1u};
    dpc_inv_1ph_out_f32_t      out   = {0};
    dpc_inv_1ph_fast_step_f32(&s_inv_1ph, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.mod;
}

const char *dpck_app_title(void)
{
    return "DPCK_INV_1PH";
}
