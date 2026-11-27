/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief Xilinx Zynq-7000 隔离双向双有源桥 DAB EPS（48V <-> 44V）准上板完整工程。
 */
#include "dpc_board_bsp.h"
#include <stddef.h>
#include <string.h>

static dpc_dab_eps_f32_t   s_dab;
static dpc_adc_cal_f32_t   s_cal_vpri;
static dpc_adc_cal_f32_t   s_cal_vsec;
static dpc_seq_t           s_seq;
static dpc_seq_out_t       s_seq_out;
static dpc_app_lifecycle_t s_life;
static dpc_ratediv_t       s_div_slow;
static dpc_param_shadow_t  s_shadow;
static dpc_scope_f32_t     s_scope;
static dpc_f32_t           s_vsec_ref = 44.0f;

volatile uint32_t  g_board_ready     = 0u;
volatile uint32_t  g_board_faults    = 0u;
volatile dpc_f32_t g_board_vsec      = 0.0f;
volatile dpc_f32_t g_board_outer_phi = 0.0f;
volatile dpc_f32_t g_board_inner_phi = 0.0f;
volatile uint32_t  g_board_isr_ticks = 0u;

static dpc_status_t board_app_init(void)
{
    const dpc_f32_t       ts   = 50.0e-6f;
    dpc_dab_sps_cfg_f32_t scfg = {0};
    scfg.ts                    = ts;
    scfg.slew                  = 400.0f;
    scfg.primary_min           = 30.0f;
    scfg.primary_max           = 60.0f;
    scfg.secondary_min         = 10.0f;
    scfg.secondary_trip        = 75.0f;
    scfg.current_trip          = 35.0f;
    scfg.phase_limit           = 0.22f;
    scfg.voltage               = (dpc_pi_cfg_f32_t){0.012f, 3.0f, ts, -0.22f, 0.22f};

    const dpc_dab_eps_cfg_f32_t ecfg  = {scfg, 0.04f};
    const dpc_seq_cfg_t         qcfg  = {2u, 4u, 6u, 4u, 50u, 1u, 0u};
    const dpc_ratediv_cfg_t     rcfg  = {20u, 0u};
    const dpc_scope_cfg_f32_t   scfg2 = {0.0f, 128u, 16u, 4u, 4u, 0u, DPC_SCOPE_TRIG_IMMEDIATE, 0u};

    uint32_t        w0 = 0u;
    const dpc_f32_t v0 = 44.0f;
    (void)memcpy(&w0, &v0, sizeof(w0));

    if ((dpc_board_bsp_init() != DPC_OK) ||
        (dpc_dab_eps_init_f32(&s_dab, &ecfg) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vpri, 1.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vsec, 1.0f, 0.0f) != DPC_OK) ||
        (dpc_seq_init(&s_seq, &qcfg) != DPC_OK) ||
        (dpc_app_lifecycle_init(&s_life) != DPC_OK) ||
        (dpc_ratediv_init(&s_div_slow, &rcfg) != DPC_OK) ||
        (dpc_param_shadow_init(&s_shadow, &w0, 1u) != DPC_OK) ||
        (dpc_scope_init_f32(&s_scope, &scfg2) != DPC_OK))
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
        (void)memcpy(&s_vsec_ref, &word, sizeof(s_vsec_ref));
    }

    dpc_board_adc_frame_t raw = {0};
    dpc_board_bsp_read_adc(&raw);

    const dpc_f32_t vpri = dpc_adc_cal_run_f32(&s_cal_vpri, raw.ch[0]);
    const dpc_f32_t vsec = dpc_adc_cal_run_f32(&s_cal_vsec, raw.ch[1]);
    const dpc_f32_t il   = raw.ch[2];

    if (dpc_ratediv_step(&s_div_slow) != 0u)
    {
        const dpc_seq_in_t sin = {1u, 1u, 1u, 1u, (uint8_t)(raw.hw_trip != 0u), 0u, 0u, 0u};
        (void)dpc_seq_step(&s_seq, &sin, &s_seq_out);
        const dpc_app_lifecycle_in_t lin = {
            1u, 1u, 1u, (uint8_t)(s_seq_out.pwm_en != 0u), (uint8_t)(raw.hw_trip != 0u), 0u
        };
        (void)dpc_app_lifecycle_step(&s_life, &lin);
        dpc_board_bsp_slow_housekeeping(s_life.state, g_board_faults, vsec, il);
    }

    const uint32_t             run_ok = (uint32_t)(dpc_app_pwm_permitted(&s_life) && (s_seq_out.pwm_en != 0u));
    const dpc_dab_sps_in_f32_t in     = {
        vpri, vsec, il, s_vsec_ref, raw.sample_valid, (uint32_t)(raw.hw_trip == 0u), run_ok
    };
    dpc_dab_eps_out_f32_t out = {0};
    dpc_dab_eps_fast_step_f32(&s_dab, &in, &out);

    dpc_board_pwm_cmd_t pwm = {0};
    pwm.freq_hz             = 50000.0f;
    pwm.phase_shift         = out.bridge.outer;
    pwm.inner_phase         = out.bridge.inner;
    pwm.pwm_enable          = out.pwm_enable;
    dpc_board_bsp_write_pwm(&pwm);

    const dpc_f32_t ch[4] = {vpri, vsec, out.bridge.outer, out.bridge.inner};
    (void)dpc_scope_push_f32(&s_scope, ch);

    g_board_faults    = out.faults;
    g_board_vsec      = vsec;
    g_board_outer_phi = out.bridge.outer;
    g_board_inner_phi = out.bridge.inner;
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
