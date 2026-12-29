/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief Xilinx Zynq-7000 三相三电平 Vienna 整流器（380Vac -> 720Vdc）准上板完整工程。
 */
#include "dpc_board_bsp.h"
#include <stddef.h>
#include <string.h>

static dpc_vienna_pfc_f32_t s_vienna;
static dpc_adc_cal_f32_t    s_cal_vpos;
static dpc_adc_cal_f32_t    s_cal_vneg;
static dpc_seq_t            s_seq;
static dpc_seq_out_t        s_seq_out;
static dpc_app_lifecycle_t  s_life;
static dpc_ratediv_t        s_div_slow;
static dpc_param_shadow_t   s_shadow;
static dpc_scope_f32_t      s_scope;
static dpc_f32_t            s_vdc_ref = 720.0f;

volatile uint32_t  g_board_ready     = 0u;
volatile uint32_t  g_board_locked    = 0u;
volatile uint32_t  g_board_faults    = 0u;
volatile dpc_f32_t g_board_vdc       = 0.0f;
volatile dpc_f32_t g_board_np_err    = 0.0f;
volatile dpc_f32_t g_board_active_p  = 0.0f;
volatile uint32_t  g_board_isr_ticks = 0u;

static dpc_status_t board_app_init(void)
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
    cfg.current_trip             = 65.0f;
    cfg.v_ref_slew               = 2000.0f;
    cfg.boost_l                  = 1.5e-3f;
    cfg.duty_guard               = 0.02f;
    cfg.lock_tol                 = 0.05f;
    cfg.lock_samples             = 40u;
    cfg.pll                      = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 6000.0f, 314.159265f, 250.0f, 380.0f};
    cfg.vbus_pi                  = (dpc_pi_cfg_f32_t){0.35f, 12.0f, ts, -5.0f, 45.0f};
    cfg.np_pi                    = (dpc_pi_cfg_f32_t){0.008f, 0.2f, ts, -0.25f, 0.25f};
    cfg.id_pi                    = (dpc_pi_cfg_f32_t){12.0f, 1500.0f, ts, -400.0f, 400.0f};
    cfg.iq_pi                    = (dpc_pi_cfg_f32_t){12.0f, 1500.0f, ts, -400.0f, 400.0f};
    const dpc_seq_cfg_t         qcfg   = {2u, 4u, 6u, 4u, 50u, 1u, 0u};
    const dpc_ratediv_cfg_t     rcfg   = {20u, 0u};
    const dpc_scope_cfg_f32_t   scfg   = {0.0f, 128u, 16u, 4u, 4u, 0u, DPC_SCOPE_TRIG_IMMEDIATE, 0u};

    uint32_t        w0 = 0u;
    const dpc_f32_t v0 = 720.0f;
    (void)memcpy(&w0, &v0, sizeof(w0));

    if ((dpc_board_bsp_init() != DPC_OK) ||
        (dpc_vienna_pfc_init_f32(&s_vienna, &cfg) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vpos, 1.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vneg, 1.0f, 0.0f) != DPC_OK) ||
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

void dpck_board_fast_isr(void)
{
    uint32_t word = 0u;
    if (dpc_param_shadow_consume(&s_shadow, &word) != 0u)
    {
        (void)memcpy(&s_vdc_ref, &word, sizeof(s_vdc_ref));
    }

    dpc_board_adc_frame_t raw = {0};
    dpc_board_bsp_read_adc(&raw);

    const dpc_abc_f32_t vg   = {raw.ch[0], raw.ch[1], raw.ch[2]};
    const dpc_abc_f32_t ig   = {raw.ch[3], raw.ch[4], raw.ch[5]};
    const dpc_f32_t     vpos = dpc_adc_cal_run_f32(&s_cal_vpos, raw.ch[6]);
    const dpc_f32_t     vneg = dpc_adc_cal_run_f32(&s_cal_vneg, raw.ch[7]);

    if (dpc_ratediv_step(&s_div_slow) != 0u)
    {
        const dpc_seq_in_t sin = {1u, 1u, 1u, 1u, (uint8_t)(raw.hw_trip != 0u), 0u, 0u, 0u};
        (void)dpc_seq_step(&s_seq, &sin, &s_seq_out);
        const dpc_app_lifecycle_in_t lin = {
            1u, 1u, 1u, (uint8_t)(s_seq_out.pwm_en != 0u), (uint8_t)(raw.hw_trip != 0u), 0u
        };
        (void)dpc_app_lifecycle_step(&s_life, &lin);
        dpc_board_bsp_slow_housekeeping(s_life.state, g_board_faults, vpos + vneg, ig.a);
    }

    const uint32_t                run_ok = (uint32_t)(dpc_app_pwm_permitted(&s_life) && (s_seq_out.pwm_en != 0u));
    const dpc_vienna_pfc_in_f32_t in     = {
        vg, ig, vpos, vneg, s_vdc_ref, 0.0f, raw.sample_valid, raw.grid_ok, (uint32_t)(raw.hw_trip == 0u), run_ok
    };
    dpc_vienna_pfc_out_f32_t out = {0};
    dpc_vienna_pfc_fast_step_f32(&s_vienna, &in, &out);

    dpc_board_pwm_cmd_t pwm = {0};
    pwm.freq_hz             = 20000.0f;
    pwm.duty[0]             = out.mod_abc.a;
    pwm.duty[1]             = out.mod_abc.b;
    pwm.duty[2]             = out.mod_abc.c;
    pwm.phase_shift         = out.m_np;
    pwm.mode_flags          = out.i_polarity_mask;
    pwm.pwm_enable          = out.pwm_enable;
    dpc_board_bsp_write_pwm(&pwm);

    const dpc_f32_t ch[4] = {out.v_dc, out.v_np_err, out.current_dq.d, out.active_p * 1.0e-3f};
    (void)dpc_scope_push_f32(&s_scope, ch);

    g_board_locked   = out.locked;
    g_board_faults   = out.faults;
    g_board_vdc      = out.v_dc;
    g_board_np_err   = out.v_np_err;
    g_board_active_p = out.active_p;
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
    for (uint32_t k = 0u; k < 2500u; ++k)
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
