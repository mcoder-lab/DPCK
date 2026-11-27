/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief TI TMS320F28377S 双向 CLLC 谐振变换器（400V <-> 48V）准上板完整工程。
 */
#include "dpc_board_bsp.h"
#include <stddef.h>
#include <string.h>

static dpc_cllc_f32_t      s_cllc;
static dpc_adc_cal_f32_t   s_cal_vpri;
static dpc_adc_cal_f32_t   s_cal_vsec;
static dpc_adc_cal_f32_t   s_cal_ipri;
static dpc_adc_cal_f32_t   s_cal_isec;
static dpc_seq_t           s_seq;
static dpc_seq_out_t       s_seq_out;
static dpc_app_lifecycle_t s_life;
static dpc_ratediv_t       s_div_slow;
static dpc_param_shadow_t  s_shadow;
static dpc_scope_f32_t     s_scope;
static dpc_f32_t           s_vref_active = 48.0f;

volatile uint32_t  g_board_ready     = 0u;
volatile uint32_t  g_board_dir_cmd   = DPC_CLLC_DIR_FORWARD;
volatile uint32_t  g_board_state     = 0u;
volatile uint32_t  g_board_faults    = 0u;
volatile dpc_f32_t g_board_vpri      = 0.0f;
volatile dpc_f32_t g_board_vsec      = 0.0f;
volatile dpc_f32_t g_board_freq_hz   = 0.0f;
volatile uint32_t  g_board_isr_ticks = 0u;

static dpc_status_t board_app_init(void)
{
    const dpc_f32_t    ts    = 50.0e-6f;
    dpc_cllc_cfg_f32_t cfg   = {0};
    cfg.voltage              = (dpc_pi_cfg_f32_t){0.03f, 50.0f, ts, 0.0f, 1.0f};
    cfg.frequency            = (dpc_pfm_cfg_f32_t){ts, 180000.0f, 75000.0f, 180000.0f, 4.0e6f};
    cfg.slew                 = 6000.0f;
    cfg.v_pri_min            = 250.0f;
    cfg.v_pri_trip           = 460.0f;
    cfg.v_sec_min            = 30.0f;
    cfg.v_sec_trip           = 62.0f;
    cfg.i_pri_trip           = 30.0f;
    cfg.i_sec_trip           = 120.0f;
    cfg.inductive_floor      = 70000.0f;
    cfg.psm_split            = 0.20f;
    cfg.psm_min              = 0.10f;
    cfg.sr_enable_load       = 0.25f;
    cfg.sr_disable_load      = 0.15f;
    cfg.reversal_dwell_ticks = 12u;
    const dpc_seq_cfg_t         qcfg = {2u, 4u, 6u, 4u, 50u, 1u, 0u};
    const dpc_ratediv_cfg_t     rcfg = {20u, 0u};
    const dpc_scope_cfg_f32_t   scfg = {0.0f, 128u, 16u, 2u, 4u, 0u, DPC_SCOPE_TRIG_IMMEDIATE, 0u};

    uint32_t        w0 = 0u;
    const dpc_f32_t v0 = 48.0f;
    (void)memcpy(&w0, &v0, sizeof(w0));

    if ((dpc_board_bsp_init() != DPC_OK) ||
        (dpc_cllc_init_f32(&s_cllc, &cfg) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vpri, 500.0f / 4095.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vsec, 80.0f / 4095.0f, 0.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_ipri, 1.0f / 40.0f, 2048.0f) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_isec, 1.0f / 10.0f, 2048.0f) != DPC_OK) ||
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

    const dpc_f32_t vpri = dpc_adc_cal_run_f32(&s_cal_vpri, raw.ch[0]);
    const dpc_f32_t vsec = dpc_adc_cal_run_f32(&s_cal_vsec, raw.ch[1]);
    const dpc_f32_t ipri = dpc_adc_cal_run_f32(&s_cal_ipri, raw.ch[2]);
    const dpc_f32_t isec = dpc_adc_cal_run_f32(&s_cal_isec, raw.ch[3]);

    if (dpc_ratediv_step(&s_div_slow) != 0u)
    {
        const dpc_seq_in_t sin = {1u, 1u, 1u, 1u, (uint8_t)(raw.hw_trip != 0u), 0u, 0u, 0u};
        (void)dpc_seq_step(&s_seq, &sin, &s_seq_out);
        const dpc_app_lifecycle_in_t lin = {
            1u, 1u, 1u, (uint8_t)(s_seq_out.pwm_en != 0u), (uint8_t)(raw.hw_trip != 0u), 0u
        };
        (void)dpc_app_lifecycle_step(&s_life, &lin);
        dpc_board_bsp_slow_housekeeping(s_life.state, g_board_faults, vsec, isec);
    }

    const uint32_t          run_ok = (uint32_t)(dpc_app_pwm_permitted(&s_life) && (s_seq_out.pwm_en != 0u));
    const dpc_cllc_in_f32_t in     = {
        vpri, vsec, ipri, isec, s_vref_active, 0.50f, g_board_dir_cmd,
        raw.sample_valid, (uint32_t)(raw.hw_trip == 0u), run_ok
    };
    dpc_cllc_out_f32_t out = {0};
    dpc_cllc_fast_step_f32(&s_cllc, &in, &out);

    dpc_board_pwm_cmd_t pwm = {0};
    pwm.freq_hz             = out.frequency;
    pwm.duty[0]             = out.duty;
    pwm.phase_shift         = out.phase_shift;
    pwm.mode_flags          = (out.pri_pwm_en & 1u) | ((out.sec_pwm_en & 1u) << 1u) |
                              ((out.pri_sr_enable & 1u) << 2u) | ((out.sec_sr_enable & 1u) << 3u);
    pwm.pwm_enable          = out.pwm_enable;
    dpc_board_bsp_write_pwm(&pwm);

    const dpc_f32_t ch[4] = {vpri, vsec, out.frequency * 1.0e-3f, (dpc_f32_t)out.state};
    (void)dpc_scope_push_f32(&s_scope, ch);

    g_board_state   = out.state;
    g_board_faults  = out.faults;
    g_board_vpri    = vpri;
    g_board_vsec    = vsec;
    g_board_freq_hz = out.frequency;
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
    /* 1. 正向充电 400V -> 48V */
    for (uint32_t k = 0u; k < 1000u; ++k)
    {
        dpck_board_fast_isr();
    }
    /* 2. 在线翻转功率方向（反向放电 48V -> 400V），验证 12 拍消磁死区与无冲击换向 */
    g_board_dir_cmd = DPC_CLLC_DIR_REVERSE;
    uint32_t        w_rev = 0u;
    const dpc_f32_t v_rev = 400.0f;
    (void)memcpy(&w_rev, &v_rev, sizeof(w_rev));
    (void)dpc_param_shadow_publish(&s_shadow, &w_rev);
    for (uint32_t k = 0u; k < 1000u; ++k)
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
