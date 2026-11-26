# SPDX-License-Identifier: Apache-2.0
"""Topology-specific C99 starter templates for DPCK Studio (Host / STM32 / CCS / Vitis).

Covers all 24 L3 power/energy/motor applications plus the L3 common framework.
Every generated file is zero-warning under C99 (`-Wall -Wextra -Werror`) and requires
zero external vendor SDK headers (no C2000Ware / STM32 HAL / Vivado BSP dependency),
with clear `[BSP HOOK]` markers showing where to wire real ADC / PWM / encoder hardware.
"""

from __future__ import annotations

from dpck_tools.studio.catalog import ExampleEntry
from dpck_tools.studio.session import ConfigSummary


def _core_profile_body(profile: str) -> tuple[str, str, str, str]:
    """Return (extra_includes, state_and_init_c, step_fn_c, summary_desc) for a topology profile.

    Every profile exposes two internal static functions:
      static dpc_status_t dpck_ex_init(void);
      static dpc_f32_t    dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out);
    """
    if profile == "common_framework":
        return (
            "#include <string.h>\n",
            """static dpc_buck_f32_t      s_buck;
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

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "L3 公共运行框架全套串联（RateDiv + Seq + AppCommon + FSM + ParamShadow + Scope + Buck）",
        )

    # ---------------- DC-DC Topologies (7) ----------------

    if profile == "buck":
        return (
            "",
            """static dpc_buck_f32_t  s_buck;
static dpc_scope_f32_t s_scope;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "同步 Buck 平均电流双环 + 触发录波（48V -> 12V）",
        )

    if profile == "llc":
        return (
            "",
            """static dpc_llc_f32_t s_llc;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "半桥 LLC 谐振变换器（400V -> 48V，PFM 变频 + 轻载 Burst）",
        )

    if profile == "buck_il":
        return (
            "",
            """static dpc_buck_il_f32_t s_buck_il;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t       ts  = 10.0e-6f;
    dpc_buck_il_cfg_f32_t cfg = {0};
    cfg.phase_count           = 3u;
    cfg.min_phases            = 1u;
    cfg.shed_dwell_ticks      = 40u;
    cfg.ts                    = ts;
    cfg.slew                  = 4000.0f;
    cfg.v_in_min              = 36.0f;
    cfg.v_in_max              = 60.0f;
    cfg.v_out_trip            = 16.0f;
    cfg.phase_current_trip    = 15.0f;
    cfg.shed_down_per_phase   = 1.5f;
    cfg.shed_up_per_phase     = 3.5f;
    cfg.outer                 = (dpc_pi_cfg_f32_t){6.0f, 6000.0f, ts, 0.0f, 30.0f};
    cfg.inner                 = (dpc_pi_cfg_f32_t){0.08f, 600.0f, ts, 0.0f, 0.90f};
    return dpc_buck_il_init_f32(&s_buck_il, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测 Vin / Vout 与 3 相电感电流，将 out.duty[0..2] 与 out.phase_enable[0..2] 写入交错 PWM */
    const dpc_f32_t            v_ref = (ref > 0.1f) ? ref : 12.0f;
    const dpc_buck_il_in_f32_t in    = {48.0f, fbk, {4.0f, 4.0f, 4.0f, 0.0f}, v_ref, 1u, 1u};
    dpc_buck_il_out_f32_t      out   = {0};
    dpc_buck_il_fast_step_f32(&s_buck_il, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty[0];
}""",
            "多相交错并联 Buck（48V -> 12V，3 相均流 + 轻载切相）",
        )

    if profile == "fsbb":
        return (
            "",
            """static dpc_fsbb_f32_t s_fsbb;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_fsbb_cfg_f32_t cfg = {0};
    cfg.ts                 = ts;
    cfg.slew               = 4800.0f;
    cfg.v_in_min           = 10.0f;
    cfg.v_in_max           = 60.0f;
    cfg.v_out_trip         = 35.0f;
    cfg.current_trip       = 25.0f;
    cfg.duty_min           = 0.02f;
    cfg.duty_buck_max      = 0.96f;
    cfg.duty_boost_max     = 0.75f;
    cfg.blend_band         = 0.08f;
    cfg.outer              = (dpc_pi_cfg_f32_t){0.6f, 600.0f, ts, 0.0f, 20.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.08f, 400.0f, ts, 0.0f, 1.75f};
    return dpc_fsbb_init_f32(&s_fsbb, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测 Vin / Vout / IL，将 out.duty_buck 与 out.duty_boost 写入四开关两对互补桥臂 */
    const dpc_f32_t         v_ref = (ref > 0.1f) ? ref : 24.0f;
    const dpc_fsbb_in_f32_t in    = {24.0f, fbk, 3.0f, v_ref, 1u, 1u};
    dpc_fsbb_out_f32_t      out   = {0};
    dpc_fsbb_fast_step_f32(&s_fsbb, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty_buck;
}""",
            "四开关升降压 FSBB（10~60V -> 24V，Buck/BB/Boost 三区平滑切换）",
        )

    if profile == "psfb":
        return (
            "",
            """static dpc_psfb_f32_t s_psfb;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_psfb_cfg_f32_t cfg = {0};
    cfg.ts                 = ts;
    cfg.slew               = 9600.0f;
    cfg.v_in_min           = 320.0f;
    cfg.v_in_max           = 450.0f;
    cfg.v_out_trip         = 68.0f;
    cfg.i_pri_trip         = 15.0f;
    cfg.i_out_trip         = 30.0f;
    cfg.duty_eff_max       = 0.85f;
    cfg.burst_ref_max      = 20.0f;
    cfg.burst_enable       = 1u;
    cfg.burst              = (dpc_burst_cfg_f32_t){0.08f, 0.16f, 20u, 20u};
    cfg.outer              = (dpc_pi_cfg_f32_t){0.5f, 400.0f, ts, 0.0f, 20.0f};
    cfg.inner              = (dpc_pi_cfg_f32_t){0.05f, 300.0f, ts, 0.0f, 0.85f};
    return dpc_psfb_init_f32(&s_psfb, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测 400V 母线、Vout、原副边电流，将 out.lagging_phase 与 out.burst_gate 写入移相 PWM */
    const dpc_f32_t         v_ref = (ref > 0.1f) ? ref : 48.0f;
    const dpc_psfb_in_f32_t in    = {400.0f, fbk, 2.0f, 10.0f, v_ref, 1u, 1u, 1u};
    dpc_psfb_out_f32_t      out   = {0};
    dpc_psfb_fast_step_f32(&s_psfb, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.lagging_phase;
}""",
            "移相全桥隔离 DC-DC（PSFB，400V -> 48V + 轻载 Burst）",
        )

    if profile == "dab_sps":
        return (
            "",
            """static dpc_dab_sps_f32_t s_dab_sps;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    dpc_dab_sps_cfg_f32_t cfg = {0};
    cfg.ts                    = ts;
    cfg.slew                  = 350.0f;
    cfg.primary_min           = 30.0f;
    cfg.primary_max           = 60.0f;
    cfg.secondary_min         = 10.0f;
    cfg.secondary_trip        = 75.0f;
    cfg.current_trip          = 20.0f;
    cfg.phase_limit           = 0.20f;
    cfg.voltage               = (dpc_pi_cfg_f32_t){0.012f, 2.5f, ts, -0.20f, 0.20f};
    return dpc_dab_sps_init_f32(&s_dab_sps, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测原边/副边电压与电感电流，将 out.phase.shift 写入副边桥移相寄存器 */
    const dpc_f32_t            v_ref = (ref > 1.0f) ? ref : 44.0f;
    const dpc_f32_t            v_sec = (fbk > 1.0f) ? fbk : 36.0f;
    const dpc_dab_sps_in_f32_t in    = {48.0f, v_sec, 3.0f, v_ref, 1u, 1u, 1u};
    dpc_dab_sps_out_f32_t      out   = {0};
    dpc_dab_sps_fast_step_f32(&s_dab_sps, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.phase.shift;
}""",
            "双有源桥 DAB 单移相（SPS，48V <-> 44V）",
        )

    if profile == "dab_eps":
        return (
            "",
            """static dpc_dab_eps_f32_t s_dab_eps;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t       ts   = 50.0e-6f;
    dpc_dab_sps_cfg_f32_t scfg = {0};
    scfg.ts                    = ts;
    scfg.slew                  = 350.0f;
    scfg.primary_min           = 30.0f;
    scfg.primary_max           = 60.0f;
    scfg.secondary_min         = 10.0f;
    scfg.secondary_trip        = 75.0f;
    scfg.current_trip          = 20.0f;
    scfg.phase_limit           = 0.20f;
    scfg.voltage               = (dpc_pi_cfg_f32_t){0.012f, 2.5f, ts, -0.20f, 0.20f};
    const dpc_dab_eps_cfg_f32_t ecfg = {scfg, 0.04f};
    return dpc_dab_eps_init_f32(&s_dab_eps, &ecfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测原/副边电压电流，将 out.bridge.inner（内移相）与 out.bridge.outer（外移相）写入 PWM */
    const dpc_f32_t            v_ref = (ref > 1.0f) ? ref : 44.0f;
    const dpc_f32_t            v_sec = (fbk > 1.0f) ? fbk : 36.0f;
    const dpc_dab_sps_in_f32_t in    = {48.0f, v_sec, 3.0f, v_ref, 1u, 1u, 1u};
    dpc_dab_eps_out_f32_t      out   = {0};
    dpc_dab_eps_fast_step_f32(&s_dab_eps, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.bridge.outer;
}""",
            "双有源桥 DAB 扩展移相（EPS，原边内移相 + 桥间外移相）",
        )

    # ---------------- PFC Topologies (3) ----------------

    if profile == "boost_pfc":
        return (
            "",
            """static dpc_boost_pfc_f32_t s_boost_pfc;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t         ts  = 50.0e-6f;
    const dpc_f32_t         w0  = 314.159265f;
    dpc_boost_pfc_cfg_f32_t cfg = {0};
    cfg.ts                      = ts;
    cfg.ac_peak                 = 311.127f;
    cfg.ac_limit                = 380.0f;
    cfg.bus_min                 = 250.0f;
    cfg.bus_trip                = 480.0f;
    cfg.current_trip            = 30.0f;
    cfg.duty_max                = 0.95f;
    cfg.zero_band               = 8.0f;
    cfg.slew                    = 800.0f;
    cfg.voltage_div             = 10u;
    cfg.grid.srf                = (dpc_srf_pll_cfg_f32_t){ts, 90.0f, 2000.0f, w0, 260.0f, 370.0f};
    cfg.grid.k                  = 1.4142135f;
    cfg.grid.input_scale        = 1.0f / 311.127f;
    cfg.voltage                 = (dpc_pi_cfg_f32_t){0.08f, 1.8f, ts * 10.0f, 0.0f, 20.0f};
    cfg.current                 = (dpc_pi_cfg_f32_t){0.03f, 20.0f, ts, -0.5f, 0.5f};
    return dpc_boost_pfc_init_f32(&s_boost_pfc, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测交流网压 Vac、直流母线 Vbus 与电感电流 IL */
    const dpc_f32_t              vbus_ref = (ref > 100.0f) ? ref : 400.0f;
    const dpc_f32_t              vbus     = (fbk > 100.0f) ? fbk : 380.0f;
    const dpc_boost_pfc_in_f32_t in       = {220.0f, vbus, 4.0f, vbus_ref, 1u, 1u, 1u};
    dpc_boost_pfc_out_f32_t      out      = {0};
    dpc_boost_pfc_fast_step_f32(&s_boost_pfc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty;
}""",
            "单相桥式 Boost PFC 整流器（220Vac -> 400Vdc）",
        )

    if profile == "totem_pfc":
        return (
            "",
            """static dpc_totem_pfc_f32_t s_totem_pfc;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t         ts   = 50.0e-6f;
    const dpc_f32_t         w0   = 314.159265f;
    dpc_boost_pfc_cfg_f32_t bcfg = {0};
    bcfg.ts                      = ts;
    bcfg.ac_peak                 = 311.127f;
    bcfg.ac_limit                = 380.0f;
    bcfg.bus_min                 = 250.0f;
    bcfg.bus_trip                = 480.0f;
    bcfg.current_trip            = 30.0f;
    bcfg.duty_max                = 0.95f;
    bcfg.zero_band               = 8.0f;
    bcfg.slew                    = 800.0f;
    bcfg.voltage_div             = 10u;
    bcfg.grid.srf                = (dpc_srf_pll_cfg_f32_t){ts, 90.0f, 2000.0f, w0, 260.0f, 370.0f};
    bcfg.grid.k                  = 1.4142135f;
    bcfg.grid.input_scale        = 1.0f / 311.127f;
    bcfg.voltage                 = (dpc_pi_cfg_f32_t){0.08f, 1.8f, ts * 10.0f, 0.0f, 20.0f};
    bcfg.current                 = (dpc_pi_cfg_f32_t){0.03f, 20.0f, ts, -0.5f, 0.5f};
    const dpc_totem_pfc_cfg_f32_t tcfg = {bcfg, 12.0f, 3.0f, 4u};
    return dpc_totem_pfc_init_f32(&s_totem_pfc, &tcfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测网压 Vac、母线 Vbus 与有符号电感电流，按 out.lf_positive/lf_negative/blanking 控桥臂 */
    const dpc_f32_t              vbus_ref = (ref > 100.0f) ? ref : 400.0f;
    const dpc_f32_t              vbus     = (fbk > 100.0f) ? fbk : 390.0f;
    const dpc_totem_pfc_in_f32_t in       = {220.0f, vbus, 3.0f, vbus_ref, 1u, 1u, 1u, 1u};
    dpc_totem_pfc_out_f32_t      out      = {0};
    dpc_totem_pfc_fast_step_f32(&s_totem_pfc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty;
}""",
            "单相图腾柱无桥 PFC（过零消隐 + 工频臂换向）",
        )

    if profile == "vienna_pfc":
        return (
            "",
            """static dpc_vienna_pfc_f32_t s_vienna;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t          ts  = 50.0e-6f;
    dpc_vienna_pfc_cfg_f32_t cfg = {0};
    cfg.ts                       = ts;
    cfg.grid_nominal             = 311.127f;
    cfg.grid_min                 = 220.0f;
    cfg.grid_max                 = 390.0f;
    cfg.bus_min                  = 600.0f;
    cfg.bus_trip                 = 920.0f;
    cfg.half_bus_trip            = 480.0f;
    cfg.np_imbalance_trip        = 100.0f;
    cfg.np_inject_limit          = 0.25f;
    cfg.current_limit            = 40.0f;
    cfg.iq_limit                 = 5.0f;
    cfg.current_trip             = 60.0f;
    cfg.v_ref_slew               = 2000.0f;
    cfg.boost_l                  = 1.5e-3f;
    cfg.duty_guard               = 0.02f;
    cfg.lock_tol                 = 0.05f;
    cfg.lock_samples             = 60u;
    cfg.pll                      = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 6000.0f, 314.159265f, 250.0f, 380.0f};
    cfg.vbus_pi                  = (dpc_pi_cfg_f32_t){0.35f, 12.0f, ts, -5.0f, 45.0f};
    cfg.np_pi                    = (dpc_pi_cfg_f32_t){0.008f, 0.2f, ts, -0.25f, 0.25f};
    cfg.id_pi                    = (dpc_pi_cfg_f32_t){12.0f, 1500.0f, ts, -400.0f, 400.0f};
    cfg.iq_pi                    = (dpc_pi_cfg_f32_t){12.0f, 1500.0f, ts, -400.0f, 400.0f};
    return dpc_vienna_pfc_init_f32(&s_vienna, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为三相网压、三相电感电流与上下分裂母线 V_pos/V_neg 采样 */
    const dpc_f32_t               vbus_ref = (ref > 100.0f) ? ref : 720.0f;
    const dpc_f32_t               v_half   = (fbk > 100.0f) ? (0.5f * fbk) : 360.0f;
    const dpc_abc_f32_t           vg       = {311.127f, -155.563f, -155.563f};
    const dpc_abc_f32_t           ig       = {10.0f, -5.0f, -5.0f};
    const dpc_vienna_pfc_in_f32_t in       = {vg, ig, v_half, v_half, vbus_ref, 0.0f, 1u, 1u, 1u, 1u};
    dpc_vienna_pfc_out_f32_t      out      = {0};
    dpc_vienna_pfc_fast_step_f32(&s_vienna, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty_sw.a;
}""",
            "三相三电平 Vienna PFC 整流器（SRF-PLL + 中点平衡）",
        )

    # ---------------- DC-AC Topologies (3) ----------------

    if profile == "inv_1ph":
        return (
            "",
            """static dpc_inv_1ph_f32_t s_inv_1ph;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "单相全桥逆变器（离网 50Hz PR 双环 / 并网 SOGI-PLL）",
        )

    if profile == "grid_tie":
        return (
            "",
            """static dpc_grid_tie_f32_t s_grid_tie;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t        ts  = 50.0e-6f;
    dpc_grid_tie_cfg_f32_t cfg = {0};
    cfg.ts                     = ts;
    cfg.pll                    = (dpc_srf_pll_cfg_f32_t){ts, 0.8f, 25.0f, 314.159265f, 250.0f, 380.0f};
    cfg.d                      = (dpc_pi_cfg_f32_t){8.0f, 1200.0f, ts, -350.0f, 350.0f};
    cfg.q                      = (dpc_pi_cfg_f32_t){8.0f, 1200.0f, ts, -350.0f, 350.0f};
    cfg.grid_nominal           = 311.127f;
    cfg.grid_min               = 160.0f;
    cfg.grid_max               = 390.0f;
    cfg.bus_min                = 600.0f;
    cfg.bus_trip               = 850.0f;
    cfg.current_trip           = 50.0f;
    cfg.current_limit          = 25.0f;
    cfg.reference_slew         = 1000.0f;
    cfg.filter_l               = 2.0e-3f;
    cfg.active_damping         = 1.0f;
    cfg.ride_reactive          = 0.15f;
    cfg.duty_guard             = 0.02f;
    cfg.lock_tol               = 0.08f;
    cfg.lock_samples           = 50u;
    return dpc_grid_tie_init_f32(&s_grid_tie, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为三相网压、并网电流、LCL 电容电流与直流母线采样 */
    const dpc_f32_t             id_ref = (ref > 0.1f) ? ref : 12.0f;
    const dpc_f32_t             vdc    = (fbk > 100.0f) ? fbk : 700.0f;
    const dpc_abc_f32_t         vg     = {311.127f, -155.563f, -155.563f};
    const dpc_abc_f32_t         ig     = {10.0f, -5.0f, -5.0f};
    const dpc_abc_f32_t         icap   = {0.0f, 0.0f, 0.0f};
    const dpc_grid_tie_in_f32_t in     = {vg, ig, icap, vdc, id_ref, 0.0f, 1u, 1u, 1u, 1u};
    dpc_grid_tie_out_f32_t      out    = {0};
    dpc_grid_tie_fast_step_f32(&s_grid_tie, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty.a;
}""",
            "三相并网逆变器（SRF-PLL + dq 解耦 + LCL 阻尼 + LVRT）",
        )

    if profile == "vsg_pcs":
        return (
            "",
            """static dpc_vsg_pcs_f32_t s_pcs;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t       ts   = 100.0e-6f;
    const dpc_f32_t       w0   = 314.159265f;
    dpc_vsg_pcs_cfg_f32_t cfg  = {0};
    cfg.ts                     = ts;
    cfg.omega_nom              = w0;
    cfg.omega_min              = 295.0f;
    cfg.omega_max              = 335.0f;
    cfg.v_nom                  = 311.127f;
    cfg.v_min                  = 260.0f;
    cfg.v_max                  = 350.0f;
    cfg.inertia_j              = 0.08f;
    cfg.damping_dp             = 1500.0f;
    cfg.droop_kq               = 1.0e-3f;
    cfg.virt_r                 = 0.2f;
    cfg.virt_l                 = 1.0e-3f;
    cfg.filter_l               = 2.0e-3f;
    cfg.power_tau              = 0.005f;
    cfg.sync_kp_angle          = 25.0f;
    cfg.sync_kp_volt           = 0.5f;
    cfg.sync_angle_tol         = 0.08f;
    cfg.sync_volt_tol          = 10.0f;
    cfg.sync_confirm           = 30u;
    cfg.bus_min                = 620.0f;
    cfg.bus_trip               = 850.0f;
    cfg.vac_trip               = 450.0f;
    cfg.current_trip           = 60.0f;
    cfg.current_limit          = 40.0f;
    cfg.duty_guard             = 0.02f;
    cfg.v_pi                   = (dpc_pi_cfg_f32_t){0.08f, 15.0f, ts, -40.0f, 40.0f};
    cfg.i_pi                   = (dpc_pi_cfg_f32_t){6.0f, 400.0f, ts, -380.0f, 380.0f};
    cfg.grid_pll.srf           = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 2500.0f, w0, 260.0f, 370.0f};
    cfg.grid_pll.k             = 1.4142135f;
    cfg.grid_pll.min_amplitude = 0.5f;
    cfg.grid_pll.q_tolerance   = 0.08f;
    cfg.grid_pll.confirm_ticks = 30u;
    return dpc_vsg_pcs_init_f32(&s_pcs, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为滤波电容电压、输出电流、网侧电压与母线电压采样 */
    const dpc_f32_t            p_ref = (ref > 1.0f) ? ref : 2000.0f;
    const dpc_f32_t            vdc   = (fbk > 100.0f) ? fbk : 750.0f;
    const dpc_abc_f32_t        vc    = {311.127f, -155.563f, -155.563f};
    const dpc_abc_f32_t        io    = {8.0f, -4.0f, -4.0f};
    const dpc_vsg_pcs_in_f32_t in    = {vc, io, vc, vdc, p_ref, 0.0f, DPC_VSG_MODE_ISLAND, 1u, 1u, 1u};
    dpc_vsg_pcs_out_f32_t      out   = {0};
    dpc_vsg_pcs_fast_step_f32(&s_pcs, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty.a;
}""",
            "三相构网型储能 PCS（VSG + 虚拟阻抗 + 预同步）",
        )

    # ---------------- Energy & Storage Topologies (3) ----------------

    if profile == "mppt":
        return (
            "",
            """static dpc_mppt_f32_t s_mppt;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "光伏 MPPT 最大功率点追踪（INC 变步长 + 限功率回退）",
        )

    if profile == "charger":
        return (
            "",
            """static dpc_charger_f32_t s_charger;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "多段电池充电器管理（Trickle -> CC -> CV -> Float）",
        )

    if profile == "bidir_dcdc":
        return (
            "",
            """static dpc_bidir_dcdc_f32_t s_bidir;

static dpc_status_t dpck_ex_init(void)
{
    dpc_bidir_dcdc_cfg_f32_t cfg = {0};
    cfg.ts                       = 5.0e-5f;
    cfg.hv_min                   = 300.0f;
    cfg.hv_trip                  = 460.0f;
    cfg.lv_min                   = 36.0f;
    cfg.lv_trip                  = 62.0f;
    cfg.i_charge_max             = 30.0f;
    cfg.i_discharge_max          = 30.0f;
    cfg.i_trip                   = 45.0f;
    cfg.p_charge_max             = 1200.0f;
    cfg.p_discharge_max          = 1200.0f;
    cfg.i_slew                   = 2000.0f;
    cfg.duty_min                 = 0.02f;
    cfg.duty_max                 = 0.95f;
    cfg.i_pi                     = (dpc_pi_cfg_f32_t){1.5f, 1200.0f, cfg.ts, -350.0f, 350.0f};
    cfg.v_hv_pi                  = (dpc_pi_cfg_f32_t){2.0f, 400.0f, cfg.ts, -35.0f, 35.0f};
    cfg.v_lv_pi                  = (dpc_pi_cfg_f32_t){2.0f, 400.0f, cfg.ts, -35.0f, 35.0f};
    return dpc_bidir_dcdc_init_f32(&s_bidir, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测高压母线 Vhv、低压电池 Vlv 与双向电感电流 IL，将 out.duty_high 写入互补半桥 PWM */
    const dpc_f32_t               i_cmd = (ref != 0.0f) ? ref : 10.0f;
    const dpc_bidir_dcdc_in_f32_t in    = {400.0f, 48.0f, fbk, i_cmd, 400.0f, 48.0f,
                                           DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
    dpc_bidir_dcdc_out_f32_t      out   = {0};
    dpc_bidir_dcdc_fast_step_f32(&s_bidir, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty_high;
}""",
            "双向同步 Buck/Boost 储能 DC-DC（400V <-> 48V，无扰过零充放电）",
        )

    # ---------------- Motor / Servo / Ident Topologies (8) ----------------

    if profile == "foc":
        return (
            "",
            """static dpc_mc_foc_f32_t s_foc;
static dpc_ratediv_t    s_div_speed;
static uint32_t         s_enc_cnt = 0u;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "编码器 PMSM FOC 速度/电流双环",
        )

    if profile == "mc_hall":
        return (
            "",
            """static dpc_mc_hall_f32_t s_mc_hall;
static uint32_t          s_hall_div = 0u;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "三路霍尔有感 PMSM FOC（边沿测速 + 扇区预测）",
        )

    if profile == "mc_smo":
        return (
            "",
            """static dpc_mc_smo_f32_t s_smo;
static uint32_t         s_slow_cnt = 0u;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t      ts    = 50.0e-6f;
    dpc_mc_smo_cfg_f32_t cfg   = {0};
    cfg.current.d              = (dpc_pi_cfg_f32_t){2.5f, 450.0f, ts, -24.0f, 24.0f};
    cfg.current.q              = cfg.current.d;
    cfg.current.ld             = 2.0e-3f;
    cfg.current.lq             = 2.0e-3f;
    cfg.current.flux           = 0.04f;
    cfg.current.duty_guard     = 0.02f;
    cfg.current.dead_band      = 0.1f;
    cfg.observer.pll           = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 3400.0f, 120.0f, 20.0f, 600.0f};
    cfg.observer.rs            = 0.35f;
    cfg.observer.ls            = 2.0e-3f;
    cfg.observer.slide_gain    = 12.0f;
    cfg.observer.boundary      = 0.8f;
    cfg.observer.emf_tau       = 0.6e-3f;
    cfg.observer.emf_scale     = 0.12f;
    cfg.observer.emf_min       = 3.0f;
    cfg.observer.q_tolerance   = 0.38f;
    cfg.observer.confirm_ticks = 100u;
    cfg.speed                  = (dpc_pi_cfg_f32_t){0.09f, 2.5f, ts * 20.0f, -6.0f, 6.0f};
    cfg.current_trip           = 15.0f;
    cfg.bus_min                = 20.0f;
    cfg.bus_max                = 65.0f;
    cfg.align_current          = 1.5f;
    cfg.if_current             = 0.55f;
    cfg.if_accel               = 150.0f;
    cfg.if_omega_max           = 340.0f;
    cfg.speed_limit            = 250.0f;
    cfg.transfer_angle         = 0.85f;
    cfg.transfer_speed         = 140.0f;
    cfg.pole_pairs             = 4u;
    cfg.align_ticks            = 300u;
    cfg.transfer_ticks         = 100u;
    cfg.if_timeout             = 35000u;
    return dpc_mc_smo_init_f32(&s_smo, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测三相电流与上一拍施加的 alpha/beta 电压 */
    const dpc_f32_t           w_ref = (ref > 0.1f) ? ref : 75.0f;
    const dpc_abc_f32_t       i_abc = {fbk, -0.5f * fbk, -0.5f * fbk};
    const dpc_ab_f32_t        v_ab  = {0.0f, 0.0f};
    const dpc_mc_smo_in_f32_t in    = {i_abc, v_ab, 48.0f, 1u, 1u};
    dpc_mc_smo_out_f32_t      out   = {0};
    dpc_mc_smo_fast_step_f32(&s_smo, &in, &out);
    if ((++s_slow_cnt % 20u) == 0u)
    {
        dpc_mc_smo_slow_step_f32(&s_smo, w_ref);
    }
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.control.duty.a;
}""",
            "PMSM 滑模观测器（SMO）无感 FOC（ALIGN -> I/f -> CLOSED）",
        )

    if profile == "mc_mtpa_fw":
        return (
            "",
            """static dpc_mc_mtpa_fw_f32_t s_mtpa_fw;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "凸极 IPMSM MTPA 与电压圆闭环弱磁扩速",
        )

    if profile == "mc_hfi":
        return (
            "",
            """static dpc_mc_hfi_f32_t s_mc_hfi;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t      ts  = 50.0e-6f;
    dpc_mc_hfi_cfg_f32_t cfg = {0};
    cfg.ts                   = ts;
    cfg.ld                   = 0.8e-3f;
    cfg.lq                   = 2.4e-3f;
    cfg.flux                 = 0.06f;
    cfg.pole_pairs           = 4u;
    cfg.v_hfi                = 6.0f;
    cfg.v_pol                = 6.0f;
    cfg.pol_margin           = 0.02f;
    cfg.lock_ticks           = 300u;
    cfg.polarity_ticks       = 160u;
    cfg.omega_blend_lo       = 80.0f;
    cfg.omega_blend_hi       = 160.0f;
    cfg.i_limit              = 12.0f;
    cfg.i_trip               = 25.0f;
    cfg.bus_min              = 24.0f;
    cfg.bus_max              = 70.0f;
    cfg.speed_limit          = 150.0f;
    cfg.duty_guard           = 0.02f;
    cfg.dead_band            = 0.1f;
    cfg.id_pi                = (dpc_pi_cfg_f32_t){1.5f, 300.0f, ts, -30.0f, 30.0f};
    cfg.iq_pi                = (dpc_pi_cfg_f32_t){3.0f, 300.0f, ts, -30.0f, 30.0f};
    cfg.speed_pi             = (dpc_pi_cfg_f32_t){0.25f, 8.0f, ts, -12.0f, 12.0f};
    cfg.ato                  = (dpc_ato_cfg_f32_t){ts, 450.0f, 30000.0f, 600.0f};
    cfg.smo.pll              = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 5000.0f, 120.0f, 20.0f, 600.0f};
    cfg.smo.rs               = 0.3f;
    cfg.smo.ls               = 1.6e-3f;
    cfg.smo.slide_gain       = 18.0f;
    cfg.smo.boundary         = 0.6f;
    cfg.smo.emf_tau          = 1.5e-3f;
    cfg.smo.emf_scale        = 0.1f;
    cfg.smo.emf_min          = 1.5f;
    cfg.smo.q_tolerance      = 0.25f;
    cfg.smo.confirm_ticks    = 40u;
    return dpc_mc_hfi_init_f32(&s_mc_hfi, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测三相电流与直流母线电压，输出 out.duty 至三相逆变桥 PWM */
    const dpc_f32_t           iq_cmd = (ref != 0.0f) ? ref : 3.0f;
    const dpc_abc_f32_t       i_abc  = {fbk, -0.5f * fbk, -0.5f * fbk};
    const dpc_mc_hfi_in_f32_t in     = {i_abc, 48.0f, 0.0f, iq_cmd, DPC_HFI_MODE_TORQUE, 1u, 1u, 1u};
    dpc_mc_hfi_out_f32_t      out    = {0};
    dpc_mc_hfi_fast_step_f32(&s_mc_hfi, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty.a;
}""",
            "高频方波注入（HFI）零低速无感 + SMO 平滑融合",
        )

    if profile == "mc_servo":
        return (
            "",
            """static dpc_mc_servo_f32_t s_servo;

static dpc_status_t dpck_ex_init(void)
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
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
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
}""",
            "工业三环位置伺服（S 曲线 + 双机械谐振陷波 + 无扰切模）",
        )

    if profile == "mc_bldc":
        return (
            "",
            """static dpc_mc_bldc_f32_t s_bldc;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    dpc_mc_bldc_cfg_f32_t cfg = {0};
    cfg.speed_pi              = (dpc_pi_cfg_f32_t){0.08f, 3.0f, ts, 0.0f, 12.0f};
    cfg.current_pi            = (dpc_pi_cfg_f32_t){0.06f, 250.0f, ts, 0.0f, 0.92f};
    cfg.ts                    = ts;
    cfg.mode                  = DPC_BLDC_MODE_HALL;
    cfg.pole_pairs            = 4u;
    cfg.align_duty            = 0.15f;
    cfg.align_ticks           = 200u;
    cfg.ramp_duty             = 0.20f;
    cfg.omega_e_start         = 20.0f;
    cfg.omega_e_handover      = 100.0f;
    cfg.ramp_accel            = 200.0f;
    cfg.zcd_hyst_v            = 0.2f;
    cfg.demag_blank_ticks     = 5u;
    cfg.zcd_timeout_ticks     = 2000u;
    cfg.speed_slew            = 800.0f;
    cfg.speed_limit           = 300.0f;
    cfg.i_limit               = 12.0f;
    cfg.i_trip                = 20.0f;
    cfg.bus_min               = 20.0f;
    cfg.bus_max               = 80.0f;
    cfg.duty_min              = 0.02f;
    cfg.duty_max              = 0.92f;
    return dpc_mc_bldc_init_f32(&s_bldc, &cfg);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 替换为实测三相端电压、母线电流与 3 位霍尔 GPIO 编码 (1..6)，并输出 out.gate_mask */
    const dpc_f32_t            w_ref = (ref > 0.1f) ? ref : 80.0f;
    const dpc_abc_f32_t        vp    = {24.0f, 24.0f, 24.0f};
    const dpc_mc_bldc_in_f32_t in    = {vp, fbk, 48.0f, w_ref, 5u, 1u, 1u, 1u};
    dpc_mc_bldc_out_f32_t      out   = {0};
    dpc_mc_bldc_fast_step_f32(&s_bldc, &in, &out);
    if (faults_out != NULL)
    {
        *faults_out = out.faults;
    }
    return out.duty;
}""",
            "BLDC 六步方波驱动（霍尔 / 反电势过零无感换相）",
        )

    if profile == "motor_id":
        return (
            "",
            """static dpc_motor_id_f32_t s_motor_id;

static dpc_status_t dpck_ex_init(void)
{
    const dpc_motor_id_cfg_f32_t cfg = {50.0e-6f, 0.3f, 15.0f, 20.0f, 10.0f, 40.0f, 5.0f, 0.1f, 1.0f, 48u};
    if (dpc_motor_id_init_f32(&s_motor_id, &cfg) != DPC_OK)
    {
        return DPC_ERR_RANGE;
    }
    return dpc_motor_id_begin_f32(&s_motor_id, DPC_MOTOR_ID_RS);
}""",
            """static dpc_f32_t dpck_ex_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 按 RS -> LD -> LQ -> FLUX 阶段注入实测 vd/vq/id/iq，完成后调 dpc_motor_id_autotune_current_f32 */
    const dpc_f32_t           id_m = (fbk > 0.1f) ? fbk : 2.0f;
    const dpc_f32_t           vd_m = (ref > 0.1f) ? ref : (0.35f * id_m);
    dpc_motor_id_sample_f32_t s    = {0};
    s.id                           = id_m;
    s.vd                           = vd_m;
    s.valid                        = 1u;
    const dpc_status_t st          = dpc_motor_id_sample_f32(&s_motor_id, &s);
    if (faults_out != NULL)
    {
        *faults_out = (st == DPC_OK) ? 0u : 1u;
    }
    return vd_m;
}""",
            "PMSM 离线参数辨识（Rs / Ld / Lq / ψf）与电流环 PI 自动整定",
        )

    raise ValueError(f"Unsupported embedded/host template profile: {profile!r}")


def _host_closed_loop_sim_main(project_name: str, summary: ConfigSummary, example: ExampleEntry) -> str | None:
    """Return a rich closed-loop physical plant simulation main.c for key Host power topologies."""
    p = example.embedded_profile
    hdr = f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief {project_name} - {example.name}（Host 闭环物理模型仿真，由 DPCK Studio 生成）。
 *  @details 配置哈希：{summary.config_hash[:12]}，数学后端：{summary.trig_backend}。
 */
#include "dpck.h"
#include <math.h>
#include <stdio.h>
"""
    if p == "llc":
        return hdr + f"""
int main(void)
{{
    const dpc_f32_t   ts  = 50.0e-6f;
    dpc_llc_cfg_f32_t cfg = {{0}};
    cfg.voltage           = (dpc_pi_cfg_f32_t){{1200.0f, 35000.0f, ts, 0.0f, 60000.0f}};
    cfg.frequency         = (dpc_pfm_cfg_f32_t){{ts, 150000.0f, 90000.0f, 150000.0f, 400000.0f}};
    cfg.burst             = (dpc_burst_cfg_f32_t){{0.08f, 0.14f, 5u, 5u}};
    cfg.slew              = 400.0f;
    cfg.v_in_min          = 340.0f;
    cfg.v_in_max          = 430.0f;
    cfg.v_out_min         = 20.0f;
    cfg.v_out_trip        = 60.0f;
    cfg.current_trip      = 25.0f;
    cfg.inductive_floor   = 88000.0f;

    dpc_llc_f32_t     llc;
    dpc_llc_out_f32_t out = {{0}};
    if (dpc_llc_init_f32(&llc, &cfg) != DPC_OK)
    {{
        printf("ERROR: dpc_llc_init_f32 failed\\n");
        return 1;
    }}
    dpc_f32_t vout = 36.0f;
    for (uint32_t k = 0u; k < 10000u; ++k)
    {{
        const dpc_llc_in_f32_t in = {{400.0f, vout, 4.0f, 48.0f, 0.5f, 1u, 1u, 1u}};
        dpc_llc_fast_step_f32(&llc, &in, &out);
        if (out.faults != 0u)
        {{
            printf("ERROR: LLC fault 0x%08X at tick %u\\n", (unsigned)out.faults, (unsigned)k);
            return 2;
        }}
        const dpc_f32_t fn     = (out.frequency > 1.0f) ? (out.frequency / 100000.0f) : 1.5f;
        const dpc_f32_t v_open = (out.pwm_enable != 0u) ? (48.0f / (0.25f + 0.75f * fn)) : vout;
        vout += ts * ((v_open - vout) / 0.4f - vout / 12.0f) / 0.002f;
    }}
    printf("PASS {project_name} (APP_LLC): 400V -> %.2fV (f_sw=%.1f kHz, burst_on=%u)\\n",
           (double)vout, (double)(out.frequency * 1.0e-3f), (unsigned)out.burst_on);
    return (vout >= 47.0f && vout <= 49.0f) ? 0 : 3;
}}
"""
    if p == "boost_pfc":
        return hdr + f"""
int main(void)
{{
    const dpc_f32_t         ts  = 50.0e-6f;
    const dpc_f32_t         w0  = 314.159265f;
    dpc_boost_pfc_cfg_f32_t cfg = {{0}};
    cfg.ts                      = ts;
    cfg.ac_peak                 = 311.127f;
    cfg.ac_limit                = 380.0f;
    cfg.bus_min                 = 250.0f;
    cfg.bus_trip                = 480.0f;
    cfg.current_trip            = 30.0f;
    cfg.duty_max                = 0.95f;
    cfg.zero_band               = 8.0f;
    cfg.slew                    = 800.0f;
    cfg.voltage_div             = 10u;
    cfg.grid.srf                = (dpc_srf_pll_cfg_f32_t){{ts, 90.0f, 2000.0f, w0, 260.0f, 370.0f}};
    cfg.grid.k                  = 1.4142135f;
    cfg.grid.input_scale        = 1.0f / 311.127f;
    cfg.voltage                 = (dpc_pi_cfg_f32_t){{0.08f, 1.8f, ts * 10.0f, 0.0f, 20.0f}};
    cfg.current                 = (dpc_pi_cfg_f32_t){{0.03f, 20.0f, ts, -0.5f, 0.5f}};

    dpc_boost_pfc_f32_t     pfc;
    dpc_boost_pfc_out_f32_t out = {{0}};
    if (dpc_boost_pfc_init_f32(&pfc, &cfg) != DPC_OK)
    {{
        return 1;
    }}
    dpc_f32_t vbus = 350.0f, il = 0.0f;
    for (uint32_t k = 0u; k < 2000u; ++k)
    {{
        const dpc_f32_t        vac = 311.127f * sinf(w0 * (dpc_f32_t)k * ts);
        const dpc_f32_t        av  = (vac < 0.0f) ? -vac : vac;
        dpc_boost_pfc_in_f32_t in  = {{vac, vbus, il, 400.0f, 1u, 1u, 1u}};
        dpc_boost_pfc_fast_step_f32(&pfc, &in, &out);
        if (out.faults != 0u)
        {{
            return 2;
        }}
        const dpc_f32_t d = (out.pwm_enable != 0u) ? out.duty : 0.0f;
        il += ts * (av - (1.0f - d) * vbus) / 1.5e-3f;
        if (il < 0.0f)
        {{
            il = 0.0f;
        }}
        vbus += ts * ((1.0f - d) * il - vbus / 200.0f) / 1000.0e-6f;
    }}
    printf("PASS {project_name} (APP_BOOST_PFC): 220Vrms -> Vbus=%.1fV, duty=%.3f\\n",
           (double)vbus, (double)out.duty);
    return (vbus >= 360.0f && vbus <= 440.0f) ? 0 : 3;
}}
"""
    if p == "fsbb":
        return hdr + f"""
int main(void)
{{
    const dpc_f32_t    ts  = 10.0e-6f;
    dpc_fsbb_cfg_f32_t cfg = {{0}};
    cfg.ts                 = ts;
    cfg.slew               = 4800.0f;
    cfg.v_in_min           = 10.0f;
    cfg.v_in_max           = 60.0f;
    cfg.v_out_trip         = 35.0f;
    cfg.current_trip       = 25.0f;
    cfg.duty_min           = 0.02f;
    cfg.duty_buck_max      = 0.96f;
    cfg.duty_boost_max     = 0.75f;
    cfg.blend_band         = 0.08f;
    cfg.outer              = (dpc_pi_cfg_f32_t){{0.6f, 600.0f, ts, 0.0f, 20.0f}};
    cfg.inner              = (dpc_pi_cfg_f32_t){{0.08f, 400.0f, ts, 0.0f, 1.75f}};

    dpc_fsbb_f32_t     fsbb;
    dpc_fsbb_out_f32_t out = {{0}};
    if (dpc_fsbb_init_f32(&fsbb, &cfg) != DPC_OK)
    {{
        return 1;
    }}
    dpc_f32_t il = 0.0f, vout = 0.0f;
    uint32_t  seen = 0u;
    for (uint32_t k = 0u; k < 9000u; ++k)
    {{
        const dpc_f32_t         vin = (k < 3000u) ? 48.0f : ((k < 6000u) ? 24.0f : 16.0f);
        const dpc_fsbb_in_f32_t in  = {{vin, vout, il, 24.0f, 1u, 1u}};
        dpc_fsbb_fast_step_f32(&fsbb, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {{
            return 2;
        }}
        seen |= (UINT32_C(1) << out.region);
        il += ts * (out.duty_buck * vin - (1.0f - out.duty_boost) * vout - 0.1f * il) / 47.0e-6f;
        vout += ts * ((1.0f - out.duty_boost) * il - vout / 6.0f) / 100.0e-6f;
    }}
    printf("PASS {project_name} (APP_FSBB): Buck/BB/Boost 3-region Vout=%.2fV (d_bk=%.2f, d_bs=%.2f)\\n",
           (double)vout, (double)out.duty_buck, (double)out.duty_boost);
    return ((seen == 7u) && (vout >= 23.4f) && (vout <= 24.6f)) ? 0 : 3;
}}
"""
    if p == "dab_sps":
        return hdr + f"""
int main(void)
{{
    const dpc_f32_t       ts  = 50.0e-6f;
    dpc_dab_sps_cfg_f32_t cfg = {{0}};
    cfg.ts                    = ts;
    cfg.slew                  = 350.0f;
    cfg.primary_min           = 30.0f;
    cfg.primary_max           = 60.0f;
    cfg.secondary_min         = 10.0f;
    cfg.secondary_trip        = 75.0f;
    cfg.current_trip          = 20.0f;
    cfg.phase_limit           = 0.20f;
    cfg.voltage               = (dpc_pi_cfg_f32_t){{0.012f, 2.5f, ts, -0.20f, 0.20f}};

    dpc_dab_sps_f32_t     sps;
    dpc_dab_sps_out_f32_t out = {{0}};
    if (dpc_dab_sps_init_f32(&sps, &cfg) != DPC_OK)
    {{
        return 1;
    }}
    dpc_f32_t v_sec = 36.0f;
    for (uint32_t k = 0u; k < 6000u; ++k)
    {{
        const dpc_dab_sps_in_f32_t in = {{48.0f, v_sec, 3.0f, 44.0f, 1u, 1u, 1u}};
        dpc_dab_sps_fast_step_f32(&sps, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {{
            return 2;
        }}
        const dpc_f32_t phi = out.phase.shift;
        const dpc_f32_t ap  = (phi < 0.0f) ? -phi : phi;
        const dpc_f32_t pwr = (48.0f * v_sec * phi * (1.0f - 2.0f * ap)) / (2.0f * 50000.0f * 10.0e-6f);
        v_sec += ts * (pwr / v_sec - v_sec / 10.0f) / 0.005f;
    }}
    printf("PASS {project_name} (APP_DAB_SPS): 48V -> %.2fV (phase=%.4f)\\n", (double)v_sec, (double)out.phase.shift);
    return (v_sec >= 43.0f && v_sec <= 45.0f) ? 0 : 3;
}}
"""
    return None


def render_host_profile_main_c(project_name: str, summary: ConfigSummary, example: ExampleEntry) -> str:
    """Render a standalone runnable PC Host C99 program for a single-topology catalog entry."""
    rich = _host_closed_loop_sim_main(project_name, summary, example)
    if rich is not None:
        return rich
    extra_inc, state_init, step_fn, desc = _core_profile_body(example.embedded_profile)
    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief {project_name} - {desc}（由 DPCK Studio 生成）。
 *  @details 配置哈希：{summary.config_hash[:12]}，数学后端：{summary.trig_backend}。
 */
#include "dpck.h"
{extra_inc}
#include <stdio.h>

{state_init}

{step_fn}

int main(void)
{{
    printf("=== {project_name}: {desc} (DPCK 0x%08X) ===\\n", (unsigned int)dpc_version_get());
    printf("Config SHA256: %s\\n", dpc_config_hash());
    if (dpck_ex_init() != DPC_OK)
    {{
        printf("ERROR: dpck_ex_init failed!\\n");
        return 1;
    }}
    uint32_t  faults = 0u;
    dpc_f32_t out    = 0.0f;
    for (uint32_t k = 0u; k < 200u; ++k)
    {{
        out = dpck_ex_step(0.0f, 0.0f, &faults);
        if (faults != 0u)
        {{
            printf("ERROR: fault tripped at step %u: 0x%08X\\n", (unsigned)k, (unsigned)faults);
            return 2;
        }}
    }}
    printf("PASS {example.id}: 200 steps completed, last_out=%.6f, faults=0\\n", (double)out);
    return 0;
}}
"""


def render_stm32_profile_app_c(project_name: str, summary: ConfigSummary, example: ExampleEntry) -> str:
    """Render a zero-warning STM32 / Cortex-M wrapper tailored to the chosen catalog example."""
    extra_inc, state_init, step_fn, desc = _core_profile_body(example.embedded_profile)
    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_stm32_app.c
 *  @brief {project_name} - {desc}（STM32 / ARM Cortex-M {summary.cortex_m_core or "M4F"}）。
 *  @details
 *    本模板由 DPCK Studio 根据所选示例「{example.id}」自动生成，零 HAL 依赖：
 *      1. 在 main() 外设启动前调用 dpck_stm32_init()；
 *      2. 在 TIM1 / HRTIM / ADC 注入采样中断中调用 dpck_stm32_fast_isr_step()；
 *      3. 请按 [BSP HOOK] 标注将固定示例采样值替换为真实 ADC / 编码器 / PWM 寄存器读写。
 */
#include "dpck_stm32_app.h"
{extra_inc}
static volatile uint32_t  s_dpck_version = 0u;
static volatile uint32_t  s_dpck_faults  = 0u;
static volatile dpc_f32_t s_dpck_last_u  = 0.0f;

{state_init}

{step_fn}

dpc_status_t dpck_stm32_init(void)
{{
    s_dpck_version = dpc_version_get();
    (void)dpc_config_hash();
    if (s_dpck_version == 0u)
    {{
        return DPC_ERR_STATE;
    }}
    return dpck_ex_init();
}}

DPC_RAMFUNC dpc_f32_t dpck_stm32_fast_isr_step(dpc_f32_t ref, dpc_f32_t fbk)
{{
    uint32_t        faults = 0u;
    const dpc_f32_t u      = dpck_ex_step(ref, fbk, &faults);
    s_dpck_faults          = faults;
    s_dpck_last_u          = u;
    return u;
}}
"""


def render_ccs_profile_main_c(project_name: str, summary: ConfigSummary, example: ExampleEntry) -> str:
    """Render a zero-warning, zero-C2000Ware TI F28377S CCS main.c for the chosen example."""
    extra_inc, state_init, step_fn, desc = _core_profile_body(example.embedded_profile)
    cla_include = '#include "dpck_cla_shared.h"\n' if summary.enable_cla else ""
    cla_globals = ""
    if summary.enable_cla:
        cla_globals = (
            '\n#pragma DATA_SECTION(g_cpu_to_cla, "CpuToCla1MsgRAM")\n'
            "volatile dpck_cpu_to_cla_t g_cpu_to_cla;\n\n"
            '#pragma DATA_SECTION(g_cla_to_cpu, "Cla1ToCpuMsgRAM")\n'
            "volatile dpck_cla_to_cpu_t g_cla_to_cpu;\n"
        )
    cla_init_call = "    g_cpu_to_cla.sequence = 1u;\n" if summary.enable_cla else ""

    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief {project_name} - {desc}（TI F28377S CCS 12.x 模板）。
 *  @details 示例 ID：{example.id}，配置哈希：{summary.config_hash[:12]}，数学后端：{summary.trig_backend}。
 *           零 C2000Ware 依赖，导入 CCS 即可编译链接；接入板卡请完善 [BSP HOOK]。
 */
#include "dpck.h"
{cla_include}{extra_inc}
#include <stdint.h>
{cla_globals}
volatile uint32_t  g_dpck_version    = 0u;
volatile uint32_t  g_dpck_ready      = 0u;
volatile uint32_t  g_dpck_faults     = 0u;
volatile dpc_f32_t g_dpck_sample_out = 0.0f;

{state_init}

{step_fn}

/* 上电关闭 TMS320F28377S 默认开启的硬件看门狗，无需外部头文件。 */
static void bsp_disable_watchdog(void)
{{
#ifdef __TMS320C28XX__
    volatile uint16_t *const wdcr = (volatile uint16_t *)0x007029u;
    __eallow();
    *wdcr = 0x0068u;
    __edis();
#endif
}}

int main(void)
{{
    bsp_disable_watchdog();
    g_dpck_version = dpc_version_get();
    (void)dpc_config_hash();
{cla_init_call}
    if (dpck_ex_init() == DPC_OK)
    {{
        uint32_t faults   = 0u;
        g_dpck_sample_out = dpck_ex_step(0.0f, 0.0f, &faults);
        g_dpck_faults     = faults;
        g_dpck_ready      = (faults == 0u) ? 1u : 0u;
    }}

    /* [BSP HOOK] 在此处配置系统时钟、ADC、ePWM 与硬件 TripZone，并在快环 ISR 调用 dpck_ex_step() */
    for (;;)
    {{
    }}
}}
"""


def render_vitis_profile_main_c(project_name: str, summary: ConfigSummary, example: ExampleEntry) -> str:
    """Render a clean Zynq-7000 Vitis standalone main.c for the chosen example."""
    extra_inc, state_init, step_fn, desc = _core_profile_body(example.embedded_profile)
    return f"""/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief {project_name} - {desc}（Zynq-7000 {summary.zynq_core or "CPU0"} Vitis 裸机模板）。
 *  @details 示例 ID：{example.id}，配置哈希：{summary.config_hash[:12]}，数学后端：{summary.trig_backend}。
 */
#include "xil_printf.h"
#include "dpck.h"
{extra_inc}
#include <stdint.h>

{state_init}

{step_fn}

int main(void)
{{
    const uint32_t ver = dpc_version_get();
    xil_printf("\\r\\n=== {project_name}: {example.id} (DPCK 0x%08X) ===\\r\\n", (unsigned int)ver);
    xil_printf("Config SHA256: %s\\r\\n", dpc_config_hash());

    if (dpck_ex_init() == DPC_OK)
    {{
        uint32_t        faults = 0u;
        const dpc_f32_t u      = dpck_ex_step(0.0f, 0.0f, &faults);
        xil_printf("Self-test output: %d mU, faults=0x%08X\\r\\n", (int)(u * 1000.0f), (unsigned int)faults);
    }}
    else
    {{
        xil_printf("ERROR: dpck_ex_init() failed!\\r\\n");
    }}

    /* [BSP HOOK] 在此处初始化 XScuTimer / XScuGic 中断，并在快环 ISR 中调用 dpck_ex_step() */
    for (;;)
    {{
    }}
}}
"""
