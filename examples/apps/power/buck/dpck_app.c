/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 同步 Buck 平均电流双环 + 触发录波（48V -> 12V）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_buck_f32_t  s_buck;
static dpc_scope_f32_t s_scope;

dpc_status_t dpck_app_init(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_buck_cfg_f32_t cfg = {0};
    cfg.mode               = DPC_BUCK_CURRENT_MODE;
    cfg.ts                 = ts;
    cfg.slew               = 2000.0f;
    cfg.v_in_min           = 20.0f;
    cfg.v_in_max           = 65.0f;
    cfg.v_out_trip         = 18.0f;
    cfg.current_trip       = 15.0f;
    cfg.outer              = (dpc_pi_cfg_f32_t){0.8f, 600.0f, ts, 0.0f, 12.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.04f, 400.0f, ts, 0.0f, 0.90f};
    if (dpc_buck_init_f32(&s_buck, &cfg) != DPC_OK)
    {
        return DPC_ERR_RANGE;
    }
    const dpc_scope_cfg_f32_t scfg = {0.0f, 64u, 16u, 1u, 2u, 0u, DPC_SCOPE_TRIG_IMMEDIATE, 0u};
    if (dpc_scope_init_f32(&s_scope, &scfg) != DPC_OK)
    {
        return DPC_ERR_RANGE;
    }
    (void)dpc_scope_arm_f32(&s_scope);
    return DPC_OK;
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 将 48.0f / fbk / 2.0f 替换为实测 ADC Vin / Vout / IL 采样 */
    const dpc_f32_t         v_ref = (ref > 0.1f) ? ref : 12.0f;
    const dpc_buck_in_f32_t in    = {48.0f, fbk, 2.0f, v_ref, 1u, 1u};
    dpc_buck_out_f32_t      out   = {0};
    dpc_buck_fast_step_f32(&s_buck, &in, &out);
    const dpc_f32_t ch[2] = {fbk, out.duty};
    (void)dpc_scope_push_f32(&s_scope, ch);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty;
}

const char *dpck_app_title(void)
{
    return "DPCK_BUCK";
}
