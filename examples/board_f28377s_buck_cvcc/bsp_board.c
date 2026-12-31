/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    bsp_board.c
 * @brief   F28377S 三相交错可编程 CV/CC 同步 Buck 板级支持包（实板绑定工程内 bsp/ 寄存器驱动，主机运行 50 kHz RL+C 模型）。
 */
#include "board_buck_cvcc_hal.h"
#include "dpck.h"
#include <string.h>

#if !DPC_BOARD_USE_SIM_PLANT && defined(__TMS320C28XX__)
#include "bsp/dpc_f2837xs_adc.h"
#include "bsp/dpc_f2837xs_cla.h"
#include "bsp/dpc_f2837xs_cmpss.h"
#include "bsp/dpc_f2837xs_epwm.h"
#include "bsp/dpc_f2837xs_gpio.h"
#include "bsp/dpc_f2837xs_sys.h"
#endif

#if defined(__TMS320C28XX__)
#pragma DATA_SECTION(g_dpc_psu_cpu_to_cla, "CpuToCla1MsgRAM")
#pragma DATA_SECTION(g_dpc_psu_cla_to_cpu, "Cla1ToCpuMsgRAM")
#endif
volatile dpc_psu_cpu_to_cla_t g_dpc_psu_cpu_to_cla;
volatile dpc_psu_cla_to_cpu_t g_dpc_psu_cla_to_cpu;

#if !DPC_BOARD_USE_SIM_PLANT && defined(__TMS320C28XX__)

static const uint32_t s_psu_phase_bases[3] = {
    DPC_F2837XS_EPWM2_BASE,
    DPC_F2837XS_EPWM6_BASE,
    DPC_F2837XS_EPWM7_BASE,
};

static const dpc_f2837xs_cmpss_chan_t s_psu_cmpss_chans[3] = {
    {DPC_F2837XS_CMPSS1_BASE, DPC_PSU_CMPSS1_IOUT_DAC_HI, 0u, UINT32_C(0x01)},
    {DPC_F2837XS_CMPSS2_BASE, DPC_PSU_CMPSS2_VOUT_DAC_HI, 2u, UINT32_C(0x02)},
    {DPC_F2837XS_CMPSS3_BASE, DPC_PSU_CMPSS3_IPH3_DAC_HI, 4u, UINT32_C(0x04)},
};

dpc_status_t dpc_psu_hal_init(void)
{
    /* 1. 时钟切换前先行锁定外部 PWM 驱动缓冲器为低电平关断态，杜绝上电毛刺。 */
    dpc_f2837xs_gpio_init_output_safe(DPC_PSU_PIN_PWM_BUF_OE, 0u, 1u);

    /* 2. 配置 200 MHz PLL、Flash 等待周期、清零 CLA MsgRAM 并冻结 TBCLKSYNC=0。 */
    dpc_f2837xs_sys_init_200mhz(DPC_PSU_XTAL_HZ);

    /* 3. 绑定外部低有效硬件保护引脚至 Input X-BAR TZ1，并初始化片内 CMPSS 数字多数表决硬封波。 */
    dpc_f2837xs_gpio_bind_tz1_input(DPC_PSU_PIN_TZ1_EXT, 0u);
    dpc_f2837xs_cmpss_init_high_channels(s_psu_cmpss_chans, 3u, (uint16_t)DPC_PSU_ENABLE_CMPSS_OST);

    /* 4. 上电 ADCA（16-bit 差分）与 ADCB（12-bit 单端），装载出厂 OTP 修调并配置波谷同步高优先级 SOC 队列。 */
    dpc_f2837xs_adc_powerup_ab(1u, 0u, 2u, 4u);
    const dpc_f2837xs_adc_soc_cfg_t adca_socs[2] = {
        {0u, DPC_PSU_ADCA_CH_VOUT_DIFF, DPC_F2837XS_ADC_TRIG_EPWM2_SOCA, DPC_PSU_ADCA_ACQPS_16B},
        {1u, DPC_PSU_ADCA_CH_IOUT_DIFF, DPC_F2837XS_ADC_TRIG_EPWM2_SOCA, DPC_PSU_ADCA_ACQPS_16B},
    };
    const dpc_f2837xs_adc_soc_cfg_t adcb_socs[4] = {
        {0u, DPC_PSU_ADCB_CH_IPH1, DPC_F2837XS_ADC_TRIG_EPWM2_SOCA, DPC_PSU_ADCB_ACQPS_12B},
        {1u, DPC_PSU_ADCB_CH_IPH2, DPC_F2837XS_ADC_TRIG_EPWM2_SOCA, DPC_PSU_ADCB_ACQPS_12B},
        {2u, DPC_PSU_ADCB_CH_IPH3, DPC_F2837XS_ADC_TRIG_EPWM2_SOCA, DPC_PSU_ADCB_ACQPS_12B},
        {3u, DPC_PSU_ADCB_CH_VBUS, DPC_F2837XS_ADC_TRIG_EPWM2_SOCA, DPC_PSU_ADCB_ACQPS_12B},
    };
    dpc_f2837xs_adc_cfg_socs(DPC_F2837XS_ADCA_BASE, adca_socs, 2u);
    dpc_f2837xs_adc_cfg_socs(DPC_F2837XS_ADCB_BASE, adcb_socs, 4u);
    dpc_f2837xs_adc_enable_continuous_int1(DPC_F2837XS_ADCA_BASE, 1u);

    /* 5. 硬件清零 LS1 数据 RAM、装载 CLA1 固件并绑定 ADCAINT1 硬件直连触发 Task 1。 */
    dpc_f2837xs_cla_init_task1((dpc_f2837xs_cla_task_fn_t)&dpc_psu_cla1_task1, DPC_F2837XS_CLA_TRIG_ADCA1, 0u);

    /* 6. 配置 EPWM1/4 同步主桥与 EPWM2/6/7 0/120/240 度交错功率半桥（初始处于 OST 硬锁低态）。 */
    dpc_f2837xs_epwm_cfg_sync_bridge(DPC_F2837XS_EPWM1_BASE, DPC_PSU_EPWM_TBPRD, 1u);
    dpc_f2837xs_epwm_cfg_sync_bridge(DPC_F2837XS_EPWM4_BASE, DPC_PSU_EPWM_TBPRD, 0u);
    dpc_f2837xs_epwm_route_sync_from_epwm1();

    const dpc_f2837xs_epwm_phase_cfg_t ph1_cfg = {
        DPC_F2837XS_EPWM2_BASE, DPC_PSU_EPWM_TBPRD, 0u, 1u, DPC_PSU_EPWM_DEADTIME_TICKS,
    };
    const dpc_f2837xs_epwm_phase_cfg_t ph2_cfg = {
        DPC_F2837XS_EPWM6_BASE, DPC_PSU_EPWM_TBPRD, DPC_PSU_EPWM_PHASE_120_TICKS, 0u, DPC_PSU_EPWM_DEADTIME_TICKS,
    };
    const dpc_f2837xs_epwm_phase_cfg_t ph3_cfg = {
        DPC_F2837XS_EPWM7_BASE, DPC_PSU_EPWM_TBPRD, DPC_PSU_EPWM_PHASE_120_TICKS, 1u, DPC_PSU_EPWM_DEADTIME_TICKS,
    };
    dpc_f2837xs_epwm_cfg_half_bridge(&ph1_cfg);
    dpc_f2837xs_epwm_cfg_half_bridge(&ph2_cfg);
    dpc_f2837xs_epwm_cfg_half_bridge(&ph3_cfg);
    dpc_f2837xs_epwm_cfg_aux_single(DPC_F2837XS_EPWM3_BASE, DPC_PSU_BLEEDER_TBPRD);

    /* 7. 在 ePWM 已安全锁低后切换 GPIO 外设复用，并同步启动时基、预热 5 周期后开放波谷 SOCA。 */
    dpc_f2837xs_gpio_set_mux(DPC_PSU_PIN_EPWM_PH1_A, 1u);
    dpc_f2837xs_gpio_set_mux(DPC_PSU_PIN_EPWM_PH1_B, 1u);
    dpc_f2837xs_gpio_set_mux(DPC_PSU_PIN_EPWM_BLEED, 1u);
    dpc_f2837xs_gpio_set_mux(DPC_PSU_PIN_EPWM_PH2_A, 1u);
    dpc_f2837xs_gpio_set_mux(DPC_PSU_PIN_EPWM_PH2_B, 1u);
    dpc_f2837xs_gpio_set_mux(DPC_PSU_PIN_EPWM_PH3_A, 1u);
    dpc_f2837xs_gpio_set_mux(DPC_PSU_PIN_EPWM_PH3_B, 1u);

    dpc_f2837xs_epwm_start_timebase_and_soca(s_psu_phase_bases, 3u, 100u);
    (void)dpc_f2837xs_adc_read_soc_overflow(DPC_F2837XS_ADCA_BASE, 1u);
    (void)dpc_f2837xs_adc_read_soc_overflow(DPC_F2837XS_ADCB_BASE, 1u);

    /* 8. 启动 1 kHz 慢环时基、开启 ERTM 无停机实时调试与硬件看门狗。 */
    dpc_f2837xs_sys_start_1ms_tick();
    dpc_f2837xs_enable_realtime_debug();
    dpc_f2837xs_watchdog_enable();
    return DPC_OK;
}

void dpc_psu_hal_poll_fast_bg(void)
{
    /* 实板 50 kHz 快环由 ADCA EOC1 硬件直连触发 CLA1 Task 1 独立并发执行。 */
}

uint32_t dpc_psu_hal_poll_1ms_tick(void)
{
    if (dpc_f2837xs_sys_poll_1ms_tick() != 0u)
    {
        dpc_f2837xs_watchdog_feed();
        return 1u;
    }
    return 0u;
}

void dpc_psu_hal_set_driver_enable(uint32_t enable)
{
    const uint16_t level = ((enable != 0u) && (DPC_PSU_ENABLE_POWER_STAGE != 0u)) ? 1u : 0u;
    dpc_f2837xs_gpio_write_pin(DPC_PSU_PIN_PWM_BUF_OE, level);
}

void dpc_psu_hal_set_bleeder_duty(dpc_f32_t duty)
{
    const dpc_f32_t target = (DPC_PSU_ENABLE_ACTIVE_BLEEDER != 0u) ? duty : 0.0f;
    dpc_f2837xs_epwm_set_aux_duty(DPC_F2837XS_EPWM3_BASE, DPC_PSU_BLEEDER_TBPRD, NULL, target,
                                  DPC_PSU_BLEEDER_DUTY_MAX);
}

uint32_t dpc_psu_hal_hw_trip_latched(void)
{
    const uint32_t epwm_trip  = (uint32_t)dpc_f2837xs_epwm_any_tripped(s_psu_phase_bases, 3u);
    const uint32_t cmpss_trip = dpc_f2837xs_cmpss_get_latched(s_psu_cmpss_chans, 3u);
    return ((epwm_trip != 0u) || (cmpss_trip != 0u)) ? 1u : 0u;
}

void dpc_psu_hal_force_safe_off(void)
{
    dpc_f2837xs_gpio_write_pin(DPC_PSU_PIN_PWM_BUF_OE, 0u);
    dpc_f2837xs_epwm_force_ost_all(s_psu_phase_bases, 3u);
    dpc_f2837xs_epwm_set_aux_duty(DPC_F2837XS_EPWM3_BASE, DPC_PSU_BLEEDER_TBPRD, NULL, 0.0f, DPC_PSU_BLEEDER_DUTY_MAX);
}

void dpc_psu_hal_clear_hw_trips(void)
{
    dpc_f2837xs_cmpss_clear_latched(s_psu_cmpss_chans, 3u);
    dpc_f2837xs_epwm_clear_trip_sources(s_psu_phase_bases, 3u);
}

#else /* ==================== 主机端 50 kHz 三相 RL+C 功率级与 CLA1 等效仿真 ==================== */

typedef struct
{
    dpc_buck_cvcc_f32_t   psu;
    dpc_adc_cal_f32_t     cal_vbus;
    dpc_adc_cal_f32_t     cal_vout;
    dpc_adc_cal_f32_t     cal_iout;
    dpc_adc_cal_f32_t     cal_iph[3];
    dpc_glitch_mavg_f32_t vout_filter;
    dpc_lpf1_f32_t        lpf_vout;
    dpc_lpf1_f32_t        lpf_iout;
    dpc_thresh_f32_t      usr_ovp;
    dpc_thresh_f32_t      usr_ocp;
    dpc_thresh_f32_t      usr_opp;
    dpc_thresh_f32_t      abs_opp;
    uint32_t              ovp_en;
    uint32_t              ocp_en;
    uint32_t              opp_en;
    uint32_t              ext_faults;
    uint32_t              imbalance_cnt;
    uint32_t              applied_seq;
    uint32_t              ack_clear_seq;
    uint32_t              telem_seq;
    uint32_t              task_total_count;
    uint32_t              pwm_state;
    uint32_t              driver_en;
    uint32_t              hw_trip;
    uint32_t              sub_ms_div;
    dpc_f32_t             v_bus;
    dpc_f32_t             v_out;
    dpc_f32_t             i_ph[3];
    dpc_f32_t             duty_applied[3];
    dpc_f32_t             r_load_ohm;
    dpc_f32_t             bleed_duty;
} dpc_psu_sim_ctx_t;

static dpc_psu_sim_ctx_t s_sim;

static uint32_t dpc_sim_quantize_u32(dpc_f32_t code, uint32_t min_code, uint32_t max_code)
{
    if (code <= (dpc_f32_t)min_code)
    {
        return min_code;
    }
    if (code >= (dpc_f32_t)max_code)
    {
        return max_code;
    }
    return (uint32_t)(code + 0.5f);
}

static void dpc_sim_sync_params(void)
{
    const uint32_t seq_b = g_dpc_psu_cpu_to_cla.write_seq_begin;
    const uint32_t seq_e = g_dpc_psu_cpu_to_cla.write_seq_end;
    if ((seq_b == 0u) || (seq_b != seq_e) || (seq_b == s_sim.applied_seq))
    {
        return;
    }
    s_sim.cal_vbus = g_dpc_psu_cpu_to_cla.cal_vbus;
    if ((g_dpc_psu_cpu_to_cla.cal_vout.gain != s_sim.cal_vout.gain) ||
        (g_dpc_psu_cpu_to_cla.cal_vout.zero != s_sim.cal_vout.zero))
    {
        s_sim.vout_filter.primed = 0u;
    }
    s_sim.cal_vout = g_dpc_psu_cpu_to_cla.cal_vout;
    s_sim.cal_iout = g_dpc_psu_cpu_to_cla.cal_iout;
    for (uint32_t k = 0u; k < 3u; ++k)
    {
        s_sim.cal_iph[k]          = g_dpc_psu_cpu_to_cla.cal_iph[k];
        s_sim.psu.inner[k].kp     = g_dpc_psu_cpu_to_cla.kp_ph;
        s_sim.psu.inner[k].ki_ts  = g_dpc_psu_cpu_to_cla.ki_ts_ph;
    }
    s_sim.psu.v_ramp.rise          = g_dpc_psu_cpu_to_cla.v_slew_step;
    s_sim.psu.v_ramp.fall          = g_dpc_psu_cpu_to_cla.v_slew_step;
    s_sim.psu.i_ramp.rise          = g_dpc_psu_cpu_to_cla.i_slew_step;
    s_sim.psu.i_ramp.fall          = g_dpc_psu_cpu_to_cla.i_slew_step;
    s_sim.psu.startup_v_step       = g_dpc_psu_cpu_to_cla.startup_v_step;
    s_sim.psu.startup_i_step       = g_dpc_psu_cpu_to_cla.startup_i_step;
    s_sim.psu.startup_v_rise_limit = g_dpc_psu_cpu_to_cla.startup_v_rise_limit;
    s_sim.psu.startup_i_rise_limit = g_dpc_psu_cpu_to_cla.startup_i_rise_limit;
    s_sim.psu.outer_v.kp           = g_dpc_psu_cpu_to_cla.kp_v;
    s_sim.psu.outer_v.ki_ts        = g_dpc_psu_cpu_to_cla.ki_ts_v;
    s_sim.psu.outer_i.kp           = g_dpc_psu_cpu_to_cla.kp_i;
    s_sim.psu.outer_i.ki_ts        = g_dpc_psu_cpu_to_cla.ki_ts_i;
    s_sim.psu.i_total_max          = g_dpc_psu_cpu_to_cla.i_total_max;
    s_sim.lpf_vout.alpha           = g_dpc_psu_cpu_to_cla.telem_lpf_alpha;
    s_sim.lpf_iout.alpha           = g_dpc_psu_cpu_to_cla.telem_lpf_alpha;

    s_sim.ovp_en          = g_dpc_psu_cpu_to_cla.ovp_enable;
    s_sim.usr_ovp.trip    = g_dpc_psu_cpu_to_cla.ovp_trip;
    s_sim.usr_ovp.release = g_dpc_psu_cpu_to_cla.ovp_trip * 0.95f;
    s_sim.usr_ovp.samples = g_dpc_psu_cpu_to_cla.ovp_samples;

    s_sim.ocp_en          = g_dpc_psu_cpu_to_cla.ocp_enable;
    s_sim.usr_ocp.trip    = g_dpc_psu_cpu_to_cla.ocp_trip;
    s_sim.usr_ocp.release = g_dpc_psu_cpu_to_cla.ocp_trip * 0.95f;
    s_sim.usr_ocp.samples = g_dpc_psu_cpu_to_cla.ocp_samples;

    s_sim.opp_en          = g_dpc_psu_cpu_to_cla.opp_enable;
    s_sim.usr_opp.trip    = g_dpc_psu_cpu_to_cla.opp_trip;
    s_sim.usr_opp.release = g_dpc_psu_cpu_to_cla.opp_trip * 0.95f;
    s_sim.usr_opp.samples = g_dpc_psu_cpu_to_cla.opp_samples;
    s_sim.applied_seq     = seq_b;
}

static void dpc_sim_step_plant_20us(void)
{
    const dpc_f32_t ts    = DPC_PSU_CTRL_TS_SEC;
    const dpc_f32_t l_ph  = 47.0e-6f;
    const dpc_f32_t r_ph  = 0.025f;
    const dpc_f32_t c_out = 680.0e-6f;
    const uint32_t  gated = (uint32_t)((s_sim.pwm_state == 2u) && (s_sim.driver_en != 0u) && (s_sim.hw_trip == 0u));

    dpc_f32_t i_sum = 0.0f;
    for (uint32_t k = 0u; k < 3u; ++k)
    {
        if (gated != 0u)
        {
            const dpc_f32_t v_sw = s_sim.duty_applied[k] * s_sim.v_bus;
            s_sim.i_ph[k] += (ts / l_ph) * (v_sw - s_sim.v_out - r_ph * s_sim.i_ph[k]);
        }
        else if (s_sim.i_ph[k] > 0.0f)
        {
            s_sim.i_ph[k] += (ts / l_ph) * (-s_sim.v_out - 0.7f - r_ph * s_sim.i_ph[k]);
            if (s_sim.i_ph[k] < 0.0f)
            {
                s_sim.i_ph[k] = 0.0f;
            }
        }
        else
        {
            s_sim.i_ph[k] = 0.0f;
        }
        i_sum += s_sim.i_ph[k];
    }

    const dpc_f32_t r_load  = (s_sim.r_load_ohm > 0.05f) ? s_sim.r_load_ohm : 0.05f;
    const dpc_f32_t i_load  = s_sim.v_out / r_load;
    const dpc_f32_t i_bleed = (s_sim.bleed_duty > 0.0f) ? (s_sim.v_out * s_sim.bleed_duty / 1.2f) : 0.0f;
    s_sim.v_out += (ts / c_out) * (i_sum - i_load - i_bleed);
    if (s_sim.v_out < 0.0f)
    {
        s_sim.v_out = 0.0f;
    }
}

dpc_status_t dpc_psu_hal_init(void)
{
    (void)memset(&s_sim, 0, sizeof(s_sim));
    (void)memset((void *)&g_dpc_psu_cpu_to_cla, 0, sizeof(g_dpc_psu_cpu_to_cla));
    (void)memset((void *)&g_dpc_psu_cla_to_cpu, 0, sizeof(g_dpc_psu_cla_to_cpu));

    dpc_buck_cvcc_cfg_f32_t cfg;
    (void)memset(&cfg, 0, sizeof(cfg));
    cfg.phase_count    = 3u;
    cfg.ts             = DPC_PSU_CTRL_TS_SEC;
    cfg.v_slew         = DPC_PSU_DEFAULT_V_SLEW_VPS;
    cfg.i_slew         = DPC_PSU_DEFAULT_I_SLEW_APS;
    cfg.duty_max       = DPC_PSU_PWM_DUTY_MAX;
    cfg.v_in_min       = DPC_PSU_ABS_VIN_MIN_V;
    cfg.v_in_max       = DPC_PSU_ABS_VIN_MAX_V;
    cfg.v_out_trip     = DPC_PSU_ABS_VOUT_TRIP_V;
    cfg.i_out_trip     = DPC_PSU_ABS_IOUT_TRIP_A;
    cfg.i_phase_trip   = DPC_PSU_ABS_IPHASE_TRIP_A;
    cfg.i_reverse_trip = DPC_PSU_ABS_IREVERSE_TRIP_A;
    cfg.outer_v        = (dpc_pi_cfg_f32_t){DPC_PSU_DEFAULT_KP_V, DPC_PSU_DEFAULT_KI_V, DPC_PSU_CTRL_TS_SEC, 0.0f,
                                            DPC_PSU_DEFAULT_IOUTER_MAX_A};
    cfg.outer_i        = (dpc_pi_cfg_f32_t){DPC_PSU_DEFAULT_KP_I, DPC_PSU_DEFAULT_KI_I, DPC_PSU_CTRL_TS_SEC, 0.0f,
                                            DPC_PSU_DEFAULT_IOUTER_MAX_A};
    cfg.inner =
        (dpc_pi_cfg_f32_t){DPC_PSU_DEFAULT_KP_PH, DPC_PSU_DEFAULT_KI_PH, DPC_PSU_CTRL_TS_SEC, 0.0f, DPC_PSU_PWM_DUTY_MAX};

    const dpc_buck_cvcc_priority_f32_t prio = {
        DPC_PSU_CVCC_V_BAND_V,    DPC_PSU_CVCC_I_BAND_A,      DPC_PSU_CVCC_RELEASE_DELTA_A,
        DPC_PSU_CVCC_ENTER_TICKS, DPC_PSU_CVCC_RELEASE_TICKS,
    };
    if ((dpc_buck_cvcc_init_f32(&s_sim.psu, &cfg) != DPC_OK) ||
        (dpc_buck_cvcc_set_priority_f32(&s_sim.psu, &prio) != DPC_OK) ||
        (dpc_buck_cvcc_set_startup_profile_f32(&s_sim.psu, DPC_PSU_CTRL_TS_SEC, DPC_PSU_STARTUP_MIN_SEC,
                                               DPC_PSU_DEFAULT_V_SLEW_VPS, DPC_PSU_STARTUP_MIN_SEC,
                                               DPC_PSU_DEFAULT_I_SLEW_APS) != DPC_OK) ||
        (dpc_glitch_mavg_init_f32(&s_sim.vout_filter, DPC_PSU_VOUT_FILTER_TAPS) != DPC_OK))
    {
        return DPC_ERR_PARAM;
    }

    s_sim.abs_opp.trip    = DPC_PSU_ABS_POUT_TRIP_W;
    s_sim.abs_opp.release = DPC_PSU_RATED_POWER_MAX_W;
    s_sim.abs_opp.samples = 10u;
    s_sim.lpf_vout.alpha  = 0.02f;
    s_sim.lpf_iout.alpha  = 0.02f;
    s_sim.v_bus           = 54.0f;
    s_sim.r_load_ohm      = 10000.0f;
    return DPC_OK;
}

void dpc_psu_hal_poll_fast_bg(void)
{
    dpc_sim_step_plant_20us();
    dpc_sim_sync_params();
    ++s_sim.task_total_count;

    const dpc_f32_t r_load   = (s_sim.r_load_ohm > 0.05f) ? s_sim.r_load_ohm : 0.05f;
    const dpc_f32_t i_load   = (s_sim.pwm_state == 2u) ? (s_sim.v_out / r_load) : 0.0f;
    const uint32_t  raw_vbus = dpc_sim_quantize_u32(s_sim.v_bus / DPC_PSU_CAL_VBUS_GAIN_DEF, 1u, 4094u);
    const uint32_t  raw_vout =
        dpc_sim_quantize_u32(DPC_PSU_CAL_VOUT_ZERO_DEF + s_sim.v_out / DPC_PSU_CAL_VOUT_GAIN_DEF, 1u, 65534u);
    /* 注入真实传感器静态零偏偏差（32782 / 2056 / 2041 / 2051），验证上电 1024 点零偏自校准闭环精度。 */
    const uint32_t raw_iout = dpc_sim_quantize_u32(32782.0f + i_load / DPC_PSU_CAL_IOUT_GAIN_DEF, 1u, 65534u);
    const uint32_t raw_i1   = dpc_sim_quantize_u32(2056.0f + s_sim.i_ph[0] / DPC_PSU_CAL_IPH_GAIN_DEF, 1u, 4094u);
    const uint32_t raw_i2   = dpc_sim_quantize_u32(2041.0f + s_sim.i_ph[1] / DPC_PSU_CAL_IPH_GAIN_DEF, 1u, 4094u);
    const uint32_t raw_i3   = dpc_sim_quantize_u32(2051.0f + s_sim.i_ph[2] / DPC_PSU_CAL_IPH_GAIN_DEF, 1u, 4094u);

    const dpc_f32_t v_bus = dpc_adc_cal_run_f32(&s_sim.cal_vbus, (dpc_f32_t)raw_vbus);
    const dpc_f32_t v_out = dpc_adc_cal_run_f32(&s_sim.cal_vout, (dpc_f32_t)raw_vout);
    const dpc_f32_t i_out = dpc_adc_cal_run_f32(&s_sim.cal_iout, (dpc_f32_t)raw_iout);
    dpc_f32_t       i_ph[3];
    i_ph[0] = dpc_adc_cal_run_f32(&s_sim.cal_iph[0], (dpc_f32_t)raw_i1);
    i_ph[1] = dpc_adc_cal_run_f32(&s_sim.cal_iph[1], (dpc_f32_t)raw_i2);
    i_ph[2] = dpc_adc_cal_run_f32(&s_sim.cal_iph[2], (dpc_f32_t)raw_i3);

    dpc_f32_t vout_fb = v_out;
    if ((s_sim.applied_seq != 0u) && dpc_isfinite_f32(v_out))
    {
        vout_fb = dpc_glitch_mavg_step_inline_f32(&s_sim.vout_filter, v_out);
    }

    const dpc_f32_t p_out     = v_out * i_out;
    const dpc_f32_t v_out_flt = dpc_lpf1_run_f32(&s_sim.lpf_vout, v_out);
    const dpc_f32_t i_out_flt = dpc_lpf1_run_f32(&s_sim.lpf_iout, i_out);
    const uint32_t  run_req =
        ((DPC_PSU_ENABLE_POWER_STAGE != 0u) && (s_sim.applied_seq != 0u)) ? g_dpc_psu_cpu_to_cla.run_enable : 0u;

    if ((run_req == 0u) && (s_sim.psu.armed == 0u) && (g_dpc_psu_cpu_to_cla.clear_fault_seq != s_sim.ack_clear_seq))
    {
        (void)dpc_buck_cvcc_clear_f32(&s_sim.psu);
        s_sim.ext_faults     = 0u;
        s_sim.imbalance_cnt  = 0u;
        s_sim.usr_ovp.count  = 0u;
        s_sim.usr_ovp.active = 0u;
        s_sim.usr_ocp.count  = 0u;
        s_sim.usr_ocp.active = 0u;
        s_sim.usr_opp.count  = 0u;
        s_sim.usr_opp.active = 0u;
        s_sim.abs_opp.count  = 0u;
        s_sim.abs_opp.active = 0u;
        s_sim.ack_clear_seq  = g_dpc_psu_cpu_to_cla.clear_fault_seq;
    }

    if (run_req == 1u)
    {
        if (s_sim.hw_trip != 0u)
        {
            s_sim.ext_faults |= DPC_FAULT_HW_TRIP;
        }
        if (dpc_thresh_run_f32(&s_sim.abs_opp, p_out) != 0u)
        {
            s_sim.ext_faults |= DPC_FAULT_OVERCURRENT;
        }
        const dpc_f32_t i_max = dpc_max_f32(i_ph[0], dpc_max_f32(i_ph[1], i_ph[2]));
        const dpc_f32_t i_min = dpc_min_f32(i_ph[0], dpc_min_f32(i_ph[1], i_ph[2]));
        if ((i_max - i_min) >= DPC_PSU_ABS_IMBALANCE_DIFF_A)
        {
            ++s_sim.imbalance_cnt;
            if (s_sim.imbalance_cnt >= DPC_PSU_ABS_IMBALANCE_TICKS)
            {
                s_sim.ext_faults |= DPC_PSU_FAULT_PHASE_IMBALANCE;
            }
        }
        else
        {
            s_sim.imbalance_cnt = 0u;
        }
        if ((s_sim.ovp_en != 0u) && (dpc_thresh_run_f32(&s_sim.usr_ovp, v_out) != 0u))
        {
            s_sim.ext_faults |= DPC_PSU_FAULT_USR_OVP;
        }
        if ((s_sim.ocp_en != 0u) && (dpc_thresh_run_f32(&s_sim.usr_ocp, i_out) != 0u))
        {
            s_sim.ext_faults |= DPC_PSU_FAULT_USR_OCP;
        }
        if ((s_sim.opp_en != 0u) && (dpc_thresh_run_f32(&s_sim.usr_opp, p_out) != 0u))
        {
            s_sim.ext_faults |= DPC_PSU_FAULT_USR_OPP;
        }
    }

    dpc_buck_cvcc_in_f32_t  ctrl_in;
    dpc_buck_cvcc_out_f32_t ctrl_out;
    ctrl_in.vin          = v_bus;
    ctrl_in.vout         = v_out;
    ctrl_in.iout         = i_out;
    ctrl_in.i_phase[0]   = i_ph[0];
    ctrl_in.i_phase[1]   = i_ph[1];
    ctrl_in.i_phase[2]   = i_ph[2];
    ctrl_in.i_phase[3]   = 0.0f;
    ctrl_in.v_ref        = g_dpc_psu_cpu_to_cla.v_ref;
    ctrl_in.i_limit      = g_dpc_psu_cpu_to_cla.i_limit;
    ctrl_in.mode         = g_dpc_psu_cpu_to_cla.mode;
    ctrl_in.sample_valid = 1u;
    ctrl_in.enable       = run_req;

    dpc_buck_cvcc_fast_step_with_vout_f32(&s_sim.psu, &ctrl_in, vout_fb, &ctrl_out);
    const uint32_t combined_faults = (ctrl_out.faults & DPC_PSU_FAULT_STD_MASK) | s_sim.ext_faults;
    if ((ctrl_out.pwm_enable == 1u) && (combined_faults == 0u))
    {
        s_sim.duty_applied[0] = ctrl_out.duty[0];
        s_sim.duty_applied[1] = ctrl_out.duty[1];
        s_sim.duty_applied[2] = ctrl_out.duty[2];
        s_sim.pwm_state       = (s_sim.pwm_state == 0u) ? 1u : 2u;
    }
    else
    {
        s_sim.duty_applied[0] = 0.0f;
        s_sim.duty_applied[1] = 0.0f;
        s_sim.duty_applied[2] = 0.0f;
        s_sim.pwm_state       = 0u;
    }

    ++s_sim.telem_seq;
    g_dpc_psu_cla_to_cpu.telemetry_seq_begin  = s_sim.telem_seq;
    g_dpc_psu_cla_to_cpu.applied_param_seq    = s_sim.applied_seq;
    g_dpc_psu_cla_to_cpu.ack_clear_fault_seq  = s_sim.ack_clear_seq;
    g_dpc_psu_cla_to_cpu.raw_vbus             = raw_vbus;
    g_dpc_psu_cla_to_cpu.raw_vout             = raw_vout;
    g_dpc_psu_cla_to_cpu.raw_iout             = raw_iout;
    g_dpc_psu_cla_to_cpu.raw_iph[0]           = raw_i1;
    g_dpc_psu_cla_to_cpu.raw_iph[1]           = raw_i2;
    g_dpc_psu_cla_to_cpu.raw_iph[2]           = raw_i3;
    g_dpc_psu_cla_to_cpu.v_bus                = v_bus;
    g_dpc_psu_cla_to_cpu.v_out                = v_out;
    g_dpc_psu_cla_to_cpu.i_out                = i_out;
    g_dpc_psu_cla_to_cpu.i_ph[0]              = i_ph[0];
    g_dpc_psu_cla_to_cpu.i_ph[1]              = i_ph[1];
    g_dpc_psu_cla_to_cpu.i_ph[2]              = i_ph[2];
    g_dpc_psu_cla_to_cpu.v_out_flt            = v_out_flt;
    g_dpc_psu_cla_to_cpu.i_out_flt            = i_out_flt;
    g_dpc_psu_cla_to_cpu.p_out                = p_out;
    g_dpc_psu_cla_to_cpu.duty[0]              = ctrl_out.duty[0];
    g_dpc_psu_cla_to_cpu.duty[1]              = ctrl_out.duty[1];
    g_dpc_psu_cla_to_cpu.duty[2]              = ctrl_out.duty[2];
    g_dpc_psu_cla_to_cpu.v_cmd                = ctrl_out.v_cmd;
    g_dpc_psu_cla_to_cpu.i_total_ref          = ctrl_out.total_current_ref;
    g_dpc_psu_cla_to_cpu.reg_state            = (combined_faults != 0u) ? DPC_BUCK_CVCC_STATE_FAULT : ctrl_out.reg_state;
    g_dpc_psu_cla_to_cpu.pwm_active           = (s_sim.pwm_state == 2u) ? 1u : 0u;
    g_dpc_psu_cla_to_cpu.fault_bits           = combined_faults;
    g_dpc_psu_cla_to_cpu.cla_task_ticks       = 520u;
    g_dpc_psu_cla_to_cpu.cla_wcet_ticks       = 560u;
    g_dpc_psu_cla_to_cpu.cla_task_total_count = s_sim.task_total_count;
    g_dpc_psu_cla_to_cpu.cla_entry_stamp      = s_sim.task_total_count * 4000u;
    g_dpc_psu_cla_to_cpu.cla_period_min       = 4000u;
    g_dpc_psu_cla_to_cpu.cla_period_max       = 4000u;
    g_dpc_psu_cla_to_cpu.cla_gap_count        = 0u;
    g_dpc_psu_cla_to_cpu.cla_short_count      = 0u;
    g_dpc_psu_cla_to_cpu.sample_valid         = 1u;
    g_dpc_psu_cla_to_cpu.main_mode            = ctrl_in.mode;
    g_dpc_psu_cla_to_cpu.limit_reason         = ctrl_out.limit_reason;
    g_dpc_psu_cla_to_cpu.telemetry_seq_end    = s_sim.telem_seq;
}

uint32_t dpc_psu_hal_poll_1ms_tick(void)
{
    ++s_sim.sub_ms_div;
    if (s_sim.sub_ms_div >= 50u)
    {
        s_sim.sub_ms_div = 0u;
        return 1u;
    }
    return 0u;
}

void dpc_psu_hal_set_driver_enable(uint32_t enable)
{
    s_sim.driver_en = ((enable != 0u) && (DPC_PSU_ENABLE_POWER_STAGE != 0u)) ? 1u : 0u;
}

void dpc_psu_hal_set_bleeder_duty(dpc_f32_t duty)
{
    if ((DPC_PSU_ENABLE_ACTIVE_BLEEDER == 0u) || (duty <= 0.001f))
    {
        s_sim.bleed_duty = 0.0f;
        return;
    }
    s_sim.bleed_duty = dpc_clamp_f32(duty, 0.0f, DPC_PSU_BLEEDER_DUTY_MAX);
}

uint32_t dpc_psu_hal_hw_trip_latched(void)
{
    return s_sim.hw_trip;
}

void dpc_psu_hal_force_safe_off(void)
{
    s_sim.driver_en       = 0u;
    s_sim.pwm_state       = 0u;
    s_sim.bleed_duty      = 0.0f;
    s_sim.duty_applied[0] = 0.0f;
    s_sim.duty_applied[1] = 0.0f;
    s_sim.duty_applied[2] = 0.0f;
}

void dpc_psu_hal_clear_hw_trips(void)
{
    s_sim.hw_trip = 0u;
}

#if DPC_BOARD_USE_SIM_PLANT
void dpc_psu_sim_set_plant(dpc_f32_t v_bus_v, dpc_f32_t r_load_ohm, dpc_f32_t prebias_vout_v)
{
    s_sim.v_bus      = v_bus_v;
    s_sim.r_load_ohm = r_load_ohm;
    if (prebias_vout_v >= 0.0f)
    {
        s_sim.v_out = prebias_vout_v;
    }
}
#endif

#endif /* !DPC_BOARD_USE_SIM_PLANT && defined(__TMS320C28XX__) */
