/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief L3 公共运行框架全套串联（RateDiv + Seq + AppCommon + FSM + ParamShadow + Scope + Buck）
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <string.h>
#include <stddef.h>

static dpc_buck_f32_t      s_buck;
static dpc_ratediv_t       s_div_slow;
static dpc_seq_t           s_seq;
static dpc_seq_out_t       s_seq_out;
static dpc_app_lifecycle_t s_life;
static dpc_fsm_t           s_fsm;
static dpc_param_shadow_t  s_shadow;
static dpc_scope_f32_t     s_scope;
static dpc_f32_t           s_v_ref_active = 12.0f;

static const dpc_fsm_rule_t s_fsm_rules[] = {
    {0u, 1u, 1u, 1u}, /* STANDBY --(START)--> RUN */
    {1u, 2u, 2u, 2u}, /* RUN     --(FAULT)--> FAULT */
    {2u, 3u, 0u, 3u}, /* FAULT   --(RESET)--> STANDBY */
};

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
    const dpc_ratediv_cfg_t rcfg = {10u, 0u};
    const dpc_seq_cfg_t     qcfg = {2u, 5u, 10u, 5u, 100u, 1u, 0u};
    const dpc_fsm_cfg_t     fcfg = {s_fsm_rules, 3u, 3u, 0u, 0u};
    uint32_t                w0   = 0u;
    const dpc_f32_t         v0   = 12.0f;
    (void)memcpy(&w0, &v0, sizeof(w0));
    if ((dpc_ratediv_init(&s_div_slow, &rcfg) != DPC_OK) ||
        (dpc_seq_init(&s_seq, &qcfg) != DPC_OK) ||
        (dpc_app_lifecycle_init(&s_life) != DPC_OK) ||
        (dpc_fsm_init(&s_fsm, &fcfg) != DPC_OK) ||
        (dpc_param_shadow_init(&s_shadow, &w0, 1u) != DPC_OK))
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
    uint32_t word = 0u;
    if (dpc_param_shadow_consume(&s_shadow, &word) != 0u)
    {
        (void)memcpy(&s_v_ref_active, &word, sizeof(s_v_ref_active));
    }
    const dpc_f32_t v_ref = (ref > 0.1f) ? ref : s_v_ref_active;

    if (dpc_ratediv_step(&s_div_slow) != 0u)
    {
        const dpc_seq_in_t sin = {1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u};
        (void)dpc_seq_step(&s_seq, &sin, &s_seq_out);
        const dpc_app_lifecycle_in_t lin = {1u, 1u, 1u, 1u, 0u, 0u};
        (void)dpc_app_lifecycle_step(&s_life, &lin);
        if (s_life.state == DPC_APP_STATE_RUN)
        {
            dpc_fsm_step_out_t fout = {0};
            (void)dpc_fsm_step(&s_fsm, 1u, &fout);
        }
    }

    /* [BSP HOOK] 将 48.0f / fbk / 2.0f 替换为实测 ADC Vin / Vout / IL */
    const uint16_t          pwm_ok = (uint16_t)(dpc_app_pwm_permitted(&s_life) && (s_seq_out.pwm_en != 0u));
    const dpc_buck_in_f32_t in     = {48.0f, fbk, 2.0f, v_ref, pwm_ok, 1u};
    dpc_buck_out_f32_t      out    = {0};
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
    return "DPCK_COMMON_FRAMEWORK";
}
