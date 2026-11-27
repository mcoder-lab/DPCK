/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief TI TMS320F28377S 全桥 LLC（400V -> 48V）准上板完整工程。
 *  @details
 *    完整串联：ADC 标定（dpc_adc_cal）+ 上电时序（dpc_seq）+ 生命周期（dpc_app_common）
 *             + 分频调度（dpc_ratediv）+ 无锁热调参（dpc_param_shadow）+ 触发录波（dpc_scope）
 *             + 全桥 LLC 混合调制核心（dpc_llc_fb_f32）。
 */
#include "dpc_board_bsp.h"
#include <stddef.h>
#include <string.h>

static dpc_llc_fb_f32_t    s_llc;
static dpc_adc_cal_f32_t   s_cal_vin;
static dpc_adc_cal_f32_t   s_cal_vout;
static dpc_adc_cal_f32_t   s_cal_ires;
static dpc_seq_t           s_seq;
static dpc_seq_out_t       s_seq_out;
static dpc_app_lifecycle_t s_life;
static dpc_ratediv_t       s_div_slow;
static dpc_param_shadow_t  s_shadow;
static dpc_scope_f32_t     s_scope;
static dpc_f32_t           s_vref_active = 48.0f;

/* CCS Expressions / 仿真观测全局变量 */
volatile uint32_t  g_board_ready      = 0u;
volatile uint32_t  g_board_app_state  = 0u;
volatile uint32_t  g_board_llc_mode   = 0u;
volatile uint32_t  g_board_sr_enable  = 0u;
volatile uint32_t  g_board_faults     = 0u;
volatile dpc_f32_t g_board_vout       = 0.0f;
volatile dpc_f32_t g_board_freq_hz    = 0.0f;
volatile dpc_f32_t g_board_phase      = 0.0f;
volatile uint32_t  g_board_isr_ticks  = 0u;

static dpc_status_t board_app_init(void)
{
    const dpc_f32_t      ts  = 50.0e-6f; /* 20 kHz 控制快环 */
    dpc_llc_fb_cfg_f32_t cfg = {0};
    cfg.voltage              = (dpc_pi_cfg_f32_t){0.04f, 60.0f, ts, 0.0f, 1.0f};
    cfg.frequency            = (dpc_pfm_cfg_f32_t){ts, 180000.0f, 75000.0f, 180000.0f, 4.0e6f};
    cfg.burst                = (dpc_burst_cfg_f32_t){0.03f, 0.08f, 4u, 4u};
    cfg.slew                 = 4000.0f;
    cfg.v_in_min             = 320.0f;
    cfg.v_in_max             = 460.0f;
    cfg.v_out_min            = 0.0f;
    cfg.v_out_trip           = 60.0f;
    cfg.current_trip         = 35.0f;
    cfg.inductive_floor      = 70000.0f;
    cfg.psm_split            = 0.25f;
    cfg.psm_min              = 0.10f;
    cfg.ss_phase_slew        = 500.0f;
    cfg.sr_enable_load       = 0.20f;
    cfg.sr_disable_load      = 0.12f;
    cfg.enable_hb_switch     = 1u;
    cfg.hb_enter_psm         = 0.60f;
    cfg.hb_exit_freq         = 95000.0f;
    cfg.hb_debounce_ticks    = 10u;
    const dpc_seq_cfg_t         qcfg   = {2u, 4u, 6u, 4u, 50u, 1u, 0u};
    const dpc_ratediv_cfg_t     rcfg   = {20u, 0u}; /* 20kHz / 20 = 1kHz 慢环 */
    const dpc_scope_cfg_f32_t   scfg   = {24.0f, 128u, 16u, 2u, 4u, 0u, DPC_SCOPE_TRIG_RISING, 0u};

    uint32_t        w0 = 0u;
    const dpc_f32_t v0 = 48.0f;
    (void)memcpy(&w0, &v0, sizeof(w0));

    if ((dpc_board_bsp_init() != DPC_OK) ||
        (dpc_llc_fb_init_f32(&s_llc, &cfg) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vin, 500.0f / 4095.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vout, 80.0f / 4095.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_ires, 1.0f / 40.0f, 2048.0f) != DPC_OK) ||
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

/** @brief 20kHz 快环 ISR（挂接至 F28377S ADCA1_INT）。 */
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
    const dpc_f32_t ires = dpc_adc_cal_run_f32(&s_cal_ires, raw.ch[2]);
    const dpc_f32_t load = raw.ch[3] / 4095.0f;

    if (dpc_ratediv_step(&s_div_slow) != 0u)
    {
        const uint8_t      bus_ok = (uint8_t)((vin >= 330.0f) && (vin <= 450.0f));
        const dpc_seq_in_t sin    = {1u, bus_ok, 1u, 1u, (uint8_t)(raw.hw_trip != 0u), 0u, 0u, 0u};
        (void)dpc_seq_step(&s_seq, &sin, &s_seq_out);

        const dpc_app_lifecycle_in_t lin = {
            1u, 1u, 1u, (uint8_t)(s_seq_out.pwm_en != 0u), (uint8_t)(raw.hw_trip != 0u), 0u
        };
        (void)dpc_app_lifecycle_step(&s_life, &lin);
        dpc_board_bsp_slow_housekeeping(s_life.state, g_board_faults, vout, ires);
    }

    const uint32_t            run_ok = (uint32_t)(dpc_app_pwm_permitted(&s_life) && (s_seq_out.pwm_en != 0u));
    const dpc_llc_fb_in_f32_t in     = {
        vin, vout, ires, s_vref_active, load, raw.sample_valid, (uint32_t)(raw.hw_trip == 0u), run_ok
    };
    dpc_llc_fb_out_f32_t out = {0};
    dpc_llc_fb_fast_step_f32(&s_llc, &in, &out);

    dpc_board_pwm_cmd_t pwm = {0};
    pwm.freq_hz             = out.frequency;
    pwm.duty[0]             = out.duty;
    pwm.duty[1]             = out.duty;
    pwm.phase_shift         = out.phase_shift;
    pwm.mode_flags          = (out.bridge_mode & 1u) | ((out.sr_enable & 1u) << 1u);
    pwm.pwm_enable          = out.pwm_enable;
    dpc_board_bsp_write_pwm(&pwm);

    const dpc_f32_t scope_ch[4] = {vout, out.frequency * 1.0e-3f, out.phase_shift, ires};
    (void)dpc_scope_push_f32(&s_scope, scope_ch);

    g_board_app_state = s_life.state;
    g_board_llc_mode  = out.mode;
    g_board_sr_enable = out.sr_enable;
    g_board_faults    = out.faults;
    g_board_vout      = vout;
    g_board_freq_hz   = out.frequency;
    g_board_phase     = out.phase_shift;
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
    /* 开箱闭环自检：运行 1500 拍（含上电预充时序、高频移相软启、PFM 稳压与 SR 投入） */
    for (uint32_t k = 0u; k < 1500u; ++k)
    {
        dpck_board_fast_isr();
    }
    return (g_board_faults == 0u) ? 0 : 1;
#else
    /* 实板模式：开启全局中断后进入后台通信/热调参循环 */
    for (;;)
    {
    }
#endif
}
