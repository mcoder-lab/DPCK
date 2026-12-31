/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    main.c
 * @brief   F28377S 三相交错可编程 CV/CC 同步 Buck 标杆工程主控循环（1 kHz MOD_FSM + 1800W 恒功率包络 + 零停机诊断邮箱）。
 */
#include "L0/core/dpc_barrier.h"
#include "board_buck_cvcc_hal.h"
#include "dpck.h"
#include <string.h>

#if defined(__TMS320C28XX__)
#pragma DATA_SECTION(g_dpc_diag_mailbox, ".dpc_diag_mailbox")
#pragma DATA_SECTION(g_dpc_diag_scope, ".dpc_diag_mailbox")
#endif
dpc_diag_mailbox_f32_t g_dpc_diag_mailbox;
dpc_scope_f32_t        g_dpc_diag_scope;

/** 在线用户控制指令（可在 CCS Expressions 窗口直接实时读写）。 */
volatile dpc_psu_user_cmd_t g_dpc_psu_cmd;

/** 顶层表驱动状态机转移规则（MOD_FSM，无函数指针）。 */
static const dpc_fsm_rule_t s_psu_fsm_rules[] = {
    {DPC_PSU_SYS_BOOT_CAL, DPC_PSU_EVT_CAL_OK, DPC_PSU_SYS_STANDBY, 1u},
    {DPC_PSU_SYS_STANDBY, DPC_PSU_EVT_START_REQ, DPC_PSU_SYS_RUN, 2u},
    {DPC_PSU_SYS_RUN, DPC_PSU_EVT_STOP_REQ, DPC_PSU_SYS_DISCHARGE, 3u},
    {DPC_PSU_SYS_DISCHARGE, DPC_PSU_EVT_BLEED_DONE, DPC_PSU_SYS_STANDBY, 4u},
    {DPC_PSU_SYS_DISCHARGE, DPC_PSU_EVT_START_REQ, DPC_PSU_SYS_RUN, 2u},
    {DPC_PSU_SYS_FAULT, DPC_PSU_EVT_CLEAR_OK, DPC_PSU_SYS_STANDBY, 5u},
};

typedef struct
{
    dpc_fsm_t          fsm;
    dpc_adc_cal_f32_t  cal_vbus;
    dpc_adc_cal_f32_t  cal_vout;
    dpc_adc_cal_f32_t  cal_iout;
    dpc_adc_cal_f32_t  cal_iph[3];
    dpc_adc_boot_f32_t boot_iout;
    dpc_adc_boot_f32_t boot_iph[3];
    dpc_psu_cla_to_cpu_t telem;
    uint32_t           last_cal_frame_seq;
    uint32_t           last_ms_fast_seq;
    uint32_t           cla_stall_ms;
    uint32_t           param_write_seq;
    uint32_t           clear_req_seq;
    uint32_t           cpu_faults;
    uint32_t           bleed_elapsed_ms;
    uint32_t           bleed_window_ms;
    dpc_f32_t          bleed_window_v0;
    uint32_t           cal_committed;
} dpc_psu_mgr_t;

static dpc_psu_mgr_t s_mgr;

static uint32_t dpc_psu_read_cla_snapshot(dpc_psu_cla_to_cpu_t *dst)
{
    for (uint32_t attempt = 0u; attempt < 4u; ++attempt)
    {
        const uint32_t seq_b = g_dpc_psu_cla_to_cpu.telemetry_seq_begin;
        DPC_MEM_BARRIER();
        *dst = g_dpc_psu_cla_to_cpu;
        DPC_MEM_BARRIER();
        const uint32_t seq_e = g_dpc_psu_cla_to_cpu.telemetry_seq_end;
        if ((seq_b != 0u) && (seq_b == seq_e) && (dst->telemetry_seq_begin == seq_b))
        {
            return 1u;
        }
    }
    return 0u;
}

static void dpc_psu_publish_params(uint32_t run_enable)
{
    const dpc_f32_t v_set = dpc_clamp_f32(g_dpc_psu_cmd.v_set_v, 0.0f, DPC_PSU_RATED_VOUT_MAX_V);
    const dpc_f32_t i_set = dpc_clamp_f32(g_dpc_psu_cmd.i_set_a, 0.0f, DPC_PSU_RATED_IOUT_MAX_A);
    const dpc_f32_t p_lim = dpc_clamp_f32(g_dpc_psu_cmd.p_limit_w, 10.0f, DPC_PSU_RATED_POWER_MAX_W);

    /* 1800 W 恒功率包络折算：V_set > 1 V 时自动限制 I_eff <= P_limit / V_set。 */
    dpc_f32_t i_eff = i_set;
    if (v_set > 1.0f)
    {
        const dpc_f32_t i_cp = p_lim / v_set;
        if (i_cp < i_eff)
        {
            i_eff = i_cp;
        }
    }

    const dpc_f32_t ts             = DPC_PSU_CTRL_TS_SEC;
    const dpc_f32_t startup_step   = ts / DPC_PSU_STARTUP_MIN_SEC;
    const uint32_t  next_seq       = s_mgr.param_write_seq + 1u;
    s_mgr.param_write_seq          = (next_seq == 0u) ? 1u : next_seq;

    g_dpc_psu_cpu_to_cla.write_seq_begin = s_mgr.param_write_seq;
    DPC_MEM_BARRIER();
    g_dpc_psu_cpu_to_cla.run_enable           = (run_enable != 0u) ? 1u : 0u;
    g_dpc_psu_cpu_to_cla.clear_fault_seq      = s_mgr.clear_req_seq;
    g_dpc_psu_cpu_to_cla.mode                 = (g_dpc_psu_cmd.mode == DPC_BUCK_CVCC_MODE_CC)
                                                    ? DPC_BUCK_CVCC_MODE_CC
                                                    : DPC_BUCK_CVCC_MODE_CV;
    g_dpc_psu_cpu_to_cla.v_ref                = v_set;
    g_dpc_psu_cpu_to_cla.i_limit              = i_eff;
    g_dpc_psu_cpu_to_cla.cal_vbus             = s_mgr.cal_vbus;
    g_dpc_psu_cpu_to_cla.cal_vout             = s_mgr.cal_vout;
    g_dpc_psu_cpu_to_cla.cal_iout             = s_mgr.cal_iout;
    g_dpc_psu_cpu_to_cla.cal_iph[0]           = s_mgr.cal_iph[0];
    g_dpc_psu_cpu_to_cla.cal_iph[1]           = s_mgr.cal_iph[1];
    g_dpc_psu_cpu_to_cla.cal_iph[2]           = s_mgr.cal_iph[2];
    g_dpc_psu_cpu_to_cla.v_slew_step          = DPC_PSU_DEFAULT_V_SLEW_VPS * ts;
    g_dpc_psu_cpu_to_cla.i_slew_step          = DPC_PSU_DEFAULT_I_SLEW_APS * ts;
    g_dpc_psu_cpu_to_cla.kp_v                 = DPC_PSU_DEFAULT_KP_V;
    g_dpc_psu_cpu_to_cla.ki_ts_v              = DPC_PSU_DEFAULT_KI_V * ts;
    g_dpc_psu_cpu_to_cla.kp_i                 = DPC_PSU_DEFAULT_KP_I;
    g_dpc_psu_cpu_to_cla.ki_ts_i              = DPC_PSU_DEFAULT_KI_I * ts;
    g_dpc_psu_cpu_to_cla.kp_ph                = DPC_PSU_DEFAULT_KP_PH;
    g_dpc_psu_cpu_to_cla.ki_ts_ph             = DPC_PSU_DEFAULT_KI_PH * ts;
    g_dpc_psu_cpu_to_cla.i_total_max          = DPC_PSU_DEFAULT_IOUTER_MAX_A;
    g_dpc_psu_cpu_to_cla.telem_lpf_alpha      = 0.02f;
    g_dpc_psu_cpu_to_cla.ovp_enable           = (g_dpc_psu_cmd.usr_ovp_en != 0u) ? 1u : 0u;
    g_dpc_psu_cpu_to_cla.ovp_trip             = g_dpc_psu_cmd.usr_ovp_v;
    g_dpc_psu_cpu_to_cla.ovp_samples          = 5u;
    g_dpc_psu_cpu_to_cla.ocp_enable           = (g_dpc_psu_cmd.usr_ocp_en != 0u) ? 1u : 0u;
    g_dpc_psu_cpu_to_cla.ocp_trip             = g_dpc_psu_cmd.usr_ocp_a;
    g_dpc_psu_cpu_to_cla.ocp_samples          = 10u;
    g_dpc_psu_cpu_to_cla.opp_enable           = (g_dpc_psu_cmd.usr_opp_en != 0u) ? 1u : 0u;
    g_dpc_psu_cpu_to_cla.opp_trip             = g_dpc_psu_cmd.usr_opp_w;
    g_dpc_psu_cpu_to_cla.opp_samples          = 25u;
    g_dpc_psu_cpu_to_cla.startup_v_step       = startup_step;
    g_dpc_psu_cpu_to_cla.startup_i_step       = startup_step;
    g_dpc_psu_cpu_to_cla.startup_v_rise_limit = DPC_PSU_DEFAULT_V_SLEW_VPS * ts;
    g_dpc_psu_cpu_to_cla.startup_i_rise_limit = DPC_PSU_DEFAULT_I_SLEW_APS * ts;
    DPC_MEM_BARRIER();
    g_dpc_psu_cpu_to_cla.write_seq_end = s_mgr.param_write_seq;
}

static void dpc_psu_collect_boot_cal_fast(void)
{
    if ((s_mgr.fsm.state != DPC_PSU_SYS_BOOT_CAL) || (s_mgr.cal_committed != 0u))
    {
        return;
    }
    dpc_psu_cla_to_cpu_t frame;
    if ((dpc_psu_read_cla_snapshot(&frame) == 0u) || (frame.telemetry_seq_begin == s_mgr.last_cal_frame_seq) ||
        (frame.sample_valid == 0u))
    {
        return;
    }
    s_mgr.last_cal_frame_seq = frame.telemetry_seq_begin;
    s_mgr.telem              = frame;

    if (s_mgr.boot_iout.count < s_mgr.boot_iout.required)
    {
        (void)dpc_adc_boot_push_f32(&s_mgr.boot_iout, (dpc_f32_t)frame.raw_iout);
        (void)dpc_adc_boot_push_f32(&s_mgr.boot_iph[0], (dpc_f32_t)frame.raw_iph[0]);
        (void)dpc_adc_boot_push_f32(&s_mgr.boot_iph[1], (dpc_f32_t)frame.raw_iph[1]);
        (void)dpc_adc_boot_push_f32(&s_mgr.boot_iph[2], (dpc_f32_t)frame.raw_iph[2]);
    }

    if (s_mgr.boot_iout.count >= s_mgr.boot_iout.required)
    {
        if ((dpc_adc_boot_commit_f32(&s_mgr.boot_iout, &s_mgr.cal_iout, DPC_PSU_CAL_IOUT_GAIN_DEF) != DPC_OK) ||
            (dpc_adc_boot_commit_f32(&s_mgr.boot_iph[0], &s_mgr.cal_iph[0], DPC_PSU_CAL_IPH_GAIN_DEF) != DPC_OK) ||
            (dpc_adc_boot_commit_f32(&s_mgr.boot_iph[1], &s_mgr.cal_iph[1], DPC_PSU_CAL_IPH_GAIN_DEF) != DPC_OK) ||
            (dpc_adc_boot_commit_f32(&s_mgr.boot_iph[2], &s_mgr.cal_iph[2], DPC_PSU_CAL_IPH_GAIN_DEF) != DPC_OK))
        {
            s_mgr.cpu_faults |= DPC_PSU_FAULT_BOOT_OFFSET;
            return;
        }
        const uint32_t iout_ok = (uint32_t)((s_mgr.cal_iout.zero >= DPC_PSU_CAL_IOUT_ZERO_MIN) &&
                                            (s_mgr.cal_iout.zero <= DPC_PSU_CAL_IOUT_ZERO_MAX));
        const uint32_t iph_ok  = (uint32_t)((s_mgr.cal_iph[0].zero >= DPC_PSU_CAL_IPH_ZERO_MIN) &&
                                            (s_mgr.cal_iph[0].zero <= DPC_PSU_CAL_IPH_ZERO_MAX) &&
                                            (s_mgr.cal_iph[1].zero >= DPC_PSU_CAL_IPH_ZERO_MIN) &&
                                            (s_mgr.cal_iph[1].zero <= DPC_PSU_CAL_IPH_ZERO_MAX) &&
                                            (s_mgr.cal_iph[2].zero >= DPC_PSU_CAL_IPH_ZERO_MIN) &&
                                            (s_mgr.cal_iph[2].zero <= DPC_PSU_CAL_IPH_ZERO_MAX));
        if ((iout_ok == 0u) || (iph_ok == 0u))
        {
            s_mgr.cpu_faults |= DPC_PSU_FAULT_BOOT_OFFSET;
            return;
        }
        s_mgr.cal_committed = 1u;
        dpc_psu_publish_params(0u);
    }
}

static dpc_status_t dpc_psu_app_init(void)
{
    (void)memset(&s_mgr, 0, sizeof(s_mgr));
    (void)memset((void *)&g_dpc_psu_cmd, 0, sizeof(g_dpc_psu_cmd));

    g_dpc_psu_cmd.mode       = DPC_BUCK_CVCC_MODE_CV;
    g_dpc_psu_cmd.v_set_v    = DPC_PSU_DEFAULT_V_REF_V;
    g_dpc_psu_cmd.i_set_a    = DPC_PSU_DEFAULT_I_LIMIT_A;
    g_dpc_psu_cmd.p_limit_w  = DPC_PSU_RATED_POWER_MAX_W;
    g_dpc_psu_cmd.usr_ovp_en = 1u;
    g_dpc_psu_cmd.usr_ovp_v  = 54.0f;
    g_dpc_psu_cmd.usr_ocp_en = 1u;
    g_dpc_psu_cmd.usr_ocp_a  = 44.0f;
    g_dpc_psu_cmd.usr_opp_en = 1u;
    g_dpc_psu_cmd.usr_opp_w  = 1880.0f;

    const dpc_fsm_cfg_t fsm_cfg = {
        s_psu_fsm_rules,
        (uint16_t)(sizeof(s_psu_fsm_rules) / sizeof(s_psu_fsm_rules[0])),
        DPC_PSU_SYS_COUNT,
        DPC_PSU_SYS_BOOT_CAL,
        0u,
    };
    const dpc_scope_cfg_f32_t scope_cfg = {
        0.0f, 128u, 32u, 1u, 4u, 0u, DPC_SCOPE_TRIG_IMMEDIATE, 0u,
    };

    if ((dpc_fsm_init(&s_mgr.fsm, &fsm_cfg) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_mgr.cal_vbus, DPC_PSU_CAL_VBUS_GAIN_DEF, DPC_PSU_CAL_VBUS_ZERO_DEF) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_mgr.cal_vout, DPC_PSU_CAL_VOUT_GAIN_DEF, DPC_PSU_CAL_VOUT_ZERO_DEF) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_mgr.cal_iout, DPC_PSU_CAL_IOUT_GAIN_DEF, DPC_PSU_CAL_IOUT_ZERO_NOM) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_mgr.cal_iph[0], DPC_PSU_CAL_IPH_GAIN_DEF, DPC_PSU_CAL_IPH_ZERO_NOM) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_mgr.cal_iph[1], DPC_PSU_CAL_IPH_GAIN_DEF, DPC_PSU_CAL_IPH_ZERO_NOM) != DPC_OK) ||
        (dpc_adc_cal_init_f32(&s_mgr.cal_iph[2], DPC_PSU_CAL_IPH_GAIN_DEF, DPC_PSU_CAL_IPH_ZERO_NOM) != DPC_OK) ||
        (dpc_adc_boot_init_f32(&s_mgr.boot_iout, DPC_PSU_BOOT_CAL_SAMPLES) != DPC_OK) ||
        (dpc_adc_boot_init_f32(&s_mgr.boot_iph[0], DPC_PSU_BOOT_CAL_SAMPLES) != DPC_OK) ||
        (dpc_adc_boot_init_f32(&s_mgr.boot_iph[1], DPC_PSU_BOOT_CAL_SAMPLES) != DPC_OK) ||
        (dpc_adc_boot_init_f32(&s_mgr.boot_iph[2], DPC_PSU_BOOT_CAL_SAMPLES) != DPC_OK) ||
        (dpc_scope_init_f32(&g_dpc_diag_scope, &scope_cfg) != DPC_OK) ||
        (dpc_diag_mailbox_init_f32(&g_dpc_diag_mailbox, 8u) != DPC_OK) || (dpc_psu_hal_init() != DPC_OK))
    {
        return DPC_ERR_PARAM;
    }

    (void)dpc_scope_arm_f32(&g_dpc_diag_scope);
    dpc_psu_publish_params(0u);
    return DPC_OK;
}

static void dpc_psu_step_1ms(void)
{
    dpc_psu_cla_to_cpu_t snap;
    if (dpc_psu_read_cla_snapshot(&snap) != 0u)
    {
        s_mgr.telem = snap;
    }

    /* 监控 CLA1 50 kHz 实时快环心跳是否停滞（连续 3 ms 无新帧立即锁存心跳故障）。 */
    if (s_mgr.telem.cla_task_total_count == s_mgr.last_ms_fast_seq)
    {
        ++s_mgr.cla_stall_ms;
        if (s_mgr.cla_stall_ms >= 3u)
        {
            s_mgr.cpu_faults |= DPC_PSU_FAULT_CLA_HEARTBEAT;
        }
    }
    else
    {
        s_mgr.last_ms_fast_seq = s_mgr.telem.cla_task_total_count;
        s_mgr.cla_stall_ms     = 0u;
    }

    const uint32_t hw_trip       = dpc_psu_hal_hw_trip_latched();
    uint32_t       active_faults = s_mgr.telem.fault_bits | s_mgr.cpu_faults;
    if ((hw_trip != 0u) && (s_mgr.fsm.state == DPC_PSU_SYS_RUN))
    {
        s_mgr.cpu_faults |= DPC_FAULT_HW_TRIP;
        active_faults |= DPC_FAULT_HW_TRIP;
    }

    uint16_t evt = DPC_PSU_EVT_NONE;
    if (active_faults != 0u)
    {
        dpc_psu_hal_force_safe_off();
        dpc_psu_publish_params(0u);
        if (s_mgr.fsm.state != DPC_PSU_SYS_FAULT)
        {
            (void)dpc_fsm_force(&s_mgr.fsm, DPC_PSU_SYS_FAULT);
        }
    }

    switch (s_mgr.fsm.state)
    {
    case DPC_PSU_SYS_BOOT_CAL:
        dpc_psu_hal_set_driver_enable(0u);
        dpc_psu_hal_set_bleeder_duty(0.0f);
        if (s_mgr.cal_committed != 0u)
        {
            evt = DPC_PSU_EVT_CAL_OK;
        }
        break;

    case DPC_PSU_SYS_STANDBY:
        dpc_psu_hal_set_driver_enable(0u);
        dpc_psu_hal_set_bleeder_duty(0.0f);
        dpc_psu_publish_params(0u);
        if ((g_dpc_psu_cmd.run_cmd != 0u) &&
            ((DPC_PSU_ENABLE_POWER_STAGE == 0u) ||
             ((s_mgr.telem.v_bus >= DPC_PSU_ABS_VIN_READY_MIN_V) && (s_mgr.telem.v_bus < DPC_PSU_ABS_VIN_MAX_V))))
        {
            if (DPC_PSU_ENABLE_POWER_STAGE != 0u)
            {
                dpc_psu_hal_clear_hw_trips();
            }
            evt = DPC_PSU_EVT_START_REQ;
        }
        break;

    case DPC_PSU_SYS_RUN:
        dpc_psu_hal_set_bleeder_duty(0.0f);
        if (g_dpc_psu_cmd.run_cmd == 0u)
        {
            dpc_psu_hal_set_driver_enable(0u);
            dpc_psu_publish_params(0u);
            s_mgr.bleed_elapsed_ms = 0u;
            s_mgr.bleed_window_ms  = 0u;
            s_mgr.bleed_window_v0  = s_mgr.telem.v_out;
            evt                    = DPC_PSU_EVT_STOP_REQ;
        }
        else
        {
            dpc_psu_hal_set_driver_enable(1u);
            dpc_psu_publish_params(1u);
        }
        break;

    case DPC_PSU_SYS_DISCHARGE:
        dpc_psu_hal_set_driver_enable(0u);
        dpc_psu_publish_params(0u);
        if (g_dpc_psu_cmd.run_cmd != 0u)
        {
            dpc_psu_hal_set_bleeder_duty(0.0f);
            evt = DPC_PSU_EVT_START_REQ;
            break;
        }
        ++s_mgr.bleed_elapsed_ms;
        ++s_mgr.bleed_window_ms;
        if ((DPC_PSU_ENABLE_ACTIVE_BLEEDER == 0u) || (s_mgr.telem.v_out <= DPC_PSU_BLEED_SAFE_VOUT_V) ||
            (s_mgr.bleed_elapsed_ms >= DPC_PSU_BLEED_MAX_MS))
        {
            dpc_psu_hal_set_bleeder_duty(0.0f);
            evt = DPC_PSU_EVT_BLEED_DONE;
            break;
        }
        /* 外接有源电池防反灌保护：100 ms 窗口内若输出压降不足 0.30 V，判定存在外部有源电压支撑并立即停止泄放。 */
        if (s_mgr.bleed_window_ms >= DPC_PSU_BLEED_STALL_MS)
        {
            if ((s_mgr.bleed_window_v0 - s_mgr.telem.v_out) < DPC_PSU_BLEED_MIN_DROP_V)
            {
                dpc_psu_hal_set_bleeder_duty(0.0f);
                evt = DPC_PSU_EVT_BLEED_DONE;
                break;
            }
            s_mgr.bleed_window_ms = 0u;
            s_mgr.bleed_window_v0 = s_mgr.telem.v_out;
        }
        dpc_psu_hal_set_bleeder_duty(DPC_PSU_BLEEDER_DUTY_ACTIVE);
        break;

    case DPC_PSU_SYS_FAULT:
    default:
        dpc_psu_hal_set_driver_enable(0u);
        dpc_psu_hal_set_bleeder_duty(0.0f);
        if ((g_dpc_psu_cmd.clear_fault != 0u) && (g_dpc_psu_cmd.run_cmd == 0u) && (s_mgr.telem.pwm_active == 0u))
        {
            g_dpc_psu_cmd.clear_fault = 0u;
            s_mgr.cpu_faults          = 0u;
            ++s_mgr.clear_req_seq;
            dpc_psu_hal_clear_hw_trips();
            dpc_psu_publish_params(0u);
        }
        if ((s_mgr.cpu_faults == 0u) && (s_mgr.telem.fault_bits == 0u) &&
            (s_mgr.telem.ack_clear_fault_seq == s_mgr.clear_req_seq) && (dpc_psu_hal_hw_trip_latched() == 0u))
        {
            evt = DPC_PSU_EVT_CLEAR_OK;
        }
        break;
    }

    dpc_fsm_step_out_t fsm_out;
    (void)dpc_fsm_step(&s_mgr.fsm, evt, &fsm_out);

    dpc_diag_mailbox_in_f32_t diag_in;
    diag_in.channels[0]      = s_mgr.telem.v_bus;
    diag_in.channels[1]      = s_mgr.telem.v_out;
    diag_in.channels[2]      = s_mgr.telem.i_out;
    diag_in.channels[3]      = s_mgr.telem.p_out;
    diag_in.channels[4]      = s_mgr.telem.i_ph[0];
    diag_in.channels[5]      = s_mgr.telem.i_ph[1];
    diag_in.channels[6]      = s_mgr.telem.i_ph[2];
    diag_in.channels[7]      = s_mgr.telem.duty[0];
    diag_in.channel_count    = 8u;
    diag_in.sys_state        = (uint32_t)s_mgr.fsm.state;
    diag_in.reg_mode         = s_mgr.telem.reg_state;
    diag_in.pwm_permitted    = s_mgr.telem.pwm_active;
    diag_in.hw_trip_latched  = hw_trip;
    diag_in.fast_seq         = s_mgr.telem.cla_task_total_count;
    diag_in.fast_last_cycles = s_mgr.telem.cla_task_ticks;
    diag_in.fast_wcet_cycles = s_mgr.telem.cla_wcet_ticks;
    diag_in.active_faults    = s_mgr.telem.fault_bits | s_mgr.cpu_faults;
    (void)dpc_diag_mailbox_step_f32(&g_dpc_diag_mailbox, &diag_in, &g_dpc_diag_scope);
}

#if DPC_BOARD_USE_SIM_PLANT
int main(void)
{
    if (dpc_psu_app_init() != DPC_OK)
    {
        return 1;
    }

    /* 预置 54 V 母线与 3.0 V 输出电容预偏置残压，配置 24.0 V / 15.0 A CV/CC 目标。 */
    dpc_psu_sim_set_plant(54.0f, 10000.0f, 3.0f);
    g_dpc_psu_cmd.v_set_v = 24.0f;
    g_dpc_psu_cmd.i_set_a = 15.0f;

    dpc_f32_t min_iph_startup = 0.0f;
    uint32_t  cv_settled_ok   = 0u;
    uint32_t  cc_settled_ok   = 0u;

    /* 运行 160 ms（8000 拍 50 kHz 快环）：零偏自检 -> 预偏置软起 CV 稳压 -> 1.0 Ohm 重载切 CC -> 停机受控泄放。 */
    for (uint32_t ms = 0u; ms < 160u; ++ms)
    {
        if (ms == 35u)
        {
            if (s_mgr.fsm.state != DPC_PSU_SYS_STANDBY)
            {
                return 2;
            }
            dpc_psu_sim_set_plant(54.0f, 12.0f, -1.0f);
            g_dpc_psu_cmd.run_cmd = 1u;
        }
        else if (ms == 80u)
        {
            if ((s_mgr.telem.reg_state == DPC_BUCK_CVCC_STATE_CV) && (s_mgr.telem.v_out >= 23.6f) &&
                (s_mgr.telem.v_out <= 24.4f) &&
                (dpc_abs_f32(s_mgr.telem.i_ph[0] - s_mgr.telem.i_ph[1]) < 0.25f))
            {
                cv_settled_ok = 1u;
            }
            /* 突加 1.0 Ohm 重载（24V/1Ohm=24A > 15A 限流），触发无超调切入 CC 恒流限幅。 */
            dpc_psu_sim_set_plant(54.0f, 1.0f, -1.0f);
        }
        else if (ms == 125u)
        {
            if ((s_mgr.telem.reg_state == DPC_BUCK_CVCC_STATE_CC) && (s_mgr.telem.i_out >= 14.6f) &&
                (s_mgr.telem.i_out <= 15.4f) && (s_mgr.telem.v_out >= 14.5f) && (s_mgr.telem.v_out <= 15.5f))
            {
                cc_settled_ok = 1u;
            }
            /* 断开重负载并下发正常停机指令，验证受控主动泄放将输出残压泄放至 < 2.0 V 安全阈值。 */
            dpc_psu_sim_set_plant(54.0f, 500.0f, -1.0f);
            g_dpc_psu_cmd.run_cmd = 0u;
        }

        for (uint32_t sub = 0u; sub < 50u; ++sub)
        {
            dpc_psu_hal_poll_fast_bg();
            dpc_psu_collect_boot_cal_fast();
            if ((ms >= 35u) && (ms < 60u))
            {
                for (uint32_t k = 0u; k < 3u; ++k)
                {
                    if (g_dpc_psu_cla_to_cpu.i_ph[k] < min_iph_startup)
                    {
                        min_iph_startup = g_dpc_psu_cla_to_cpu.i_ph[k];
                    }
                }
            }
            if (dpc_psu_hal_poll_1ms_tick() != 0u)
            {
                dpc_psu_step_1ms();
            }
        }
    }

    const dpc_diag_mailbox_f32_t mb_copy = g_dpc_diag_mailbox;
    if ((cv_settled_ok == 0u) || (cc_settled_ok == 0u) || (min_iph_startup < -0.5f) ||
        (s_mgr.fsm.state != DPC_PSU_SYS_STANDBY) || (s_mgr.telem.v_out > DPC_PSU_BLEED_SAFE_VOUT_V) ||
        (mb_copy.active_faults != 0u) || (dpc_diag_mailbox_verify_snapshot_f32(&mb_copy) != DPC_OK))
    {
        return 3;
    }
    return 0;
}
#else
int main(void)
{
    if (dpc_psu_app_init() != DPC_OK)
    {
        dpc_psu_hal_force_safe_off();
        for (;;)
        {
        }
    }

    for (;;)
    {
        dpc_psu_hal_poll_fast_bg();
        dpc_psu_collect_boot_cal_fast();
        if (dpc_psu_hal_poll_1ms_tick() != 0u)
        {
            dpc_psu_step_1ms();
        }
    }
}
#endif
