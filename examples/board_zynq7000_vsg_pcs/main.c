/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief Xilinx Zynq-7000 构网型三相储能 PCS（VSG + 虚拟阻抗 + 预同步）准上板完整工程。
 */
#include "dpc_board_bsp.h"
#include <stddef.h>
#include <string.h>

static dpc_vsg_pcs_f32_t   s_pcs;
static dpc_adc_cal_f32_t   s_cal_vdc;
static dpc_seq_t           s_seq;
static dpc_seq_out_t       s_seq_out;
static dpc_app_lifecycle_t s_life;
static dpc_ratediv_t       s_div_slow;
static dpc_param_shadow_t  s_shadow;
static dpc_scope_f32_t     s_scope;
static dpc_f32_t           s_p_ref = 3000.0f;

volatile uint32_t  g_board_ready     = 0u;
volatile uint32_t  g_board_faults    = 0u;
volatile dpc_f32_t g_board_freq_hz   = 0.0f;
volatile dpc_f32_t g_board_active_p  = 0.0f;
volatile uint32_t  g_board_isr_ticks = 0u;

static dpc_status_t board_app_init(void)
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
    const dpc_seq_cfg_t         qcfg  = {2u, 4u, 6u, 4u, 50u, 1u, 0u};
    const dpc_ratediv_cfg_t     rcfg  = {10u, 0u};
    const dpc_scope_cfg_f32_t   scfg  = {0.0f, 128u, 16u, 4u, 4u, 0u, DPC_SCOPE_TRIG_IMMEDIATE, 0u};

    uint32_t        w0_p = 0u;
    const dpc_f32_t p0   = 3000.0f;
    (void)memcpy(&w0_p, &p0, sizeof(w0_p));

    if ((dpc_board_bsp_init() != DPC_OK) ||
        (dpc_vsg_pcs_init_f32(&s_pcs, &cfg) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_cal_vdc, 1.0f, 0.0f) != DPC_OK) ||
        (dpc_seq_init(&s_seq, &qcfg) != DPC_OK) ||
        (dpc_app_lifecycle_init(&s_life) != DPC_OK) ||
        (dpc_ratediv_init(&s_div_slow, &rcfg) != DPC_OK) ||
        (dpc_param_shadow_init(&s_shadow, &w0_p, 1u) != DPC_OK) ||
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
        (void)memcpy(&s_p_ref, &word, sizeof(s_p_ref));
    }

    dpc_board_adc_frame_t raw = {0};
    dpc_board_bsp_read_adc(&raw);

    const dpc_abc_f32_t vc  = {raw.ch[0], raw.ch[1], raw.ch[2]};
    const dpc_abc_f32_t io  = {raw.ch[3], raw.ch[4], raw.ch[5]};
    const dpc_f32_t     vdc = dpc_adc_cal_run_f32(&s_cal_vdc, raw.ch[6]);

    if (dpc_ratediv_step(&s_div_slow) != 0u)
    {
        const dpc_seq_in_t sin = {1u, 1u, 1u, 1u, (uint8_t)(raw.hw_trip != 0u), 0u, 0u, 0u};
        (void)dpc_seq_step(&s_seq, &sin, &s_seq_out);
        const dpc_app_lifecycle_in_t lin = {
            1u, 1u, 1u, (uint8_t)(s_seq_out.pwm_en != 0u), (uint8_t)(raw.hw_trip != 0u), 0u
        };
        (void)dpc_app_lifecycle_step(&s_life, &lin);
        dpc_board_bsp_slow_housekeeping(s_life.state, g_board_faults, vdc, io.a);
    }

    const uint32_t             run_ok = (uint32_t)(dpc_app_pwm_permitted(&s_life) && (s_seq_out.pwm_en != 0u));
    const dpc_vsg_pcs_in_f32_t in     = {
        vc, io, vc, vdc, s_p_ref, 0.0f, DPC_VSG_MODE_ISLAND, raw.sample_valid, (uint32_t)(raw.hw_trip == 0u), run_ok
    };
    dpc_vsg_pcs_out_f32_t out = {0};
    dpc_vsg_pcs_fast_step_f32(&s_pcs, &in, &out);

    dpc_board_pwm_cmd_t pwm = {0};
    pwm.freq_hz             = 10000.0f;
    pwm.duty[0]             = out.duty.a;
    pwm.duty[1]             = out.duty.b;
    pwm.duty[2]             = out.duty.c;
    pwm.pwm_enable          = out.pwm_enable;
    dpc_board_bsp_write_pwm(&pwm);

    const dpc_f32_t ch[4] = {vc.a, io.a, out.omega / DPC_TWO_PI_F32, out.p_meas * 1.0e-3f};
    (void)dpc_scope_push_f32(&s_scope, ch);

    g_board_faults   = out.faults;
    g_board_freq_hz  = out.omega / DPC_TWO_PI_F32;
    g_board_active_p = out.p_meas;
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
