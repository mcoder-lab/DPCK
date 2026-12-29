/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief TI TMS320F28377S 三相交错并联 Buck（48V -> 12V，均流 + 切相）准上板完整工程。
 */
#include "dpc_board_bsp.h"
#include <stddef.h>
#include <string.h>

static dpc_buck_il_f32_t   s_buck_il;
static dpc_adc_cal_f32_t   s_cal_vin;
static dpc_adc_cal_f32_t   s_cal_vout;
static dpc_adc_cal_f32_t   s_cal_il[3];
static dpc_seq_t           s_seq;
static dpc_seq_out_t       s_seq_out;
static dpc_app_lifecycle_t s_life;
static dpc_ratediv_t       s_div_slow;
static dpc_param_shadow_t  s_shadow;
static dpc_scope_f32_t     s_scope;
static dpc_f32_t           s_vref_active = 12.0f;

volatile uint32_t  g_board_ready         = 0u;
volatile uint32_t  g_board_active_phases = 0u;
volatile uint32_t  g_board_faults        = 0u;
volatile dpc_f32_t g_board_vout          = 0.0f;
volatile dpc_f32_t g_board_duty0         = 0.0f;
volatile uint32_t  g_board_isr_ticks     = 0u;

static dpc_status_t board_app_init(void)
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
    const dpc_seq_cfg_t         qcfg   = {2u, 4u, 6u, 4u, 50u, 1u, 0u};
    const dpc_ratediv_cfg_t     rcfg   = {100u, 0u}; /* 100kHz / 100 = 1kHz */
    const dpc_scope_cfg_f32_t   scfg   = {0.0f, 128u, 16u, 2u, 4u, 0u, DPC_SCOPE_TRIG_IMMEDIATE, 0u};

    uint32_t        w0 = 0u;
    const dpc_f32_t v0 = 12.0f;
    (void)memcpy(&w0, &v0, sizeof(w0));

    if ((dpc_board_bsp_init() != DPC_OK) ||
        (dpc_buck_il_init_f32(&s_buck_il, &cfg) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vin, 80.0f / 4095.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vout, 25.0f / 4095.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_il[0], 1.0f / 100.0f, 2048.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_il[1], 1.0f / 100.0f, 2048.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_il[2], 1.0f / 100.0f, 2048.0f) != DPC_OK) ||
        (dpc_seq_init(&s_seq, &qcfg) != DPC_OK) ||
        (dpc_app_lifecycle_init(&s_life) != DPC_OK) ||
        (dpc_ratediv_init(&s_div_slow, &rcfg) != DPC_OK) ||
        (dpc_param_shadow_init(&s_shadow, &w0, 1u) != DPC_OK) ||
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
        (void)memcpy(&s_vref_active, &word, sizeof(s_vref_active));
    }

    dpc_board_adc_frame_t raw = {0};
    dpc_board_bsp_read_adc(&raw);

    const dpc_f32_t vin  = dpc_adc_cal_run_f32(&s_cal_vin, raw.ch[0]);
    const dpc_f32_t vout = dpc_adc_cal_run_f32(&s_cal_vout, raw.ch[1]);
    const dpc_f32_t il0  = dpc_adc_cal_run_f32(&s_cal_il[0], raw.ch[2]);
    const dpc_f32_t il1  = dpc_adc_cal_run_f32(&s_cal_il[1], raw.ch[3]);
    const dpc_f32_t il2  = dpc_adc_cal_run_f32(&s_cal_il[2], raw.ch[4]);

    if (dpc_ratediv_step(&s_div_slow) != 0u)
    {
        const dpc_seq_in_t sin = {1u, 1u, 1u, 1u, (uint8_t)(raw.hw_trip != 0u), 0u, 0u, 0u};
        (void)dpc_seq_step(&s_seq, &sin, &s_seq_out);
        const dpc_app_lifecycle_in_t lin = {
            1u, 1u, 1u, (uint8_t)(s_seq_out.pwm_en != 0u), (uint8_t)(raw.hw_trip != 0u), 0u
        };
        (void)dpc_app_lifecycle_step(&s_life, &lin);
        dpc_board_bsp_slow_housekeeping(s_life.state, g_board_faults, vout, il0 + il1 + il2);
    }

    const uint32_t             run_ok = (uint32_t)(dpc_app_pwm_permitted(&s_life) && (s_seq_out.pwm_en != 0u));
    const dpc_buck_il_in_f32_t in     = {vin, vout, {il0, il1, il2, 0.0f}, s_vref_active, raw.sample_valid, run_ok};
    dpc_buck_il_out_f32_t      out    = {0};
    dpc_buck_il_fast_step_f32(&s_buck_il, &in, &out);

    dpc_board_pwm_cmd_t pwm = {0};
    pwm.freq_hz             = 100000.0f;
    pwm.duty[0]             = out.duty[0];
    pwm.duty[1]             = out.duty[1];
    pwm.duty[2]             = out.duty[2];
    pwm.mode_flags          = (out.phase_enable[0] & 1u) | ((out.phase_enable[1] & 1u) << 1u) |
                              ((out.phase_enable[2] & 1u) << 2u);
    pwm.pwm_enable          = out.pwm_enable;
    dpc_board_bsp_write_pwm(&pwm);

    const dpc_f32_t ch[4] = {vout, il0, il1, il2};
    (void)dpc_scope_push_f32(&s_scope, ch);

    g_board_active_phases = out.active_phases;
    g_board_faults        = out.faults;
    g_board_vout          = vout;
    g_board_duty0         = out.duty[0];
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
    for (uint32_t k = 0u; k < 4000u; ++k)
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
