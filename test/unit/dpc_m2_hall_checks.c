/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m2_hall_checks.c
 *  @brief Hall 正反向边沿、非法跃迁和 PMSM 电机平均模型回归。
 */
#include "dpc_m2_hall_checks.h"
#include "dpc_m1_fixture.h"
#include "dpc_m2_motor_plant.h"
#include "dpc_test_nonfinite_f32.h"
#include "L0/core/dpc_finite.h"

#define DPC_HALL_CHECK(condition)                                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static dpc_mc_hall_cfg_f32_t dpc_hall_fixture(void)
{
    dpc_mc_hall_cfg_f32_t cfg = {0};
    cfg.current               = dpc_test_motor_config.current;
    cfg.speed                 = dpc_test_motor_config.speed;
    cfg.speed.kp              = 0.11f;
    cfg.speed.ki              = 2.0f;
    cfg.speed.out_min         = -4.0f;
    cfg.speed.out_max         = 4.0f;
    cfg.hall.ts               = DPC_TEST_M1_TS;
    cfg.hall.offset           = 0.0f;
    cfg.hall.omega_max        = 1000.0f;
    cfg.hall.pole_pairs       = 4u;
    cfg.hall.min_edge_ticks   = 2u;
    cfg.hall.timeout_ticks    = 4000u;
    cfg.hall.direction        = 1;
    cfg.speed_limit           = 200.0f;
    cfg.current_trip          = 13.0f;
    cfg.bus_min               = 18.0f;
    cfg.bus_max               = 60.0f;
    return cfg;
}

#define DPC_HALL_CFG_BAD(field, value, error_code)                                                                     \
    do                                                                                                                 \
    {                                                                                                                  \
        dpc_mc_hall_cfg_f32_t trial = dpc_hall_fixture();                                                              \
        trial.field                 = (value);                                                                         \
        DPC_HALL_CHECK(dpc_mc_hall_init_f32(&motor, &trial) == (error_code));                                          \
        DPC_HALL_CHECK(motor.ready == 0u);                                                                             \
    }                                                                                                                  \
    while (0)

#define DPC_HALL_INPUT_BAD(field, value, fault_code)                                                                   \
    do                                                                                                                 \
    {                                                                                                                  \
        dpc_mc_hall_in_f32_t trial = valid;                                                                            \
        trial.field                = (value);                                                                          \
        DPC_HALL_CHECK(dpc_mc_hall_init_f32(&motor, &cfg) == DPC_OK);                                                  \
        dpc_mc_hall_fast_step_f32(&motor, &trial, &out);                                                               \
        DPC_HALL_CHECK(out.pwm_enable == 0u);                                                                          \
        DPC_HALL_CHECK((out.faults & (fault_code)) != 0u);                                                             \
        dpc_mc_hall_fast_step_f32(&motor, &valid, &out);                                                               \
        DPC_HALL_CHECK(out.pwm_enable == 0u);                                                                          \
        trial.enable = 0u;                                                                                             \
        dpc_mc_hall_fast_step_f32(&motor, &trial, &out);                                                               \
        DPC_HALL_CHECK(dpc_mc_hall_clear_f32(&motor) == DPC_OK);                                                       \
    }                                                                                                                  \
    while (0)

/** @brief 霍尔 FOC 复位、配置边界、三相采样失效及故障粘滞矩阵。 */
static uint32_t dpc_m2_hall_matrix(void)
{
    const dpc_mc_hall_cfg_f32_t cfg   = dpc_hall_fixture();
    const dpc_mc_hall_in_f32_t  valid = {{0.0f, 0.0f, 0.0f}, 48.0f, 1u, 1u, 1u};
    dpc_mc_hall_f32_t           motor;
    dpc_mc_hall_out_f32_t       out;
    DPC_HALL_CFG_BAD(speed_limit, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_HALL_CFG_BAD(current_trip, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_HALL_CFG_BAD(bus_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_HALL_CFG_BAD(bus_max, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_HALL_CFG_BAD(speed_limit, 0.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(speed_limit, 10001.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(current_trip, 0.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(current_trip, 1000001.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(bus_min, 0.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(bus_max, 17.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(bus_max, 1000001.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(speed.ts, 0.00001f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(speed.out_min, 0.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(speed.out_max, 0.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(speed.out_min, -14.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(speed.out_max, 14.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(speed.kp, -1.0f, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(hall.direction, 0, DPC_ERR_RANGE);
    DPC_HALL_CFG_BAD(current.d.kp, -1.0f, DPC_ERR_RANGE);
    DPC_HALL_INPUT_BAD(sample_valid, 0u, DPC_FAULT_INPUT);
    DPC_HALL_INPUT_BAD(sample_valid, 2u, DPC_FAULT_INPUT);
    DPC_HALL_INPUT_BAD(enable, 2u, DPC_FAULT_INPUT);
    DPC_HALL_INPUT_BAD(bus, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_HALL_INPUT_BAD(bus, 10.0f, DPC_FAULT_BUS);
    DPC_HALL_INPUT_BAD(bus, 61.0f, DPC_FAULT_BUS);
    DPC_HALL_INPUT_BAD(currents.a, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_HALL_INPUT_BAD(currents.b, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_HALL_INPUT_BAD(currents.c, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_HALL_INPUT_BAD(currents.a, 13.0f, DPC_FAULT_OVERCURRENT);
    DPC_HALL_INPUT_BAD(currents.a, -13.0f, DPC_FAULT_OVERCURRENT);
    DPC_HALL_INPUT_BAD(currents.b, 13.0f, DPC_FAULT_OVERCURRENT);
    DPC_HALL_INPUT_BAD(currents.b, -13.0f, DPC_FAULT_OVERCURRENT);
    DPC_HALL_INPUT_BAD(currents.c, 13.0f, DPC_FAULT_OVERCURRENT);
    DPC_HALL_INPUT_BAD(currents.c, -13.0f, DPC_FAULT_OVERCURRENT);
    DPC_HALL_INPUT_BAD(hall_code, 7u, DPC_FAULT_ENCODER);
    dpc_mc_hall_fast_step_f32(NULL, &valid, &out);
    DPC_HALL_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT) != 0u);
    DPC_HALL_CHECK(dpc_mc_hall_init_f32(&motor, &cfg) == DPC_OK);
    dpc_mc_hall_fast_step_f32(&motor, NULL, &out);
    DPC_HALL_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT) != 0u);
    DPC_HALL_CHECK(dpc_mc_hall_clear_f32(NULL) == DPC_ERR_PARAM);
    DPC_HALL_CHECK(dpc_mc_hall_init_f32(&motor, &cfg) == DPC_OK);
    dpc_mc_hall_fast_step_f32(&motor, &valid, NULL);
    dpc_mc_hall_slow_step_f32(&motor, DPC_TEST_NAN_F32);
    DPC_HALL_CHECK(motor.fault.active == 0u); /* 尚未使能：慢环不可改变状态。 */
    dpc_mc_hall_fast_step_f32(&motor, &valid, &out);
    dpc_mc_hall_slow_step_f32(&motor, DPC_TEST_NAN_F32);
    dpc_mc_hall_fast_step_f32(&motor, &valid, &out);
    DPC_HALL_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT) != 0u);
    return 0u;
}

uint32_t dpc_test_m2_hall_contracts(void)
{
    const uint32_t        codes[6] = {1u, 5u, 4u, 6u, 2u, 3u};
    dpc_mc_hall_cfg_f32_t config   = dpc_hall_fixture();
    dpc_mc_hall_f32_t     motor;
    dpc_hall_f32_t        hall;
    dpc_mc_hall_out_f32_t output;
    dpc_mc_hall_in_f32_t  in = {{0.0f, 0.0f, 0.0f}, 48.0f, 1u, 1u, 1u};
    DPC_HALL_CHECK(dpc_hall_init_f32(NULL, &config.hall) == DPC_ERR_PARAM);
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, NULL) == DPC_ERR_PARAM);
    config.hall.hall_map[0] = 0xFFu;
    config.hall.hall_map[7] = 0xFFu;
    for (uint32_t i = 1u; i <= 6u; ++i)
    {
        config.hall.hall_map[i] = (uint_least8_t)(i - 1u);
    }
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_OK);
    DPC_HALL_CHECK(hall.cfg.hall_map[6] == 5u);
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 7u) == DPC_ERR_STATE);
    config.hall.hall_map[6] = 4u;
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_ERR_RANGE);
    config = dpc_hall_fixture();
    config.hall.direction = 0;
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_ERR_RANGE);
    config             = dpc_hall_fixture();
    config.hall.offset = DPC_TEST_NAN_F32;
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_ERR_PARAM);
    config = dpc_hall_fixture();
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_OK);
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 0u) == DPC_ERR_STATE);
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_OK);
    for (uint32_t k = 0u; k < 6u; ++k)
    {
        for (uint32_t n = 0u; n < 150u; ++n)
        {
            DPC_HALL_CHECK(dpc_hall_run_f32(&hall, codes[k]) == DPC_OK);
        }
    }
    DPC_HALL_CHECK((hall.omega > 130.0f) && (hall.omega < 150.0f));
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 1u) == DPC_OK);
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 4u) == DPC_ERR_STATE);
    config.hall.direction = -1;
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_OK);
    for (uint32_t n = 0u; n < 150u; ++n)
    {
        DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 1u) == DPC_OK);
    }
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 5u) == DPC_OK);
    DPC_HALL_CHECK(hall.omega < -130.0f && hall.omega > -150.0f);

    /* v2.0.0 L3-02：静止超时后速度归零；再起动收到合法相邻沿应重同步（omega=0 且返回 DPC_OK），不锁死。 */
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_OK);
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 1u) == DPC_OK);
    for (uint32_t n = 0u; n <= config.hall.timeout_ticks; ++n)
    {
        DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 1u) == DPC_OK);
    }
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 5u) == DPC_OK);
    DPC_HALL_CHECK((hall.omega >= -1.0e-6f) && (hall.omega <= 1.0e-6f));
    for (uint32_t n = 0u; n < 150u; ++n)
    {
        DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 5u) == DPC_OK);
    }
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 4u) == DPC_OK);
    DPC_HALL_CHECK((hall.omega < -130.0f) && (hall.omega > -150.0f));
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_OK);
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 1u) == DPC_OK);
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 1u) == DPC_OK);
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 5u) == DPC_ERR_STATE);
    config.hall.omega_max = 20.0f;
    DPC_HALL_CHECK(dpc_hall_init_f32(&hall, &config.hall) == DPC_OK);
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 1u) == DPC_OK);
    for (uint32_t n = 0u; n < 150u; ++n)
    {
        DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 1u) == DPC_OK);
    }
    DPC_HALL_CHECK(dpc_hall_run_f32(&hall, 5u) == DPC_ERR_STATE);
    config = dpc_hall_fixture();

    DPC_HALL_CHECK(dpc_mc_hall_init_f32(NULL, &config) == DPC_ERR_PARAM);
    DPC_HALL_CHECK(dpc_mc_hall_init_f32(&motor, NULL) == DPC_ERR_PARAM);
    DPC_HALL_CHECK(dpc_mc_hall_init_f32(&motor, &config) == DPC_OK);
    DPC_HALL_CHECK(dpc_mc_hall_clear_f32(&motor) == DPC_OK);
    dpc_mc_hall_fast_step_f32(&motor, &in, &output);
    DPC_HALL_CHECK(output.pwm_enable == 1u);
    DPC_HALL_CHECK(dpc_mc_hall_clear_f32(&motor) == DPC_ERR_STATE);
    in.hall_code = 7u;
    dpc_mc_hall_fast_step_f32(&motor, &in, &output);
    DPC_HALL_CHECK(output.pwm_enable == 0u);
    DPC_HALL_CHECK((output.faults & DPC_FAULT_ENCODER) != 0u);
    in.enable = 0u;
    dpc_mc_hall_fast_step_f32(&motor, &in, &output);
    DPC_HALL_CHECK(dpc_mc_hall_clear_f32(&motor) == DPC_OK);
    in.hall_code = 1u;
    in.enable    = 1u;
    in.bus       = 10.0f;
    dpc_mc_hall_fast_step_f32(&motor, &in, &output);
    DPC_HALL_CHECK(dpc_m2_hall_matrix() == 0u);
    DPC_HALL_CHECK((output.faults & DPC_FAULT_BUS) != 0u);
    return 0u;
}

uint32_t dpc_test_m2_hall_sil(void)
{
    const dpc_mc_hall_cfg_f32_t config = dpc_hall_fixture();
    static dpc_mc_hall_f32_t    motor;
    dpc_m2_motor_plant_f32_t    plant = {0.0f, 0.0f, 0.0f, DPC_M_PI_F32 / 6.0f};
    dpc_abc_f32_t               delay = {0.5f, 0.5f, 0.5f};
    DPC_HALL_CHECK(dpc_mc_hall_init_f32(&motor, &config) == DPC_OK);
    for (uint32_t n = 0u; n < 24000u; ++n)
    {
        dpc_mc_hall_in_f32_t  input;
        dpc_mc_hall_out_f32_t output;
        dpc_m2_plant_currents(&plant, &input.currents);
        input.bus          = (n < 10000u) ? 48.0f : 40.0f;
        input.hall_code    = dpc_m2_plant_hall_code(&plant);
        input.sample_valid = 1u;
        input.enable       = 1u;
        dpc_mc_hall_fast_step_f32(&motor, &input, &output);
        if (output.faults != 0u || output.pwm_enable != 1u)
        {
            return 100000u + n;
        }
        DPC_HALL_CHECK(dpc_isfinite_f32(plant.speed) != 0u);
        DPC_HALL_CHECK(output.control.duty.a >= 0.02f && output.control.duty.a <= 0.98f);
        const dpc_f32_t goal = (n < 8000u) ? 80.0f * (dpc_f32_t)n / 8000.0f : 80.0f;
        if (n % 20u == 0u)
        {
            dpc_mc_hall_slow_step_f32(&motor, goal);
        }
        dpc_m2_plant_step(&plant, &delay, input.bus, (n < 14000u) ? 0.03f : 0.15f, DPC_TEST_M1_TS);
        delay = output.control.duty;
    }
    DPC_HALL_CHECK(plant.speed > 65.0f && plant.speed < 95.0f);
    DPC_HALL_CHECK(plant.id > -0.75f && plant.id < 0.75f);
    return 0u;
}
