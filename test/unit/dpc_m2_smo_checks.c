/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m2_smo_checks.c
 *  @brief SMO 零速锁定资格、I/f 状态机、故障注入及平均电机闭环。
 */
#include "dpc_m2_smo_checks.h"
#include "dpc_m1_fixture.h"
#include "dpc_m2_motor_plant.h"
#include "dpc_test_nonfinite_f32.h"
#include "L0/core/dpc_finite.h"

#define DPC_SMO_CHECK(condition)                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static dpc_mc_smo_cfg_f32_t dpc_smo_fixture(void)
{
    dpc_mc_smo_cfg_f32_t cfg   = {0};
    cfg.current                = dpc_test_motor_config.current;
    cfg.speed                  = dpc_test_motor_config.speed;
    cfg.speed.kp               = 0.09f;
    cfg.speed.ki               = 2.5f;
    cfg.speed.out_min          = -6.0f;
    cfg.speed.out_max          = 6.0f;
    cfg.observer.pll.ts        = DPC_TEST_M1_TS;
    cfg.observer.pll.kp        = 120.0f;
    cfg.observer.pll.ki        = 3400.0f;
    cfg.observer.pll.omega_nom = 220.0f;
    cfg.observer.pll.omega_min = 20.0f;
    cfg.observer.pll.omega_max = 500.0f;
    cfg.observer.rs            = 0.3f;
    cfg.observer.ls            = 0.00225f;
    cfg.observer.slide_gain    = 12.0f;
    cfg.observer.boundary      = 0.8f;
    cfg.observer.emf_tau       = 0.0006f;
    cfg.observer.emf_scale     = 0.12f;
    cfg.observer.emf_min       = 1.8f;
    cfg.observer.q_tolerance   = 0.38f;
    cfg.observer.confirm_ticks = 100u;
    cfg.current_trip           = 13.0f;
    cfg.bus_min                = 18.0f;
    cfg.bus_max                = 60.0f;
    cfg.align_current          = 1.5f;
    cfg.if_current             = 0.4f;
    cfg.if_accel               = 100.0f;
    cfg.if_omega_max           = 340.0f;
    cfg.speed_limit            = 110.0f;
    cfg.transfer_angle         = 0.7f;
    cfg.transfer_speed         = 125.0f;
    cfg.pole_pairs             = 4u;
    cfg.align_ticks            = 800u;
    cfg.transfer_ticks         = 150u;
    cfg.if_timeout             = 70000u;
    return cfg;
}

#define DPC_SMO_CFG_BAD(field, value)                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        dpc_mc_smo_cfg_f32_t trial = dpc_smo_fixture();                                                                \
        trial.field                = (value);                                                                          \
        DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, &trial) == DPC_ERR_RANGE);                                           \
        DPC_SMO_CHECK(motor.ready == 0u);                                                                              \
    }                                                                                                                  \
    while (0)

#define DPC_SMO_INPUT_BAD(field, value, fault_code)                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        dpc_mc_smo_in_f32_t trial = valid;                                                                             \
        trial.field               = (value);                                                                           \
        DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, &cfg) == DPC_OK);                                                    \
        dpc_mc_smo_fast_step_f32(&motor, &trial, &out);                                                                \
        DPC_SMO_CHECK(out.pwm_enable == 0u && (out.faults & (fault_code)) != 0u);                                      \
        dpc_mc_smo_fast_step_f32(&motor, &valid, &out);                                                                \
        DPC_SMO_CHECK(out.pwm_enable == 0u);                                                                           \
        trial.enable = 0u;                                                                                             \
        dpc_mc_smo_fast_step_f32(&motor, &trial, &out);                                                                \
        DPC_SMO_CHECK(dpc_mc_smo_clear_f32(&motor) == DPC_OK);                                                         \
    }                                                                                                                  \
    while (0)

/** @brief 零速超时、无感保护、非法三相电流和参数矩阵。 */
static uint32_t dpc_m2_smo_matrix(void)
{
    const dpc_mc_smo_cfg_f32_t cfg   = dpc_smo_fixture();
    const dpc_mc_smo_in_f32_t  valid = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, 48.0f, 1u, 1u};
    dpc_mc_smo_f32_t           motor;
    dpc_mc_smo_out_f32_t       out;
    DPC_SMO_CFG_BAD(current_trip, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(bus_min, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(bus_max, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(align_current, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(if_current, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(if_accel, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(if_omega_max, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(speed_limit, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(transfer_angle, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(transfer_speed, DPC_TEST_NAN_F32);
    DPC_SMO_CFG_BAD(current_trip, 0.0f);
    DPC_SMO_CFG_BAD(current_trip, 1000001.0f);
    DPC_SMO_CFG_BAD(bus_min, 0.0f);
    DPC_SMO_CFG_BAD(bus_max, 17.0f);
    DPC_SMO_CFG_BAD(bus_max, 1000001.0f);
    DPC_SMO_CFG_BAD(align_current, 0.0f);
    DPC_SMO_CFG_BAD(align_current, 14.0f);
    DPC_SMO_CFG_BAD(if_current, 0.0f);
    DPC_SMO_CFG_BAD(if_current, 14.0f);
    DPC_SMO_CFG_BAD(if_accel, 0.0f);
    DPC_SMO_CFG_BAD(if_accel, 10001.0f);
    DPC_SMO_CFG_BAD(if_omega_max, 0.0f);
    DPC_SMO_CFG_BAD(if_omega_max, 10001.0f);
    DPC_SMO_CFG_BAD(speed_limit, 0.0f);
    DPC_SMO_CFG_BAD(speed_limit, 10001.0f);
    DPC_SMO_CFG_BAD(transfer_angle, 0.0f);
    DPC_SMO_CFG_BAD(transfer_angle, 1.01f);
    DPC_SMO_CFG_BAD(transfer_speed, 0.0f);
    DPC_SMO_CFG_BAD(transfer_speed, 10001.0f);
    DPC_SMO_CFG_BAD(pole_pairs, 0u);
    DPC_SMO_CFG_BAD(pole_pairs, 129u);
    DPC_SMO_CFG_BAD(align_ticks, 99u);
    DPC_SMO_CFG_BAD(align_ticks, 20001u);
    DPC_SMO_CFG_BAD(transfer_ticks, 9u);
    DPC_SMO_CFG_BAD(transfer_ticks, 10001u);
    DPC_SMO_CFG_BAD(if_timeout, 150u);
    DPC_SMO_CFG_BAD(if_timeout, 1000001u);
    DPC_SMO_CFG_BAD(speed.ts, 0.00001f);
    DPC_SMO_CFG_BAD(current.d.ts, 0.0001f);
    DPC_SMO_CFG_BAD(current.q.ts, 0.0001f);
    DPC_SMO_CFG_BAD(speed.out_min, 0.0f);
    DPC_SMO_CFG_BAD(speed.out_max, 0.0f);
    DPC_SMO_CFG_BAD(speed.out_min, -14.0f);
    DPC_SMO_CFG_BAD(speed.out_max, 14.0f);
    DPC_SMO_CFG_BAD(observer.rs, -1.0f);
    DPC_SMO_CFG_BAD(speed.kp, -1.0f);
    DPC_SMO_CFG_BAD(current.d.kp, -1.0f);
    DPC_SMO_INPUT_BAD(sample_valid, 0u, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(sample_valid, 2u, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(enable, 2u, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(bus, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(currents.a, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(currents.b, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(currents.c, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(applied_vab.alpha, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(applied_vab.beta, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(bus, 12.0f, DPC_FAULT_BUS);
    DPC_SMO_INPUT_BAD(bus, 61.0f, DPC_FAULT_BUS);
    DPC_SMO_INPUT_BAD(currents.a, 13.0f, DPC_FAULT_OVERCURRENT);
    DPC_SMO_INPUT_BAD(currents.a, -13.0f, DPC_FAULT_OVERCURRENT);
    DPC_SMO_INPUT_BAD(currents.b, 13.0f, DPC_FAULT_OVERCURRENT);
    DPC_SMO_INPUT_BAD(currents.b, -13.0f, DPC_FAULT_OVERCURRENT);
    DPC_SMO_INPUT_BAD(currents.c, 13.0f, DPC_FAULT_OVERCURRENT);
    DPC_SMO_INPUT_BAD(currents.c, -13.0f, DPC_FAULT_OVERCURRENT);
    DPC_SMO_INPUT_BAD(applied_vab.alpha, 61.0f, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(applied_vab.alpha, -61.0f, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(applied_vab.beta, 61.0f, DPC_FAULT_INPUT);
    DPC_SMO_INPUT_BAD(applied_vab.beta, -61.0f, DPC_FAULT_INPUT);
    dpc_mc_smo_fast_step_f32(NULL, &valid, &out);
    DPC_SMO_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT) != 0u);
    DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, &cfg) == DPC_OK);
    dpc_mc_smo_fast_step_f32(&motor, NULL, &out);
    DPC_SMO_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT) != 0u);
    DPC_SMO_CHECK(dpc_mc_smo_clear_f32(NULL) == DPC_ERR_PARAM);
    DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, &cfg) == DPC_OK);
    dpc_mc_smo_fast_step_f32(&motor, &valid, NULL);
    dpc_mc_smo_slow_step_f32(&motor, DPC_TEST_NAN_F32);
    DPC_SMO_CHECK(motor.fault.active == 0u); /* STOP 禁止慢环修改电流状态。 */
    /* 故障注入：已接管的闭环速度命令丢失数值有效性。 */
    motor.state = DPC_MC_SMO_CLOSED;
    dpc_mc_smo_slow_step_f32(&motor, DPC_TEST_NAN_F32);
    DPC_SMO_CHECK((motor.fault.active & DPC_FAULT_INPUT) != 0u);

    /* 零速且无反电势：限时 I/f 不可永远持续输出 PWM。 */
    dpc_mc_smo_cfg_f32_t timeout = cfg;
    timeout.align_ticks          = 100u;
    timeout.transfer_ticks       = 10u;
    timeout.if_timeout           = 150u;
    DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, &timeout) == DPC_OK);
    uint32_t stopped = 0u;
    for (uint32_t n = 0u; n < 270u; ++n)
    {
        dpc_mc_smo_fast_step_f32(&motor, &valid, &out);
        if ((out.faults & DPC_FAULT_ESTIMATOR) != 0u)
        {
            stopped = 1u;
            DPC_SMO_CHECK(out.pwm_enable == 0u);
            break;
        }
    }
    DPC_SMO_CHECK(stopped == 1u);
    return 0u;
}

uint32_t dpc_test_m2_smo_contracts(void)
{
    dpc_mc_smo_cfg_f32_t cfg = dpc_smo_fixture();
    dpc_mc_smo_f32_t     motor;
    dpc_smo_f32_t        smo;
    dpc_mc_smo_out_f32_t out;
    dpc_mc_smo_in_f32_t  input = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, 48.0f, 1u, 1u};
    DPC_SMO_CHECK(dpc_smo_init_f32(NULL, &cfg.observer) == DPC_ERR_PARAM);
    DPC_SMO_CHECK(dpc_smo_init_f32(&smo, NULL) == DPC_ERR_PARAM);
    cfg.observer.boundary = DPC_TEST_NAN_F32;
    DPC_SMO_CHECK(dpc_smo_init_f32(&smo, &cfg.observer) == DPC_ERR_PARAM);
    cfg                   = dpc_smo_fixture();
    cfg.observer.boundary = 0.0f;
    DPC_SMO_CHECK(dpc_smo_init_f32(&smo, &cfg.observer) == DPC_ERR_RANGE);
    cfg = dpc_smo_fixture();
    DPC_SMO_CHECK(dpc_smo_init_f32(&smo, &cfg.observer) == DPC_OK);
    const dpc_ab_f32_t zero = {0.0f, 0.0f};
    for (uint32_t i = 0u; i < 1000u; ++i)
    {
        dpc_smo_run_f32(&smo, &zero, &zero);
        DPC_SMO_CHECK(smo.valid == 0u);
    }
    /* 已锁定时短暂丢失反电势不得立即误关断；连续失锁要撤销资格。 */
    smo.valid  = 1u;
    smo.stable = smo.confirm_ticks;
    smo.unlock = 0u;
    dpc_smo_run_f32(&smo, &zero, &zero);
    DPC_SMO_CHECK(smo.valid == 1u && smo.unlock == 1u);
    for (uint32_t i = 1u; i < smo.confirm_ticks; ++i)
    {
        dpc_smo_run_f32(&smo, &zero, &zero);
    }
    DPC_SMO_CHECK(smo.valid == 0u);
    DPC_SMO_CHECK(dpc_mc_smo_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, NULL) == DPC_ERR_PARAM);
    cfg.pole_pairs = 0u;
    DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, &cfg) == DPC_ERR_RANGE);
    cfg = dpc_smo_fixture();
    DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, &cfg) == DPC_OK);
    DPC_SMO_CHECK(dpc_mc_smo_clear_f32(&motor) == DPC_OK);
    dpc_mc_smo_fast_step_f32(&motor, &input, &out);
    DPC_SMO_CHECK(out.pwm_enable == 1u);
    DPC_SMO_CHECK(out.state == DPC_MC_SMO_ALIGN);
    DPC_SMO_CHECK(dpc_mc_smo_clear_f32(&motor) == DPC_ERR_STATE);
    input.sample_valid = 0u;
    dpc_mc_smo_fast_step_f32(&motor, &input, &out);
    DPC_SMO_CHECK(out.pwm_enable == 0u);
    DPC_SMO_CHECK((out.faults & DPC_FAULT_INPUT) != 0u);
    input.sample_valid = 1u;
    dpc_mc_smo_fast_step_f32(&motor, &input, &out);
    DPC_SMO_CHECK(out.pwm_enable == 0u);
    input.enable = 0u;
    dpc_mc_smo_fast_step_f32(&motor, &input, &out);
    DPC_SMO_CHECK(dpc_mc_smo_clear_f32(&motor) == DPC_OK);
    input.enable = 1u;
    input.bus    = 12.0f;
    dpc_mc_smo_fast_step_f32(&motor, &input, &out);
    DPC_SMO_CHECK(dpc_m2_smo_matrix() == 0u);
    DPC_SMO_CHECK((out.faults & DPC_FAULT_BUS) != 0u);
    return 0u;
}

uint32_t dpc_test_m2_smo_sil(void)
{
    dpc_mc_smo_cfg_f32_t     cfg = dpc_smo_fixture();
    static dpc_mc_smo_f32_t  motor;
    dpc_m2_motor_plant_f32_t plant   = {0.0f, 0.0f, 0.0f, 0.0f};
    dpc_abc_f32_t            delay   = {0.5f, 0.5f, 0.5f};
    dpc_ab_f32_t             applied = {0.0f, 0.0f};
    uint32_t                 aligned = 0u;
    uint32_t                 opened  = 0u;
    uint32_t                 closed  = 0u;
    DPC_SMO_CHECK(dpc_mc_smo_init_f32(&motor, &cfg) == DPC_OK);
    for (uint32_t n = 0u; n < 65000u; ++n)
    {
        dpc_mc_smo_in_f32_t  input;
        dpc_mc_smo_out_f32_t out;
        dpc_m2_plant_currents(&plant, &input.currents);
        input.applied_vab  = applied;
        input.bus          = (n < 40000u) ? 48.0f : 42.0f;
        input.sample_valid = 1u;
        input.enable       = 1u;
        dpc_mc_smo_fast_step_f32(&motor, &input, &out);
        if ((out.pwm_enable == 0u) || (out.faults != 0u))
        {
            return 100000u + n;
        }
        aligned += (out.state == DPC_MC_SMO_ALIGN) ? 1u : 0u;
        opened += (out.state == DPC_MC_SMO_IF) ? 1u : 0u;
        closed += (out.state == DPC_MC_SMO_CLOSED) ? 1u : 0u;
        if ((n % 20u) == 0u)
        {
            dpc_mc_smo_slow_step_f32(&motor, 65.0f);
        }
        dpc_m2_plant_voltage(&delay, input.bus, &applied);
        dpc_m2_plant_step(&plant, &delay, input.bus, (n < 45000u) ? 0.0f : 0.08f, DPC_TEST_M1_TS);
        delay = out.control.duty;
        DPC_SMO_CHECK(dpc_isfinite_f32(plant.speed) != 0u);
    }
    DPC_SMO_CHECK(aligned >= cfg.align_ticks - 1u);
    DPC_SMO_CHECK(opened >= 2000u);
    DPC_SMO_CHECK(closed >= 1000u);
    DPC_SMO_CHECK(plant.speed > 48.0f && plant.speed < 85.0f);
    return 0u;
}
