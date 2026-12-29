/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief TI TMS320F28377S 单相图腾柱无桥 PFC（220Vac -> 400Vdc）准上板完整工程。
 */
#include "dpc_board_bsp.h"
#include <stddef.h>
#include <string.h>

static dpc_totem_pfc_f32_t s_pfc;
static dpc_adc_cal_f32_t   s_cal_vac;
static dpc_adc_cal_f32_t   s_cal_vbus;
static dpc_adc_cal_f32_t   s_cal_il;
static dpc_seq_t           s_seq;
static dpc_seq_out_t       s_seq_out;
static dpc_app_lifecycle_t s_life;
static dpc_ratediv_t       s_div_slow;
static dpc_param_shadow_t  s_shadow;
static dpc_scope_f32_t     s_scope;
static dpc_f32_t           s_vbus_ref = 400.0f;

volatile uint32_t  g_board_ready     = 0u;
volatile uint32_t  g_board_faults    = 0u;
volatile uint32_t  g_board_blanking  = 0u;
volatile dpc_f32_t g_board_vbus      = 0.0f;
volatile dpc_f32_t g_board_duty      = 0.0f;
volatile uint32_t  g_board_isr_ticks = 0u;

static dpc_status_t board_app_init(void)
{
    const dpc_f32_t         ts   = 50.0e-6f;
    const dpc_f32_t         w0   = 314.159265f;
    dpc_boost_pfc_cfg_f32_t bcfg = {0};
    bcfg.ts                      = ts;
    bcfg.ac_peak                 = 311.127f;
    bcfg.ac_limit                = 390.0f;
    bcfg.bus_min                 = 250.0f;
    bcfg.bus_trip                = 480.0f;
    bcfg.current_trip            = 35.0f;
    bcfg.duty_max                = 0.95f;
    bcfg.zero_band               = 8.0f;
    bcfg.slew                    = 800.0f;
    bcfg.voltage_div             = 10u;
    bcfg.grid.srf                = (dpc_srf_pll_cfg_f32_t){ts, 90.0f, 2000.0f, w0, 260.0f, 370.0f};
    bcfg.grid.k                  = 1.4142135f;
    bcfg.grid.input_scale        = 1.0f / 311.127f;
    bcfg.voltage                 = (dpc_pi_cfg_f32_t){0.08f, 1.8f, ts * 10.0f, 0.0f, 22.0f};
    bcfg.current                 = (dpc_pi_cfg_f32_t){0.03f, 20.0f, ts, -0.5f, 0.5f};

    const dpc_totem_pfc_cfg_f32_t tcfg   = {bcfg, 12.0f, 4.0f, 4u};
    const dpc_seq_cfg_t           qcfg   = {2u, 4u, 6u, 4u, 50u, 1u, 0u};
    const dpc_ratediv_cfg_t       rcfg   = {20u, 0u};
    const dpc_scope_cfg_f32_t     scfg   = {0.0f, 128u, 16u, 4u, 4u, 0u, DPC_SCOPE_TRIG_IMMEDIATE, 0u};

    uint32_t        w0_ref = 0u;
    const dpc_f32_t v0_ref = 400.0f;
    (void)memcpy(&w0_ref, &v0_ref, sizeof(w0_ref));

    if ((dpc_board_bsp_init() != DPC_OK) ||
        (dpc_totem_pfc_init_f32(&s_pfc, &tcfg) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vac, 1.0f / 4.5f, 2048.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vbus, 520.0f / 4095.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_il, 1.0f / 50.0f, 2048.0f) != DPC_OK) ||
        (dpc_seq_init(&s_seq, &qcfg) != DPC_OK) ||
        (dpc_app_lifecycle_init(&s_life) != DPC_OK) ||
        (dpc_ratediv_init(&s_div_slow, &rcfg) != DPC_OK) ||
        (dpc_param_shadow_init(&s_shadow, &w0_ref, 1u) != DPC_OK) ||
        (dpc_scope_init_f32(&s_scope, &scfg) != DPC_OK))
    {
        return DPC_ERR_RANGE;
    }
    (void)dpc_scope_arm_f32(&s_scope);
    return DPC_OK;
}

DPC_RAMFUNC void dpck_board_fast_isr(void)
{
    uint32_t word = 0u;
    if (dpc_param_shadow_consume(&s_shadow, &word) != 0u)
    {
        (void)memcpy(&s_vbus_ref, &word, sizeof(s_vbus_ref));
    }

    dpc_board_adc_frame_t raw = {0};
    dpc_board_bsp_read_adc(&raw);

    const dpc_f32_t vac  = dpc_adc_cal_run_f32(&s_cal_vac, raw.ch[0]);
    const dpc_f32_t vbus = dpc_adc_cal_run_f32(&s_cal_vbus, raw.ch[1]);
    const dpc_f32_t il   = dpc_adc_cal_run_f32(&s_cal_il, raw.ch[2]);

    if (dpc_ratediv_step(&s_div_slow) != 0u)
    {
        const uint8_t      bus_ok = (uint8_t)((vbus >= 260.0f) && (vbus <= 470.0f));
        const dpc_seq_in_t sin    = {1u, bus_ok, 1u, 1u, (uint8_t)(raw.hw_trip != 0u), 0u, 0u, 0u};
        (void)dpc_seq_step(&s_seq, &sin, &s_seq_out);
        const dpc_app_lifecycle_in_t lin = {
            1u, 1u, 1u, (uint8_t)(s_seq_out.pwm_en != 0u), (uint8_t)(raw.hw_trip != 0u), 0u
        };
        (void)dpc_app_lifecycle_step(&s_life, &lin);
        dpc_board_bsp_slow_housekeeping(s_life.state, g_board_faults, vbus, il);
    }

    const uint32_t               run_ok = (uint32_t)(dpc_app_pwm_permitted(&s_life) && (s_seq_out.pwm_en != 0u));
    const dpc_totem_pfc_in_f32_t in     = {
        vac, vbus, il, s_vbus_ref, raw.sample_valid, raw.grid_ok, (uint32_t)(raw.hw_trip == 0u), run_ok
    };
    dpc_totem_pfc_out_f32_t out = {0};
    dpc_totem_pfc_fast_step_f32(&s_pfc, &in, &out);

    dpc_board_pwm_cmd_t pwm = {0};
    pwm.freq_hz             = 65000.0f;
    pwm.duty[0]             = out.duty;
    pwm.mode_flags          = (out.lf_positive & 1u) | ((out.lf_negative & 1u) << 1u) | ((out.blanking & 1u) << 2u);
    pwm.pwm_enable          = out.hf_enable;
    dpc_board_bsp_write_pwm(&pwm);

    const dpc_f32_t ch[4] = {vac, vbus, il, out.duty};
    (void)dpc_scope_push_f32(&s_scope, ch);

    g_board_faults   = out.faults;
    g_board_blanking = out.blanking;
    g_board_vbus     = vbus;
    g_board_duty     = out.duty;
    ++g_board_isr_ticks;
}

int main(void)
{
    (void)dpc_version_get();
    (void)dpc_config_hash();
    if (board_app_init() != DPC_OK)
    {
        dpc_board_bsp_force_pwm_off();
        return 1;
    }
    g_board_ready = 1u;

#if DPC_BOARD_USE_SIM_PLANT
    for (uint32_t k = 0u; k < 2000u; ++k)
    {
        dpck_board_fast_isr();
    }
    return (g_board_faults == 0u) ? 0 : 1;
#else
    for (;;)
    {
    }
#endif
}
