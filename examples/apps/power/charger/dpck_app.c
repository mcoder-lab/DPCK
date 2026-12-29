/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 多段电池充电器管理（Trickle -> CC -> CV -> Float）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_charger_f32_t s_charger;

dpc_status_t dpck_app_init(void)
{
    dpc_charger_cfg_f32_t cfg = {0};
    cfg.ts                    = 0.01f;
    cfg.v_min_detect          = 20.0f;
    cfg.v_precharge           = 42.0f;
    cfg.v_cv                  = 54.6f;
    cfg.v_float               = 53.5f;
    cfg.v_recharge            = 52.0f;
    cfg.v_cv_enter_tol        = 0.2f;
    cfg.v_trip                = 58.0f;
    cfg.i_trickle             = 2.0f;
    cfg.i_cc                  = 20.0f;
    cfg.i_term                = 1.5f;
    cfg.i_float               = 3.0f;
    cfg.i_trip                = 30.0f;
    cfg.temp_ref_c            = 25.0f;
    cfg.temp_comp_v_c         = -0.08f;
    cfg.temp_min_c            = 0.0f;
    cfg.temp_max_c            = 75.0f;
    cfg.derate_start_c        = 50.0f;
    cfg.derate_end_c          = 70.0f;
    cfg.derate_min            = 0.2f;
    cfg.max_trickle_s         = 60.0f;
    cfg.max_charge_s          = 36000.0f;
    cfg.term_confirm          = 5u;
    return dpc_charger_init_f32(&s_charger, &cfg);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 将 v_bat / i_bat / temp_c 替换为真实电池采样，并将 out.v_ref / out.i_ref 送入下级 DC-DC 环 */
    (void)ref;
    const dpc_f32_t            v_bat = (fbk > 10.0f) ? fbk : 48.0f;
    const dpc_charger_in_f32_t in    = {v_bat, 10.0f, 25.0f, 1u, 1u, 1u};
    dpc_charger_out_f32_t      out   = {0};
    dpc_charger_fast_step_f32(&s_charger, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.i_ref;
}

const char *dpck_app_title(void)
{
    return "DPCK_CHARGER";
}
