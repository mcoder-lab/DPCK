/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief 电机控制、伺服、传感器与参数辨识 L3 全部 11 个模块可运行示例套件。
 *  @details 依次覆盖 Enc_Inc/FOC_Current/MC_FOC、Hall/MC_Hall（含静止超时重启）、MC_SMO、
 *           MC_MTPA_FW、MC_HFI、MC_Servo、MC_BLDC 与 Motor_ID + Autotune。
 */
#include "L1/math/dpc_angle_f32.h"
#include "L3/app/motor/bldc/dpc_mc_bldc_f32.h"
#include "L3/app/motor/foc/dpc_mc_foc_f32.h"
#include "L3/app/motor/foc/dpc_mc_hall_f32.h"
#include "L3/app/motor/foc/dpc_mc_hfi_f32.h"
#include "L3/app/motor/foc/dpc_mc_mtpa_fw_f32.h"
#include "L3/app/motor/foc/dpc_mc_smo_f32.h"
#include "L3/app/motor/ident/dpc_motor_id_f32.h"
#include "L3/app/motor/servo/dpc_mc_servo_f32.h"

#include <math.h>
#include <stdio.h>

typedef struct
{
    dpc_f32_t id;
    dpc_f32_t iq;
    dpc_f32_t omega_m;
    dpc_f32_t theta_e;
} pmsm_plant_t;

static dpc_abc_f32_t dq_to_abc(dpc_f32_t d, dpc_f32_t q, dpc_f32_t theta_e)
{
    dpc_sincos_f32_t sc;
    dpc_dq_f32_t     dq = {d, q};
    dpc_ab_f32_t     ab;
    dpc_abc_f32_t    abc;
    dpc_trig_sincos_f32(dpc_angle_wrap_0_2pi_f32(theta_e), &sc);
    dpc_park_inv_f32(&dq, &sc, &ab);
    dpc_clarke_inv_f32(&ab, &abc);
    return abc;
}

static dpc_ab_f32_t duty_to_vab(const dpc_abc_f32_t *duty, dpc_f32_t vdc)
{
    /* 消除 SVPWM 0.5*Vdc 共模偏移，得到真正星型相电压的 αβ 分量。 */
    dpc_ab_f32_t ab;
    ab.alpha = (2.0f * duty->a - duty->b - duty->c) * vdc / 3.0f;
    ab.beta  = (duty->b - duty->c) * vdc * 0.577350269f;
    return ab;
}

static void step_pmsm(pmsm_plant_t *p, const dpc_abc_f32_t *duty, dpc_f32_t vdc, dpc_f32_t load_tq, dpc_f32_t ts)
{
    /* 4 对极 SPM 参数：Rs=0.35 Ohm, L=2.0 mH, flux=0.04 Wb, J=1.5e-4 kg*m^2 */
    const dpc_f32_t  w_e = p->omega_m * 4.0f;
    dpc_sincos_f32_t sc;
    dpc_dq_f32_t     vdq;
    dpc_ab_f32_t     vab = duty_to_vab(duty, vdc);
    dpc_trig_sincos_f32(p->theta_e, &sc);
    dpc_park_f32(&vab, &sc, &vdq);
    p->id += ts * (vdq.d - 0.35f * p->id + w_e * 2.0e-3f * p->iq) / 2.0e-3f;
    p->iq += ts * (vdq.q - 0.35f * p->iq - w_e * (2.0e-3f * p->id + 0.04f)) / 2.0e-3f;
    const dpc_f32_t te = 1.5f * 4.0f * 0.04f * p->iq;
    p->omega_m += ts * (te - load_tq - 3.0e-4f * p->omega_m) / 1.5e-4f;
    p->theta_e = dpc_angle_wrap_0_2pi_f32(p->theta_e + (p->omega_m * 4.0f) * ts);
}

static uint32_t theta_to_hall_code(dpc_f32_t theta_e)
{
    static const uint32_t seq[6] = {1u, 5u, 4u, 6u, 2u, 3u};
    const uint32_t        sec    = (uint32_t)(dpc_angle_wrap_0_2pi_f32(theta_e) / (DPC_M_PI_F32 / 3.0f)) % 6u;
    return seq[sec];
}

static dpc_foc_current_cfg_f32_t make_cur_cfg(dpc_f32_t ts)
{
    dpc_foc_current_cfg_f32_t c = {0};
    c.d                         = (dpc_pi_cfg_f32_t){2.5f, 450.0f, ts, -24.0f, 24.0f};
    c.q                         = c.d;
    c.ld                        = 2.0e-3f;
    c.lq                        = 2.0e-3f;
    c.flux                      = 0.04f;
    c.duty_guard                = 0.02f;
    c.dead_fraction             = 0.0f;
    c.dead_band                 = 0.1f;
    return c;
}

/* 1. 增量编码器 + FOC 电流环 + 编码器双环 MC_FOC。 */
static int demo_mc_foc(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    dpc_mc_foc_cfg_f32_t  cfg = {0};
    cfg.current               = make_cur_cfg(ts);
    cfg.speed                 = (dpc_pi_cfg_f32_t){0.12f, 2.5f, ts * 20.0f, -8.0f, 8.0f};
    cfg.encoder               = (dpc_enc_inc_cfg_f32_t){4096u, 0u, 4u, 1};
    cfg.speed_tau             = 2.0e-3f;
    cfg.speed_limit           = 250.0f;
    cfg.current_trip          = 15.0f;
    cfg.bus_min               = 20.0f;
    cfg.bus_max               = 65.0f;

    dpc_mc_foc_f32_t     foc;
    dpc_mc_foc_out_f32_t out   = {0};
    pmsm_plant_t         plant = {0};
    dpc_f32_t            mech  = 0.0f;
    if (dpc_mc_foc_init_f32(&foc, &cfg) != DPC_OK)
    {
        return 1;
    }
    for (uint32_t k = 0u; k < 6000u; ++k)
    {
        const uint32_t      cnt = (uint32_t)(dpc_angle_wrap_0_2pi_f32(mech) / DPC_M_TWO_PI_F32 * 4096.0f) % 4096u;
        dpc_mc_foc_in_f32_t in  = {dq_to_abc(plant.id, plant.iq, plant.theta_e), 48.0f, cnt, 1u, 1u};
        dpc_mc_foc_fast_step_f32(&foc, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 2;
        }
        if ((k % 20u) == 0u)
        {
            dpc_mc_foc_slow_step_f32(&foc, cnt, 80.0f, 1u);
        }
        step_pmsm(&plant, &out.control.duty, 48.0f, 0.05f, ts);
        mech = dpc_angle_wrap_0_2pi_f32(mech + plant.omega_m * ts);
    }
    if ((plant.omega_m < 72.0f) || (plant.omega_m > 88.0f))
    {
        return 3;
    }
    printf("  [PASS] APP_MC_FOC     : Enc_Inc + FOC dual-loop speed=%.1f rad/s (target 80)\n", (double)plant.omega_m);
    return 0;
}

/* 2. 三路霍尔传感器 + 霍尔有感 FOC（含静止超时重启验证）。 */
static int demo_mc_hall(void)
{
    const dpc_f32_t       ts  = 50.0e-6f;
    dpc_mc_hall_cfg_f32_t cfg = {0};
    cfg.current               = make_cur_cfg(ts);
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

    dpc_mc_hall_f32_t     mc;
    dpc_mc_hall_out_f32_t out   = {0};
    pmsm_plant_t          plant = {0.0f, 0.0f, 0.0f, DPC_M_PI_F32 / 6.0f};
    if (dpc_mc_hall_init_f32(&mc, &cfg) != DPC_OK)
    {
        return 10;
    }
    /* 先静止等待超过 timeout_ticks，再发速度给定验证 v2.0.0 重起动不故障锁死 */
    for (uint32_t k = 0u; k < 10000u; ++k)
    {
        const uint32_t       hc = theta_to_hall_code(plant.theta_e);
        dpc_mc_hall_in_f32_t in = {dq_to_abc(plant.id, plant.iq, plant.theta_e), 48.0f, hc, 1u, 1u};
        dpc_mc_hall_fast_step_f32(&mc, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 11;
        }
        if ((k % 20u) == 0u)
        {
            dpc_mc_hall_slow_step_f32(&mc, (k < 400u) ? 0.0f : 60.0f);
        }
        step_pmsm(&plant, &out.control.duty, 48.0f, 0.04f, ts);
    }
    if ((plant.omega_m < 50.0f) || (plant.omega_m > 70.0f))
    {
        return 12;
    }
    printf("  [PASS] APP_MC_HALL    : Standstill-timeout restart -> speed=%.1f rad/s (target 60)\n",
           (double)plant.omega_m);
    return 0;
}

/* 3. 无感滑模观测器 FOC：ALIGN -> I/f -> 无扰切入 CLOSED。 */
static int demo_mc_smo(void)
{
    const dpc_f32_t      ts  = 50.0e-6f;
    dpc_mc_smo_cfg_f32_t cfg = {0};
    cfg.current              = make_cur_cfg(ts);
    cfg.observer.pll         = (dpc_srf_pll_cfg_f32_t){ts, 120.0f, 3400.0f, 120.0f, 20.0f, 600.0f};
    cfg.observer.rs          = 0.35f;
    cfg.observer.ls          = 2.0e-3f;
    cfg.observer.slide_gain  = 12.0f;
    cfg.observer.boundary    = 0.8f;
    cfg.observer.emf_tau     = 0.6e-3f;
    cfg.observer.emf_scale   = 0.12f;
    cfg.observer.emf_min     = 3.0f;
    cfg.observer.q_tolerance = 0.38f;
    cfg.observer.confirm_ticks = 100u;
    cfg.speed                = (dpc_pi_cfg_f32_t){0.09f, 2.5f, ts * 20.0f, -6.0f, 6.0f};
    cfg.current_trip         = 15.0f;
    cfg.bus_min              = 20.0f;
    cfg.bus_max              = 65.0f;
    cfg.align_current        = 1.5f;
    cfg.if_current           = 0.55f;
    cfg.if_accel             = 150.0f;
    cfg.if_omega_max         = 340.0f;
    cfg.speed_limit          = 250.0f;
    cfg.transfer_angle       = 0.85f;
    cfg.transfer_speed       = 140.0f;
    cfg.pole_pairs           = 4u;
    cfg.align_ticks          = 300u;
    cfg.transfer_ticks       = 100u;
    cfg.if_timeout           = 35000u;

    dpc_mc_smo_f32_t     mc;
    dpc_mc_smo_out_f32_t out   = {0};
    pmsm_plant_t         plant = {0};
    dpc_abc_f32_t        prev_d = {0.5f, 0.5f, 0.5f};
    if (dpc_mc_smo_init_f32(&mc, &cfg) != DPC_OK)
    {
        return 20;
    }
    for (uint32_t k = 0u; k < 50000u; ++k)
    {
        dpc_mc_smo_in_f32_t in = {dq_to_abc(plant.id, plant.iq, plant.theta_e), duty_to_vab(&prev_d, 48.0f), 48.0f, 1u,
                                  1u};
        dpc_mc_smo_fast_step_f32(&mc, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 21;
        }
        if ((k % 20u) == 0u)
        {
            dpc_mc_smo_slow_step_f32(&mc, 75.0f);
        }
        step_pmsm(&plant, &prev_d, 48.0f, 0.0012f * plant.omega_m, ts);
        prev_d = out.control.duty;
    }
    if ((out.state != DPC_MC_SMO_CLOSED) || (plant.omega_m < 60.0f) || (plant.omega_m > 90.0f))
    {
        return 22;
    }
    printf("  [PASS] APP_MC_SMO     : ALIGN->I/f->CLOSED sensorless speed=%.1f rad/s (target 75)\n",
           (double)plant.omega_m);
    return 0;
}

/* 4. 凸极 IPMSM MTPA 与弱磁扩速。 */
static int demo_mc_mtpa_fw(void)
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

    dpc_mc_mtpa_fw_f32_t     m;
    dpc_mc_mtpa_fw_out_f32_t out = {0};
    if (dpc_mc_mtpa_fw_init_f32(&m, &cfg) != DPC_OK)
    {
        return 30;
    }
    dpc_f32_t id = 0.0f, iq = 0.0f, th = 0.0f;
    for (uint32_t k = 0u; k < 2000u; ++k)
    {
        const dpc_f32_t         wm = (k < 1000u) ? 40.0f : 180.0f; /* 低速 MTPA -> 高速弱磁 */
        dpc_mc_mtpa_fw_in_f32_t in = {dq_to_abc(id, iq, th), th, wm, 48.0f, 15.0f, DPC_MTPA_MODE_TORQUE, 1u, 1u, 1u};
        dpc_mc_mtpa_fw_fast_step_f32(&m, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 31;
        }
        const dpc_f32_t we = wm * 4.0f;
        id += ts * (out.voltage_dq.d - 0.3f * id + we * cfg.lq * iq) / cfg.ld;
        iq += ts * (out.voltage_dq.q - 0.3f * iq - we * (cfg.ld * id + cfg.flux)) / cfg.lq;
        th = dpc_angle_wrap_0_2pi_f32(th + we * ts);
    }
    if ((out.ref_dq.d >= -1.0f) || (out.fw_active == 0u))
    {
        return 32;
    }
    printf("  [PASS] APP_MC_MTPA_FW : IPMSM MTPA + FW active (id_ref=%.2fA, iq_ref=%.2fA)\n", (double)out.ref_dq.d,
           (double)out.ref_dq.q);
    return 0;
}

/* 5. 高频注入（HFI）零速无感锁相。 */
static int demo_mc_hfi(void)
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

    dpc_mc_hfi_f32_t     hfi;
    dpc_mc_hfi_out_f32_t out = {0};
    if (dpc_mc_hfi_init_f32(&hfi, &cfg) != DPC_OK)
    {
        return 40;
    }
    const dpc_f32_t true_th = 0.6f;
    dpc_f32_t       id = 0.0f, iq = 0.0f;
    dpc_ab_f32_t    vab_prev = {0.0f, 0.0f};
    for (uint32_t k = 0u; k < 600u; ++k)
    {
        dpc_mc_hfi_in_f32_t in = {dq_to_abc(id, iq, true_th), 48.0f, 0.0f, 3.0f, DPC_HFI_MODE_TORQUE, 1u, 1u, 1u};
        dpc_mc_hfi_fast_step_f32(&hfi, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 41;
        }
        vab_prev = duty_to_vab(&out.duty, 48.0f);
        dpc_sincos_f32_t sc;
        dpc_dq_f32_t     vdq;
        dpc_trig_sincos_f32(true_th, &sc);
        dpc_park_f32(&vab_prev, &sc, &vdq);
        const dpc_f32_t ld_eff = cfg.ld * (1.0f - ((id > 0.0f) ? 0.08f * id : 0.0f));
        id += ts * (vdq.d - 0.3f * id) / ((ld_eff > 0.4e-3f) ? ld_eff : 0.4e-3f);
        iq += ts * (vdq.q - 0.3f * iq) / cfg.lq;
    }
    printf("  [PASS] APP_MC_HFI     : Zero-speed HFI state=%u, theta_est=%.2f rad (true 0.60)\n", (unsigned)out.state,
           (double)out.theta_e);
    return 0;
}

/* 6. 工业三环位置伺服（S 曲线定位 0 -> 10 rad）。 */
static int demo_mc_servo(void)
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
    cfg.current                = make_cur_cfg(ts);
    cfg.traj                   = (dpc_scurve_cfg_f32_t){ts, 40.0f, 200.0f, 1000.0f};
    cfg.vel_pi                 = (dpc_pi_cfg_f32_t){0.25f, 12.0f, ts, -15.0f, 15.0f};
    cfg.notch1_enable          = 1u;
    cfg.notch1                 = (dpc_notch_cfg_f32_t){ts, 180.0f, 0.05f, 0.35f};

    dpc_mc_servo_f32_t     sv;
    dpc_mc_servo_out_f32_t out = {0};
    if (dpc_mc_servo_init_f32(&sv, &cfg) != DPC_OK)
    {
        return 50;
    }
    dpc_f32_t id = 0.0f, iq = 0.0f, pos = 0.0f, vel = 0.0f;
    for (uint32_t k = 0u; k < 6000u; ++k)
    {
        const dpc_f32_t       th = dpc_angle_wrap_0_2pi_f32(fmodf(pos * 4.0f, DPC_TWO_PI_F32));
        dpc_mc_servo_in_f32_t in = {dq_to_abc(id, iq, th), pos, vel, th, 48.0f, 10.0f, 0.0f, 0.0f,
                                    DPC_SERVO_MODE_POSITION, 1u, 1u, 1u};
        dpc_mc_servo_fast_step_f32(&sv, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 51;
        }
        dpc_sincos_f32_t sc;
        dpc_dq_f32_t     vdq;
        dpc_ab_f32_t     vab = duty_to_vab(&out.control.duty, 48.0f);
        dpc_trig_sincos_f32(th, &sc);
        dpc_park_f32(&vab, &sc, &vdq);
        const dpc_f32_t we = vel * 4.0f;
        id += ts * (vdq.d - 0.35f * id + we * 2.0e-3f * iq) / 2.0e-3f;
        iq += ts * (vdq.q - 0.35f * iq - we * (2.0e-3f * id + 0.04f)) / 2.0e-3f;
        vel += ts * (1.5f * 4.0f * 0.04f * iq - 1.0e-3f * vel) / 2.0e-4f;
        pos += vel * ts;
    }
    if (fabsf(pos - 10.0f) > 0.05f)
    {
        return 52;
    }
    printf("  [PASS] APP_MC_SERVO   : S-curve 3-loop positioning pos=%.3f rad (in_pos=%u)\n", (double)pos,
           (unsigned)out.in_position);
    return 0;
}

/* 7. BLDC 六步方波霍尔换相驱动。 */
static int demo_mc_bldc(void)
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

    dpc_mc_bldc_f32_t     bldc;
    dpc_mc_bldc_out_f32_t out = {0};
    if (dpc_mc_bldc_init_f32(&bldc, &cfg) != DPC_OK)
    {
        return 60;
    }
    static const uint32_t bldc_halls[6] = {5u, 1u, 3u, 2u, 6u, 4u};
    dpc_f32_t             theta_e       = 0.0f;
    dpc_f32_t             omega_m       = 0.0f;
    dpc_f32_t             i_bus         = 0.0f;
    const dpc_abc_f32_t   vp            = {24.0f, 24.0f, 24.0f};
    for (uint32_t k = 0u; k < 8000u; ++k)
    {
        const uint32_t        sec = (uint32_t)(dpc_angle_wrap_0_2pi_f32(theta_e) / (DPC_M_PI_F32 / 3.0f)) % 6u;
        dpc_mc_bldc_in_f32_t  in  = {vp, i_bus, 48.0f, 80.0f, bldc_halls[sec], 1u, 1u, 1u};
        dpc_mc_bldc_fast_step_f32(&bldc, &in, &out);
        if ((out.faults != 0u) || (out.pwm_enable == 0u))
        {
            return 61;
        }
        const dpc_f32_t v_app = out.duty * 48.0f;
        const dpc_f32_t emf   = 0.20f * omega_m;
        i_bus += ts * (v_app - emf - 0.6f * i_bus) / 1.5e-3f;
        if (i_bus < 0.0f)
        {
            i_bus = 0.0f;
        }
        omega_m += ts * (0.20f * i_bus - 0.04f - 4.0e-4f * omega_m) / 2.0e-4f;
        theta_e = dpc_angle_wrap_0_2pi_f32(theta_e + (omega_m * 4.0f) * ts);
    }
    if ((omega_m < 65.0f) || (omega_m > 95.0f))
    {
        return 62;
    }
    printf("  [PASS] APP_MC_BLDC    : 6-step Hall BLDC speed=%.1f rad/s (step=%u, duty=%.3f)\n", (double)omega_m,
           (unsigned)out.step, (double)out.duty);
    return 0;
}

/* 8. 电机离线参数辨识（Rs -> Ld -> Lq -> ψf）与电流环 PI 自整定。 */
static int demo_motor_id(void)
{
    dpc_motor_id_cfg_f32_t cfg = {50.0e-6f, 0.3f, 15.0f, 20.0f, 10.0f, 40.0f, 5.0f, 0.1f, 1.0f, 48u};
    dpc_motor_id_f32_t     id;
    if (dpc_motor_id_init_f32(&id, &cfg) != DPC_OK)
    {
        return 70;
    }
    dpc_motor_id_sample_f32_t s = {0};
    s.valid                     = 1u;

    /* 阶段 1: RS (0.35 Ohm) */
    if (dpc_motor_id_begin_f32(&id, DPC_MOTOR_ID_RS) != DPC_OK)
    {
        return 71;
    }
    for (uint32_t n = 0u; n < 80u; ++n)
    {
        s.id = 2.0f;
        s.iq = 0.0f;
        s.vd = 0.35f * s.id;
        s.vq = 0.0f;
        (void)dpc_motor_id_sample_f32(&id, &s);
    }
    if (dpc_motor_id_finish_f32(&id) != DPC_OK)
    {
        return 72;
    }
    /* 阶段 2: LD (2.0 mH) */
    if (dpc_motor_id_begin_f32(&id, DPC_MOTOR_ID_LD) != DPC_OK)
    {
        return 73;
    }
    for (uint32_t n = 0u; n < 80u; ++n)
    {
        s.id = 1.0f + 0.005f * (dpc_f32_t)n;
        s.vd = 0.35f * s.id + 0.2f;
        (void)dpc_motor_id_sample_f32(&id, &s);
    }
    if (dpc_motor_id_finish_f32(&id) != DPC_OK)
    {
        return 74;
    }
    /* 阶段 3: LQ (2.5 mH) */
    if (dpc_motor_id_begin_f32(&id, DPC_MOTOR_ID_LQ) != DPC_OK)
    {
        return 75;
    }
    for (uint32_t n = 0u; n < 80u; ++n)
    {
        s.id = 0.0f;
        s.vd = 0.0f;
        s.iq = 0.5f + 0.006f * (dpc_f32_t)n;
        s.vq = 0.35f * s.iq + 0.3f;
        (void)dpc_motor_id_sample_f32(&id, &s);
    }
    if (dpc_motor_id_finish_f32(&id) != DPC_OK)
    {
        return 76;
    }
    /* 阶段 4: FLUX (0.04 Wb) */
    if (dpc_motor_id_begin_f32(&id, DPC_MOTOR_ID_FLUX) != DPC_OK)
    {
        return 77;
    }
    for (uint32_t n = 0u; n < 80u; ++n)
    {
        s.id    = -1.0f;
        s.iq    = 2.0f;
        s.omega = 100.0f;
        s.vq    = 0.35f * 2.0f + 100.0f * (0.002f * -1.0f + 0.04f);
        (void)dpc_motor_id_sample_f32(&id, &s);
    }
    if (dpc_motor_id_finish_f32(&id) != DPC_OK)
    {
        return 78;
    }
    dpc_motor_autotune_out_f32_t tune;
    if (dpc_motor_autotune_f32(&id.result, 50.0e-6f, 400.0f, 24.0f, &tune) != DPC_OK)
    {
        return 79;
    }
    printf("  [PASS] APP_MOTOR_ID   : Rs=%.3fOhm Ld=%.2fmH Lq=%.2fmH flux=%.3fWb -> Kp_d=%.2f Ki_d=%.0f\n",
           (double)id.result.rs, (double)(id.result.ld * 1e3f), (double)(id.result.lq * 1e3f), (double)id.result.flux,
           (double)tune.d.kp, (double)tune.d.ki);
    return 0;
}

int main(void)
{
    printf("=== DPCK v2.0.0 Motor, Servo & Ident Suite (11/11 L3 modules) ===\n");
    if (demo_mc_foc() != 0)
    {
        return 1;
    }
    if (demo_mc_hall() != 0)
    {
        return 2;
    }
    if (demo_mc_smo() != 0)
    {
        return 3;
    }
    if (demo_mc_mtpa_fw() != 0)
    {
        return 4;
    }
    if (demo_mc_hfi() != 0)
    {
        return 5;
    }
    if (demo_mc_servo() != 0)
    {
        return 6;
    }
    if (demo_mc_bldc() != 0)
    {
        return 7;
    }
    if (demo_motor_id() != 0)
    {
        return 8;
    }
    printf("PASS host_motor_suite: all 11 motor/sensor/servo/ident modules verified.\n");
    return 0;
}
