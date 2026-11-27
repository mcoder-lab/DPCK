/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 光伏 MPPT 最大功率点追踪（INC 变步长 + 限功率回退）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_mppt_f32_t s_mppt;

dpc_status_t dpck_app_init(void)
{
    dpc_mppt_cfg_f32_t cfg = {0};
    cfg.ts                 = 1.0e-3f;
    cfg.update_div         = 10u;
    cfg.algo               = DPC_MPPT_ALGO_INC;
    cfg.v_min              = 120.0f;
    cfg.v_max              = 405.0f;
    cfg.v_init             = 260.0f;
    cfg.step_min           = 2.0f;
    cfg.step_max           = 10.0f;
    cfg.inc_gain           = 80.0f;
    cfg.power_deadband     = 5.0f;
    cfg.dv_eps             = 0.2f;
    cfg.scan_step_v        = 10.0f;
    cfg.scan_period_steps  = 0u;
    cfg.curtail_gain       = 0.004f;
    cfg.v_slew             = 5000.0f;
    cfg.filter_tau         = 2.0e-3f;
    cfg.v_trip             = 450.0f;
    cfg.i_trip             = 20.0f;
    return dpc_mppt_init_f32(&s_mppt, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为光伏阵列实测 Vpv / Ipv 与调度限功率 p_limit，将 out.v_ref 送入前级 Boost 电压环 */
    const dpc_f32_t         p_lim = (ref > 1.0f) ? ref : 0.0f;
    const dpc_f32_t         v_pv  = (fbk > 10.0f) ? fbk : 300.0f;
    const dpc_mppt_in_f32_t in    = {v_pv, 8.5f, p_lim, 0u, 1u, 1u, 1u};
    dpc_mppt_out_f32_t      out   = {0};
    dpc_mppt_fast_step_f32(&s_mppt, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.v_ref;
}

const char *dpck_app_title(void)
{
    return "DPCK_MPPT";
}
