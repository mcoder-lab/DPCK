/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_motor_ext.c
 *  @brief L3 高端电机与工业伺服（IPMSM MTPA+弱磁 / 三环伺服 / HFI 全速无感 / BLDC 六步）闭环仿真与故障测试。
 */
#include "dpck.h"
#include "dpc_test_fp.h"
#include "unity.h"
#include <math.h>
#include <stddef.h>

void setUp(void)
{
}

void tearDown(void)
{
}

/* 辅助：从 SVPWM 占空比与母线电压恢复施加在电机绕组上的 αβ 相电压。 */
static dpc_ab_f32_t duty_to_vab(const dpc_abc_f32_t *duty, dpc_f32_t vdc)
{
    const dpc_f32_t va_leg = duty->a * vdc;
    const dpc_f32_t vb_leg = duty->b * vdc;
    const dpc_f32_t vc_leg = duty->c * vdc;
    const dpc_f32_t v_cm   = (va_leg + vb_leg + vc_leg) * (1.0f / 3.0f);
    dpc_abc_f32_t   v_abc  = {va_leg - v_cm, vb_leg - v_cm, vc_leg - v_cm};
    dpc_ab_f32_t    v_ab;
    dpc_clarke_f32(&v_abc, &v_ab);
    return v_ab;
}

static dpc_abc_f32_t idq_to_iabc(dpc_f32_t id, dpc_f32_t iq, dpc_f32_t theta_e)
{
    dpc_sincos_f32_t sc;
    dpc_dq_f32_t     dq = {id, iq};
    dpc_ab_f32_t     ab;
    dpc_abc_f32_t    abc;
    dpc_trig_sincos_f32(dpc_angle_wrap_0_2pi_f32(theta_e), &sc);
    dpc_park_inv_f32(&dq, &sc, &ab);
    dpc_clarke_inv_f32(&ab, &abc);
    return abc;
}

/* ========================== 1. APP_MC_MTPA_FW 测试 ========================== */

static dpc_mc_mtpa_fw_cfg_f32_t make_mtpa_cfg(void)
{
    dpc_mc_mtpa_fw_cfg_f32_t cfg = {0};
    cfg.ts                       = 5.0e-5f;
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
    cfg.dead_fraction            = 0.0f;
    cfg.dead_band                = 0.1f;

    cfg.id_pi.kp      = 2.4f;
    cfg.id_pi.ki      = 600.0f;
    cfg.id_pi.ts      = cfg.ts;
    cfg.id_pi.out_min = -40.0f;
    cfg.id_pi.out_max = 40.0f;

    cfg.iq_pi.kp      = 6.0f;
    cfg.iq_pi.ki      = 600.0f;
    cfg.iq_pi.ts      = cfg.ts;
    cfg.iq_pi.out_min = -40.0f;
    cfg.iq_pi.out_max = 40.0f;

    cfg.fw_pi.kp      = 0.15f;
    cfg.fw_pi.ki      = 120.0f;
    cfg.fw_pi.ts      = cfg.ts;
    cfg.fw_pi.out_min = -22.0f;
    cfg.fw_pi.out_max = 0.0f;

    cfg.speed_pi.kp      = 0.35f;
    cfg.speed_pi.ki      = 8.0f;
    cfg.speed_pi.ts      = 5.0e-4f;
    cfg.speed_pi.out_min = -25.0f;
    cfg.speed_pi.out_max = 25.0f;

    cfg.overmod.max_mi       = 0.96f;
    cfg.overmod.enable_mode2 = 1u;
    return cfg;
}

static void test_mc_mtpa_fw_reluctance_torque_and_field_weakening(void)
{
    dpc_mc_mtpa_fw_f32_t     m;
    dpc_mc_mtpa_fw_cfg_f32_t cfg = make_mtpa_cfg();
    dpc_mc_mtpa_fw_out_f32_t out;

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_mtpa_fw_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_mtpa_fw_init_f32(&m, NULL));
    cfg.lq = 0.5e-3f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mc_mtpa_fw_init_f32(&m, &cfg));
    cfg = make_mtpa_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_mtpa_fw_init_f32(&m, &cfg));

    /* 1) 低速转矩模式：验证凸极 IPMSM 解析 MTPA 分配与磁阻增矩（id < 0 且 Te > id=0 转矩） */
    const dpc_f32_t rs   = 0.2f;
    const dpc_f32_t vdc  = 48.0f;
    dpc_f32_t       id   = 0.0f;
    dpc_f32_t       iq   = 0.0f;
    dpc_f32_t       th_e = 0.2f;
    dpc_f32_t       w_m  = 25.0f;

    for (int k = 0; k < 400; ++k)
    {
        dpc_mc_mtpa_fw_in_f32_t in = {
            idq_to_iabc(id, iq, th_e), th_e, w_m, vdc, 18.0f, DPC_MTPA_MODE_TORQUE, 1u, 1u, 1u
        };
        dpc_mc_mtpa_fw_fast_step_f32(&m, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        const dpc_f32_t w_e = w_m * (dpc_f32_t)cfg.pole_pairs;
        dpc_sincos_f32_t sc;
        dpc_dq_f32_t     vdq;
        dpc_ab_f32_t     vab = duty_to_vab(&out.duty, vdc);
        dpc_trig_sincos_f32(dpc_angle_wrap_0_2pi_f32(th_e), &sc);
        dpc_park_f32(&vab, &sc, &vdq);
        id += ((vdq.d - rs * id + w_e * cfg.lq * iq) / cfg.ld) * cfg.ts;
        iq += ((vdq.q - rs * iq - w_e * (cfg.ld * id + cfg.flux)) / cfg.lq) * cfg.ts;
        th_e = dpc_angle_wrap_0_2pi_f32(th_e + w_e * cfg.ts);
    }
    const dpc_f32_t te_spmsm_18a = 1.5f * (dpc_f32_t)cfg.pole_pairs * cfg.flux * 18.0f;
    TEST_ASSERT_LESS_THAN_FLOAT(-4.0f, out.id_mtpa);
    TEST_ASSERT_FLOAT_WITHIN(0.2f, 18.0f, sqrtf(out.ref_dq.d * out.ref_dq.d + out.ref_dq.q * out.ref_dq.q));
    TEST_ASSERT_GREATER_THAN_FLOAT(te_spmsm_18a * 1.05f, out.torque_est);
    TEST_ASSERT_EQUAL_UINT32(0u, out.fw_active);

    /* 2) 高速弱磁扩速：基速约 80 rad/s，指令 135 rad/s（~1.7x 基速），验证弱磁自动介入并稳速 */
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_mtpa_fw_init_f32(&m, &cfg));
    const dpc_f32_t inertia = 4.0e-4f;
    const dpc_f32_t damping = 1.0e-3f;
    id                      = 0.0f;
    iq                      = 0.0f;
    th_e                    = 0.0f;
    w_m                     = 40.0f;
    for (int k = 0; k < 5000; ++k)
    {
        if ((k % 10) == 0)
        {
            dpc_mc_mtpa_fw_slow_step_f32(&m, 135.0f);
        }
        dpc_mc_mtpa_fw_in_f32_t in = {idq_to_iabc(id, iq, th_e), th_e, w_m, vdc, 0.0f, DPC_MTPA_MODE_SPEED, 1u, 1u, 1u};
        dpc_mc_mtpa_fw_fast_step_f32(&m, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        const dpc_f32_t w_e = w_m * (dpc_f32_t)cfg.pole_pairs;
        dpc_sincos_f32_t sc;
        dpc_dq_f32_t     vdq;
        dpc_ab_f32_t     vab = duty_to_vab(&out.duty, vdc);
        dpc_trig_sincos_f32(dpc_angle_wrap_0_2pi_f32(th_e), &sc);
        dpc_park_f32(&vab, &sc, &vdq);
        id += ((vdq.d - rs * id + w_e * cfg.lq * iq) / cfg.ld) * cfg.ts;
        iq += ((vdq.q - rs * iq - w_e * (cfg.ld * id + cfg.flux)) / cfg.lq) * cfg.ts;
        const dpc_f32_t te = 1.5f * (dpc_f32_t)cfg.pole_pairs * (cfg.flux * iq + (cfg.ld - cfg.lq) * id * iq);
        w_m += ((te - damping * w_m - 0.15f) / inertia) * cfg.ts;
        th_e = dpc_angle_wrap_0_2pi_f32(th_e + w_e * cfg.ts);
    }
    TEST_ASSERT_EQUAL_UINT32(1u, out.fw_active);
    TEST_ASSERT_LESS_THAN_FLOAT(-5.0f, out.id_fw);
    TEST_ASSERT_FLOAT_WITHIN(5.0f, 135.0f, w_m);

    /* 3) 过流故障锁存与恢复 + 空指针防护 */
    dpc_abc_f32_t           i_oc  = {45.0f, -22.5f, -22.5f};
    dpc_mc_mtpa_fw_in_f32_t oc_in = {i_oc, 0.0f, 10.0f, vdc, 0.0f, DPC_MTPA_MODE_TORQUE, 1u, 1u, 1u};
    dpc_mc_mtpa_fw_fast_step_f32(&m, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, out.faults);
    TEST_ASSERT_EQUAL_UINT32(0u, out.pwm_enable);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_mc_mtpa_fw_clear_f32(&m));
    oc_in.enable = 0u;
    dpc_mc_mtpa_fw_fast_step_f32(&m, &oc_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_mtpa_fw_clear_f32(&m));
    dpc_mc_mtpa_fw_fast_step_f32(NULL, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_mc_mtpa_fw_fast_step_f32(&m, NULL, &out);
    TEST_ASSERT_NOT_EQUAL(0u, out.faults & DPC_FAULT_INPUT);
    dpc_mc_mtpa_fw_fast_step_f32(&m, &oc_in, NULL);
}

/* ========================== 2. APP_MC_SERVO 工业三环伺服测试 ========================== */

static dpc_mc_servo_cfg_f32_t make_servo_cfg(void)
{
    dpc_mc_servo_cfg_f32_t cfg = {0};
    cfg.ts                     = 1.0e-4f;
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

    cfg.current.d.kp          = 3.0f;
    cfg.current.d.ki          = 800.0f;
    cfg.current.d.ts          = cfg.ts;
    cfg.current.d.out_min     = -35.0f;
    cfg.current.d.out_max     = 35.0f;
    cfg.current.q             = cfg.current.d;
    cfg.current.ld            = 1.5e-3f;
    cfg.current.lq            = 1.5e-3f;
    cfg.current.flux          = 0.06f;
    cfg.current.duty_guard    = 0.02f;
    cfg.current.dead_fraction = 0.0f;
    cfg.current.dead_band     = 0.1f;

    cfg.traj.ts       = cfg.ts;
    cfg.traj.v_max    = 40.0f;
    cfg.traj.a_max    = 200.0f;
    cfg.traj.jerk_max = 1000.0f;

    cfg.vel_pi.kp      = 0.25f;
    cfg.vel_pi.ki      = 12.0f;
    cfg.vel_pi.ts      = cfg.ts;
    cfg.vel_pi.out_min = -15.0f;
    cfg.vel_pi.out_max = 15.0f;

    cfg.notch1_enable       = 1u;
    cfg.notch1.ts           = cfg.ts;
    cfg.notch1.f_center     = 180.0f;
    cfg.notch1.zero_damping = 0.05f;
    cfg.notch1.pole_damping = 0.35f;
    cfg.notch2_enable       = 0u;
    return cfg;
}

static void test_mc_servo_position_scurve_notch_modes_and_faults(void)
{
    dpc_mc_servo_f32_t     sv;
    dpc_mc_servo_cfg_f32_t cfg = make_servo_cfg();
    dpc_mc_servo_out_f32_t out;

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_servo_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_servo_init_f32(&sv, NULL));
    cfg.vel_trip = 50.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mc_servo_init_f32(&sv, &cfg));
    cfg = make_servo_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_servo_init_f32(&sv, &cfg));

    /* 1) S 曲线位置定位（0 -> 10 rad），验证高精度到位且无超调故障 */
    const dpc_f32_t rs      = 0.5f;
    const dpc_f32_t vdc     = 48.0f;
    const dpc_f32_t inertia = 2.0e-4f;
    const dpc_f32_t damping = 1.0e-3f;
    dpc_f32_t       id      = 0.0f;
    dpc_f32_t       iq      = 0.0f;
    dpc_f32_t       pos_m   = 0.0f;
    dpc_f32_t       vel_m   = 0.0f;

    for (int k = 0; k < 6000; ++k)
    {
        const dpc_f32_t       th_e = dpc_angle_wrap_0_2pi_f32(fmodf(pos_m * (dpc_f32_t)cfg.pole_pairs, DPC_TWO_PI_F32));
        dpc_mc_servo_in_f32_t in   = {idq_to_iabc(id, iq, th_e), pos_m, vel_m, th_e, vdc, 10.0f, 0.0f, 0.0f,
                                    DPC_SERVO_MODE_POSITION, 1u, 1u, 1u};
        dpc_mc_servo_fast_step_f32(&sv, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        const dpc_f32_t  w_e = vel_m * (dpc_f32_t)cfg.pole_pairs;
        dpc_sincos_f32_t sc;
        dpc_dq_f32_t     vdq;
        dpc_ab_f32_t     vab = duty_to_vab(&out.control.duty, vdc);
        dpc_trig_sincos_f32(th_e, &sc);
        dpc_park_f32(&vab, &sc, &vdq);
        id += ((vdq.d - rs * id + w_e * cfg.current.lq * iq) / cfg.current.ld) * cfg.ts;
        iq += ((vdq.q - rs * iq - w_e * (cfg.current.ld * id + cfg.current.flux)) / cfg.current.lq) * cfg.ts;
        const dpc_f32_t te = 1.5f * (dpc_f32_t)cfg.pole_pairs * cfg.current.flux * iq;
        vel_m += ((te - damping * vel_m) / inertia) * cfg.ts;
        pos_m += vel_m * cfg.ts;
    }
    TEST_ASSERT_FLOAT_WITHIN(0.02f, 10.0f, pos_m);
    TEST_ASSERT_EQUAL_UINT32(1u, out.in_position);

    /* 2) 无扰切换至速度模式（35 rad/s）再切换至转矩模式（iq=4 A） */
    for (int k = 0; k < 2000; ++k)
    {
        const dpc_f32_t       th_e = dpc_angle_wrap_0_2pi_f32(fmodf(pos_m * (dpc_f32_t)cfg.pole_pairs, DPC_TWO_PI_F32));
        dpc_mc_servo_in_f32_t in   = {idq_to_iabc(id, iq, th_e), pos_m, vel_m, th_e, vdc, 10.0f, 35.0f, 0.0f,
                                    DPC_SERVO_MODE_VELOCITY, 1u, 1u, 1u};
        dpc_mc_servo_fast_step_f32(&sv, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        const dpc_f32_t  w_e = vel_m * (dpc_f32_t)cfg.pole_pairs;
        dpc_sincos_f32_t sc;
        dpc_dq_f32_t     vdq;
        dpc_ab_f32_t     vab = duty_to_vab(&out.control.duty, vdc);
        dpc_trig_sincos_f32(th_e, &sc);
        dpc_park_f32(&vab, &sc, &vdq);
        id += ((vdq.d - rs * id + w_e * cfg.current.lq * iq) / cfg.current.ld) * cfg.ts;
        iq += ((vdq.q - rs * iq - w_e * (cfg.current.ld * id + cfg.current.flux)) / cfg.current.lq) * cfg.ts;
        const dpc_f32_t te = 1.5f * (dpc_f32_t)cfg.pole_pairs * cfg.current.flux * iq;
        vel_m += ((te - damping * vel_m) / inertia) * cfg.ts;
        pos_m += vel_m * cfg.ts;
    }
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 35.0f, vel_m);

    dpc_mc_servo_in_f32_t trq_in = {idq_to_iabc(0.0f, 4.0f, 0.0f), pos_m, 35.0f, 0.0f, vdc, 0.0f, 0.0f, 4.0f,
                                    DPC_SERVO_MODE_TORQUE, 1u, 1u, 1u};
    for (int k = 0; k < 200; ++k)
    {
        dpc_mc_servo_fast_step_f32(&sv, &trq_in, &out);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.2f, 4.0f, out.iq_ref);

    /* 3) 跟随误差超限保护与清除（先切回位置模式建立基线，再注入 10 rad 编码器跳变） */
    dpc_mc_servo_in_f32_t ferr_in = {idq_to_iabc(0.0f, 0.0f, 0.0f), pos_m, 0.0f, 0.0f, vdc, pos_m, 0.0f, 0.0f,
                                     DPC_SERVO_MODE_POSITION, 1u, 1u, 1u};
    dpc_mc_servo_fast_step_f32(&sv, &ferr_in, &out);
    ferr_in.pos_fb = pos_m - 10.0f;
    dpc_mc_servo_fast_step_f32(&sv, &ferr_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_ENCODER, out.faults);
    ferr_in.enable = 0u;
    dpc_mc_servo_fast_step_f32(&sv, &ferr_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_servo_clear_f32(&sv));
    dpc_mc_servo_fast_step_f32(NULL, &ferr_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_mc_servo_fast_step_f32(&sv, NULL, &out);
    TEST_ASSERT_NOT_EQUAL(0u, out.faults & DPC_FAULT_INPUT);
    dpc_mc_servo_fast_step_f32(&sv, &ferr_in, NULL);
}

/* ========================== 3. APP_MC_HFI 高频注入全速域无感测试 ========================== */

static dpc_mc_hfi_cfg_f32_t make_hfi_cfg(void)
{
    dpc_mc_hfi_cfg_f32_t cfg = {0};
    cfg.ts                   = 5.0e-5f;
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
    cfg.dead_fraction        = 0.0f;
    cfg.dead_band            = 0.1f;

    cfg.id_pi.kp      = 1.5f;
    cfg.id_pi.ki      = 300.0f;
    cfg.id_pi.ts      = cfg.ts;
    cfg.id_pi.out_min = -30.0f;
    cfg.id_pi.out_max = 30.0f;

    cfg.iq_pi.kp      = 3.0f;
    cfg.iq_pi.ki      = 300.0f;
    cfg.iq_pi.ts      = cfg.ts;
    cfg.iq_pi.out_min = -30.0f;
    cfg.iq_pi.out_max = 30.0f;

    cfg.speed_pi.kp      = 0.25f;
    cfg.speed_pi.ki      = 8.0f;
    cfg.speed_pi.ts      = cfg.ts;
    cfg.speed_pi.out_min = -12.0f;
    cfg.speed_pi.out_max = 12.0f;

    cfg.ato.ts          = cfg.ts;
    cfg.ato.kp          = 450.0f;
    cfg.ato.ki          = 30000.0f;
    cfg.ato.speed_limit = 600.0f;

    cfg.smo.pll.ts        = cfg.ts;
    cfg.smo.pll.kp        = 120.0f;
    cfg.smo.pll.ki        = 5000.0f;
    cfg.smo.pll.omega_nom = 120.0f;
    cfg.smo.pll.omega_min = 20.0f;
    cfg.smo.pll.omega_max = 600.0f;
    cfg.smo.rs            = 0.3f;
    cfg.smo.ls            = 1.6e-3f;
    cfg.smo.slide_gain    = 18.0f;
    cfg.smo.boundary      = 0.6f;
    cfg.smo.emf_tau       = 1.5e-3f;
    cfg.smo.emf_scale     = 0.1f;
    cfg.smo.emf_min       = 1.5f;
    cfg.smo.q_tolerance   = 0.25f;
    cfg.smo.confirm_ticks = 40u;
    return cfg;
}

static void test_mc_hfi_zero_speed_lock_polarity_and_smo_blend(void)
{
    dpc_mc_hfi_f32_t     hfi;
    dpc_mc_hfi_cfg_f32_t cfg = make_hfi_cfg();
    dpc_mc_hfi_out_f32_t out;

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_hfi_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_hfi_init_f32(&hfi, NULL));
    cfg.lq = cfg.ld; /* 隐极电机不支持 HFI */
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mc_hfi_init_f32(&hfi, &cfg));
    cfg = make_hfi_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_hfi_init_f32(&hfi, &cfg));

    /* 零速驻留于 θ_true = π + 0.65（离初始估计 0 最近的 d 轴是 S 极！验证锁角 + 极性翻转 π + 全速域加速切 SMO） */
    const dpc_f32_t rs      = 0.3f;
    const dpc_f32_t vdc     = 48.0f;
    const dpc_f32_t inertia = 3.0e-3f;
    const dpc_f32_t damping = 1.0e-3f;
    dpc_f32_t       id      = 0.0f;
    dpc_f32_t       iq      = 0.0f;
    dpc_f32_t       th_true = DPC_M_PI_F32 + 0.65f;
    dpc_f32_t       w_m     = 0.0f;

    uint32_t saw_pol = 0u;
    uint32_t saw_run = 0u;
    for (int k = 0; k < 5000; ++k)
    {
        dpc_mc_hfi_in_f32_t in = {idq_to_iabc(id, iq, th_true), vdc, 55.0f, 0.0f, DPC_HFI_MODE_SPEED, 1u, 1u, 1u};
        dpc_mc_hfi_fast_step_f32(&hfi, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        if (out.state == DPC_HFI_STATE_POLARITY)
        {
            saw_pol = 1u;
        }
        if ((out.state == DPC_HFI_STATE_RUN) && (saw_run == 0u))
        {
            saw_run = 1u;
            /* 进入 RUN 瞬间验证极性已翻转且估计电角度与真实 N 极误差 < 0.15 rad！ */
            TEST_ASSERT_EQUAL_UINT32(1u, out.polarity_flipped);
            TEST_ASSERT_FLOAT_WITHIN(0.15f, 0.0f, dpc_angle_diff_f32(th_true, out.theta_e));
        }

        const dpc_f32_t  w_e = w_m * (dpc_f32_t)cfg.pole_pairs;
        dpc_sincos_f32_t sc;
        dpc_dq_f32_t     vdq;
        dpc_ab_f32_t     vab = duty_to_vab(&out.duty, vdc);
        dpc_trig_sincos_f32(dpc_angle_wrap_0_2pi_f32(th_true), &sc);
        dpc_park_f32(&vab, &sc, &vdq);

        /* 含磁路饱和效应的真实 d 轴增量电感：沿真实 N 极正电流使磁路更饱和（Ld 略降）。 */
        dpc_f32_t sat_fac = 1.0f - 0.12f * (id / 8.0f);
        if (sat_fac < 0.7f)
        {
            sat_fac = 0.7f;
        }
        else if (sat_fac > 1.2f)
        {
            sat_fac = 1.2f;
        }
        const dpc_f32_t ld_eff = cfg.ld * sat_fac;
        id += ((vdq.d - rs * id + w_e * cfg.lq * iq) / ld_eff) * cfg.ts;
        iq += ((vdq.q - rs * iq - w_e * (cfg.ld * id + cfg.flux)) / cfg.lq) * cfg.ts;
        const dpc_f32_t te = 1.5f * (dpc_f32_t)cfg.pole_pairs * (cfg.flux * iq + (cfg.ld - cfg.lq) * id * iq);
        if (out.state == DPC_HFI_STATE_RUN)
        {
            w_m += ((te - damping * w_m - 0.05f) / inertia) * cfg.ts;
            th_true = dpc_angle_wrap_0_2pi_f32(th_true + w_m * (dpc_f32_t)cfg.pole_pairs * cfg.ts);
        }
    }

    TEST_ASSERT_EQUAL_UINT32(1u, saw_pol);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_run);
    /* 高速后已完全融合切换至 SMO（blend_weight == 1，高频注入自动撤出为 0），且转速稳态跟踪 55 rad/s */
    TEST_ASSERT_GREATER_THAN_FLOAT(0.95f, out.blend_weight);
    TEST_ASSERT_FLOAT_WITHIN(0.2f, 0.0f, out.v_inj_d);
    TEST_ASSERT_FLOAT_WITHIN(3.5f, 55.0f, w_m);

    /* 过流故障与空指针防护 */
    dpc_abc_f32_t       i_oc  = {30.0f, -15.0f, -15.0f};
    dpc_mc_hfi_in_f32_t oc_in = {i_oc, vdc, 0.0f, 0.0f, DPC_HFI_MODE_SPEED, 1u, 1u, 1u};
    dpc_mc_hfi_fast_step_f32(&hfi, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, out.faults);
    oc_in.enable = 0u;
    dpc_mc_hfi_fast_step_f32(&hfi, &oc_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_hfi_clear_f32(&hfi));
    dpc_mc_hfi_fast_step_f32(NULL, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_mc_hfi_fast_step_f32(&hfi, NULL, &out);
    TEST_ASSERT_NOT_EQUAL(0u, out.faults & DPC_FAULT_INPUT);
    dpc_mc_hfi_fast_step_f32(&hfi, &oc_in, NULL);
}

/* ========================== 4. APP_MC_BLDC 六步方波测试 ========================== */

static dpc_mc_bldc_cfg_f32_t make_bldc_cfg(uint32_t mode)
{
    dpc_mc_bldc_cfg_f32_t cfg = {0};
    cfg.ts                    = 5.0e-5f;
    cfg.mode                  = mode;
    cfg.pole_pairs            = 4u;
    cfg.align_duty            = 0.15f;
    cfg.align_ticks           = 40u;
    cfg.ramp_duty             = 0.30f;
    cfg.omega_e_start         = 40.0f;
    cfg.omega_e_handover      = 160.0f;
    cfg.ramp_accel            = 1200.0f;
    cfg.zcd_hyst_v            = 0.05f;
    cfg.demag_blank_ticks     = 5u;
    cfg.zcd_timeout_ticks     = 2000u;
    cfg.speed_slew            = 800.0f;
    cfg.speed_limit           = 200.0f;
    cfg.i_limit               = 15.0f;
    cfg.i_trip                = 25.0f;
    cfg.bus_min               = 12.0f;
    cfg.bus_max               = 48.0f;
    cfg.duty_min              = 0.02f;
    cfg.duty_max              = 0.95f;

    cfg.speed_pi.kp      = 0.12f;
    cfg.speed_pi.ki      = 6.0f;
    cfg.speed_pi.ts      = cfg.ts;
    cfg.speed_pi.out_min = 0.0f;
    cfg.speed_pi.out_max = 15.0f;

    cfg.current_pi.kp      = 0.04f;
    cfg.current_pi.ki      = 40.0f;
    cfg.current_pi.ts      = cfg.ts;
    cfg.current_pi.out_min = 0.02f;
    cfg.current_pi.out_max = 0.95f;
    return cfg;
}

static dpc_f32_t bldc_trap_emf(dpc_f32_t theta_e)
{
    /* 标准 120° 梯形反电势归一化形状 [-1, +1]：在 0..π/3 区间线性过零。 */
    const dpc_f32_t th = dpc_angle_wrap_0_2pi_f32(theta_e);
    const dpc_f32_t p3 = DPC_M_PI_F32 / 3.0f;
    if (th < p3)
    {
        return -1.0f + 2.0f * (th / p3);
    }
    if (th < 3.0f * p3)
    {
        return 1.0f;
    }
    if (th < 4.0f * p3)
    {
        return 1.0f - 2.0f * ((th - 3.0f * p3) / p3);
    }
    return -1.0f;
}

static uint32_t theta_to_hall_code(dpc_f32_t theta_e)
{
    static const uint32_t seq[6] = {5u, 1u, 3u, 2u, 6u, 4u};
    const dpc_f32_t       th     = dpc_angle_wrap_0_2pi_f32(theta_e);
    uint32_t              idx    = (uint32_t)(th / (DPC_M_PI_F32 / 3.0f));
    if (idx >= 6u)
    {
        idx = 5u;
    }
    return seq[idx];
}

static void test_mc_bldc_hall_and_sensorless_zcd_and_faults(void)
{
    dpc_mc_bldc_f32_t     bl;
    dpc_mc_bldc_cfg_f32_t cfg = make_bldc_cfg(DPC_BLDC_MODE_HALL);
    dpc_mc_bldc_out_f32_t out;

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_bldc_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_bldc_init_f32(&bl, NULL));
    cfg.hall_map[0] = 6u;
    cfg.hall_map[7] = 6u;
    for (uint32_t i = 1u; i <= 6u; ++i)
    {
        cfg.hall_map[i] = (uint_least8_t)(i - 1u);
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_bldc_init_f32(&bl, &cfg));
    TEST_ASSERT_EQUAL_UINT(0xFFu, bl.hall_map[0]);
    TEST_ASSERT_EQUAL_UINT(0xFFu, bl.hall_map[7]);
    TEST_ASSERT_EQUAL_UINT(5u, bl.hall_map[6]);
    cfg.hall_map[6] = 0xFFu;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mc_bldc_init_f32(&bl, &cfg));
    cfg = make_bldc_cfg(DPC_BLDC_MODE_HALL);
    cfg.duty_max = 0.1f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mc_bldc_init_f32(&bl, &cfg));
    cfg = make_bldc_cfg(DPC_BLDC_MODE_HALL);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_bldc_init_f32(&bl, &cfg));

    /* 1) 霍尔有感模式正转闭环调速（80 rad/s） */
    const dpc_f32_t vdc     = 24.0f;
    const dpc_f32_t ke      = 0.04f;
    const dpc_f32_t r_ll    = 0.6f;
    const dpc_f32_t l_ll    = 1.0e-3f;
    const dpc_f32_t inertia = 1.5e-4f;
    dpc_f32_t       w_m     = 0.0f;
    dpc_f32_t       th_e    = 0.0f;
    dpc_f32_t       i_bus   = 0.0f;

    for (int k = 0; k < 5000; ++k)
    {
        dpc_abc_f32_t        vp = {12.0f, 12.0f, 12.0f};
        dpc_mc_bldc_in_f32_t in = {vp, i_bus, vdc, 80.0f, theta_to_hall_code(th_e), 1u, 1u, 1u};
        dpc_mc_bldc_fast_step_f32(&bl, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);
        TEST_ASSERT_NOT_EQUAL(0u, out.gate_mask);

        const dpc_f32_t v_app = out.duty * vdc;
        const dpc_f32_t e_ll  = 2.0f * ke * w_m;
        i_bus += ((v_app - e_ll - r_ll * i_bus) / l_ll) * cfg.ts;
        if (i_bus < 0.0f)
        {
            i_bus = 0.0f;
        }
        const dpc_f32_t te = 2.0f * ke * i_bus;
        w_m += ((te - 0.001f * w_m - 0.05f) / inertia) * cfg.ts;
        th_e = dpc_angle_wrap_0_2pi_f32(th_e + w_m * (dpc_f32_t)cfg.pole_pairs * cfg.ts);
    }
    TEST_ASSERT_FLOAT_WITHIN(5.0f, 80.0f, w_m);

    /* 非法霍尔码 0 立即触发 DPC_FAULT_ENCODER */
    dpc_abc_f32_t        vp_z   = {12.0f, 12.0f, 12.0f};
    dpc_mc_bldc_in_f32_t bad_h  = {vp_z, 0.0f, vdc, 80.0f, 0u, 1u, 1u, 1u};
    dpc_mc_bldc_fast_step_f32(&bl, &bad_h, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_ENCODER, out.faults);
    bad_h.enable = 0u;
    dpc_mc_bldc_fast_step_f32(&bl, &bad_h, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_bldc_clear_f32(&bl));

    /* 2) 反电势过零（ZCD）无感模式：ALIGN -> RAMP -> CLOSED 30° 换相与闭环调速（100 rad/s） */
    cfg = make_bldc_cfg(DPC_BLDC_MODE_SENSORLESS);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_bldc_init_f32(&bl, &cfg));
    w_m               = 0.0f;
    th_e              = 0.0f;
    i_bus             = 0.0f;
    uint32_t saw_ramp = 0u;
    uint32_t saw_cls  = 0u;
    uint32_t saw_zcd  = 0u;

    for (int k = 0; k < 7000; ++k)
    {
        /* 合成三相悬空端电压：以 0.5*Vdc 为中性点叠加 120° 梯形反电势，相位对齐六步换相步序。 */
        const dpc_f32_t e_amp = ke * ((w_m > 10.0f) ? w_m : 10.0f);
        const dpc_f32_t th_s  = th_e;
        dpc_abc_f32_t   vp;
        /* Step 0 (0..60°): C 下降过零；Step 1 (60..120°): B 上升过零；Step 2 (120..180°): A 下降过零。 */
        vp.a = 0.5f * vdc + e_amp * bldc_trap_emf(th_s + DPC_M_PI_F32 / 3.0f);
        vp.b = 0.5f * vdc + e_amp * bldc_trap_emf(th_s - DPC_M_PI_F32 / 3.0f);
        vp.c = 0.5f * vdc + e_amp * bldc_trap_emf(th_s + DPC_M_PI_F32);

        dpc_mc_bldc_in_f32_t in = {vp, i_bus, vdc, 100.0f, 0u, 1u, 1u, 1u};
        dpc_mc_bldc_fast_step_f32(&bl, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        if (out.state == DPC_BLDC_STATE_RAMP)
        {
            saw_ramp = 1u;
        }
        else if (out.state == DPC_BLDC_STATE_CLOSED)
        {
            saw_cls = 1u;
        }
        if (out.zcd_detected != 0u)
        {
            saw_zcd = 1u;
        }

        if (out.state == DPC_BLDC_STATE_ALIGN)
        {
            w_m  = 0.0f;
            th_e = 0.0f;
        }
        else if (out.state == DPC_BLDC_STATE_RAMP)
        {
            w_m  = out.omega_e / (dpc_f32_t)cfg.pole_pairs;
            th_e = dpc_angle_wrap_0_2pi_f32((dpc_f32_t)out.step * (DPC_M_PI_F32 / 3.0f) + bl.ramp_angle);
        }
        else
        {
            const dpc_f32_t v_app = out.duty * vdc;
            const dpc_f32_t e_ll  = 2.0f * ke * w_m;
            i_bus += ((v_app - e_ll - r_ll * i_bus) / l_ll) * cfg.ts;
            if (i_bus < 0.0f)
            {
                i_bus = 0.0f;
            }
            const dpc_f32_t te = 2.0f * ke * i_bus;
            w_m += ((te - 0.001f * w_m - 0.05f) / inertia) * cfg.ts;
            th_e = dpc_angle_wrap_0_2pi_f32(th_e + w_m * (dpc_f32_t)cfg.pole_pairs * cfg.ts);
        }
    }
    TEST_ASSERT_EQUAL_UINT32(1u, saw_ramp);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_cls);
    TEST_ASSERT_EQUAL_UINT32(1u, saw_zcd);
    TEST_ASSERT_FLOAT_WITHIN(8.0f, 100.0f, w_m);

    /* 空指针与过流故障防护 */
    dpc_mc_bldc_in_f32_t oc_in = {vp_z, 30.0f, vdc, 50.0f, 0u, 1u, 1u, 1u};
    dpc_mc_bldc_fast_step_f32(&bl, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, out.faults);
    oc_in.enable = 0u;
    dpc_mc_bldc_fast_step_f32(&bl, &oc_in, &out);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_bldc_clear_f32(&bl));
    dpc_mc_bldc_fast_step_f32(NULL, &oc_in, &out);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, out.faults);
    dpc_mc_bldc_fast_step_f32(&bl, NULL, &out);
    TEST_ASSERT_NOT_EQUAL(0u, out.faults & DPC_FAULT_INPUT);
    dpc_mc_bldc_fast_step_f32(&bl, &oc_in, NULL);
}

static void test_v160_motor_ext_audit_regressions(void)
{
    /* 1. NEW-01: HFI POLARITY -> RUN must clear has_prev so DC pulse decay does not corrupt first RUN ticks. */
    dpc_mc_hfi_f32_t     hfi;
    dpc_mc_hfi_cfg_f32_t hcfg = make_hfi_cfg();
    hcfg.id_pi.kp             = 1.0e9f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mc_hfi_init_f32(&hfi, &hcfg));
    hcfg                = make_hfi_cfg();
    hcfg.lock_ticks     = 20u;
    hcfg.polarity_ticks = 16u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_hfi_init_f32(&hfi, &hcfg));
    dpc_mc_hfi_out_f32_t hout   = {0};
    const dpc_abc_f32_t  i_zero = {0.0f, 0.0f, 0.0f};
    for (uint32_t k = 0u; k < (hcfg.lock_ticks + hcfg.polarity_ticks); ++k)
    {
        dpc_mc_hfi_in_f32_t hin = {i_zero, 48.0f, 0.0f, 0.0f, DPC_HFI_MODE_TORQUE, 1u, 1u, 1u};
        dpc_mc_hfi_fast_step_f32(&hfi, &hin, &hout);
    }
    TEST_ASSERT_EQUAL_UINT32(DPC_HFI_STATE_RUN, hout.state);
    TEST_ASSERT_EQUAL_UINT32(0u, hfi.has_prev);

    /* 2. NEW-02: BLDC Hall mode must not immediately flip commutation direction when spinning forward. */
    dpc_mc_bldc_f32_t     bl;
    dpc_mc_bldc_cfg_f32_t bcfg = make_bldc_cfg(DPC_BLDC_MODE_HALL);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_bldc_init_f32(&bl, &bcfg));
    dpc_mc_bldc_out_f32_t bout  = {0};
    const dpc_abc_f32_t   vp_ok = {12.0f, 12.0f, 12.0f};
    /* Spin forward across Hall sequence 5 -> 1 -> 3 at high speed (20 ticks/step -> ~1047 rad/s elec). */
    const uint32_t fwd_seq[4] = {5u, 1u, 3u, 2u};
    for (int s = 0; s < 4; ++s)
    {
        for (int t = 0; t < 20; ++t)
        {
            dpc_mc_bldc_in_f32_t bin = {vp_ok, 1.0f, 24.0f, 80.0f, fwd_seq[s], 1u, 1u, 1u};
            dpc_mc_bldc_fast_step_f32(&bl, &bin, &bout);
        }
    }
    TEST_ASSERT_GREATER_THAN_FLOAT(100.0f, bout.omega_e);
    TEST_ASSERT_EQUAL_INT32(1, bl.direction);
    /* Now suddenly command reverse (-80 rad/s) while still spinning fast forward -> direction stays +1! */
    dpc_mc_bldc_in_f32_t rev_cmd = {vp_ok, 1.0f, 24.0f, -80.0f, 2u, 1u, 1u, 1u};
    dpc_mc_bldc_fast_step_f32(&bl, &rev_cmd, &bout);
    TEST_ASSERT_EQUAL_INT32(1, bl.direction);
    /* Huge v_phase must trigger DPC_FAULT_OVERVOLTAGE. */
    const dpc_abc_f32_t  vp_huge = {1.0e5f, 0.0f, 0.0f};
    dpc_mc_bldc_in_f32_t bad_vp  = {vp_huge, 1.0f, 24.0f, 80.0f, 2u, 1u, 1u, 1u};
    dpc_mc_bldc_fast_step_f32(&bl, &bad_vp, &bout);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERVOLTAGE, bout.faults);

    /* 3. NEW-03: Servo VELOCITY -> POSITION mode switch preserves non-zero traj.velocity without tripping pos_err. */
    dpc_mc_servo_f32_t     sv;
    dpc_mc_servo_cfg_f32_t scfg = make_servo_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_servo_init_f32(&sv, &scfg));
    dpc_mc_servo_out_f32_t sout   = {0};
    dpc_mc_servo_in_f32_t  sv_vel = {i_zero, 5.0f, 30.0f, 0.0f, 48.0f, 5.0f, 30.0f, 0.0f, DPC_SERVO_MODE_VELOCITY, 1u,
                                     1u, 1u};
    dpc_mc_servo_fast_step_f32(&sv, &sv_vel, &sout);
    TEST_ASSERT_EQUAL_UINT32(0u, sout.faults);
    sv_vel.mode    = DPC_SERVO_MODE_POSITION;
    sv_vel.pos_cmd = 10.0f;
    dpc_mc_servo_fast_step_f32(&sv, &sv_vel, &sout);
    TEST_ASSERT_EQUAL_UINT32(0u, sout.faults);
    TEST_ASSERT_GREATER_THAN_FLOAT(25.0f, sv.traj.velocity);

    /* 4. NEW-04: MTPA/FW overspeed guard and PI gain cap. */
    dpc_mc_mtpa_fw_f32_t     m;
    dpc_mc_mtpa_fw_cfg_f32_t mcfg = make_mtpa_cfg();
    mcfg.id_pi.kp                 = 1.0e9f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_mc_mtpa_fw_init_f32(&m, &mcfg));
    mcfg = make_mtpa_cfg();
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_mtpa_fw_init_f32(&m, &mcfg));
    dpc_mc_mtpa_fw_out_f32_t mout  = {0};
    dpc_mc_mtpa_fw_in_f32_t  os_in = {i_zero, 0.0f, 500.0f, 48.0f, 0.0f, DPC_MTPA_MODE_TORQUE, 1u, 1u, 1u};
    dpc_mc_mtpa_fw_fast_step_f32(&m, &os_in, &mout);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERSPEED, mout.faults);
    TEST_ASSERT_EQUAL_UINT32(0u, mout.pwm_enable);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_mtpa_fw_clear_f32(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_servo_clear_f32(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_hfi_clear_f32(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_mc_bldc_clear_f32(NULL));
}

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_mc_mtpa_fw_reluctance_torque_and_field_weakening);
    RUN_TEST(test_mc_servo_position_scurve_notch_modes_and_faults);
    RUN_TEST(test_mc_hfi_zero_speed_lock_polarity_and_smo_blend);
    RUN_TEST(test_mc_bldc_hall_and_sensorless_zcd_and_faults);
    RUN_TEST(test_v160_motor_ext_audit_regressions);
    return UNITY_END();
}
