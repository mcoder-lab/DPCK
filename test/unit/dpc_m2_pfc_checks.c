/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m2_pfc_checks.c
 *  @brief 桥式 Boost PFC 参数、故障锁存与平均模型闭环。
 */
#include "dpc_m2_pfc_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "L3/app/power/pfc/dpc_boost_pfc_f32.h"
#include "L1/math/dpc_trig_f32.h"
#include "L0/core/dpc_finite.h"

#define DPC_PFC_CHECK(condition)                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static dpc_boost_pfc_cfg_f32_t dpc_pfc_fixture(void)
{
    dpc_boost_pfc_cfg_f32_t cfg = {0};
    cfg.ts                      = 5.0e-5f;
    cfg.ac_peak                 = 325.0f;
    cfg.ac_limit                = 365.0f;
    cfg.bus_min                 = 100.0f;
    cfg.bus_trip                = 475.0f;
    cfg.current_trip            = 30.0f;
    cfg.duty_max                = 0.95f;
    cfg.zero_band               = 5.0f;
    cfg.slew                    = 1000.0f;
    cfg.voltage_div             = 20u;
    cfg.grid.srf.ts             = cfg.ts;
    cfg.grid.srf.kp             = 90.0f;
    cfg.grid.srf.ki             = 2000.0f;
    cfg.grid.srf.omega_nom      = 314.15926536f;
    cfg.grid.srf.omega_min      = 251.32741229f;
    cfg.grid.srf.omega_max      = 376.99111843f;
    cfg.grid.k                  = 1.414213562f;
    cfg.grid.input_scale        = 1.0f / 325.0f;
    cfg.voltage.kp              = 0.02f;
    cfg.voltage.ki              = 3.0f;
    cfg.voltage.ts              = 0.001f;
    cfg.voltage.out_min         = 0.0f;
    cfg.voltage.out_max         = 15.0f;
    cfg.current.kp              = 0.08f;
    cfg.current.ki              = 100.0f;
    cfg.current.ts              = cfg.ts;
    cfg.current.out_min         = -0.5f;
    cfg.current.out_max         = 0.5f;
    return cfg;
}

#define DPC_PFC_CFG_BAD(field, value)                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        dpc_boost_pfc_cfg_f32_t trial = dpc_pfc_fixture();                                                             \
        trial.field                   = (value);                                                                       \
        if (dpc_boost_pfc_init_f32(&pfc, &trial) != DPC_ERR_RANGE)                                                     \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

#define DPC_PFC_INPUT_BAD(field, value, fault_bit)                                                                     \
    do                                                                                                                 \
    {                                                                                                                  \
        dpc_boost_pfc_in_f32_t trial = valid;                                                                          \
        trial.field                  = (value);                                                                        \
        if (dpc_boost_pfc_init_f32(&pfc, &cfg) != DPC_OK)                                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
        dpc_boost_pfc_fast_step_f32(&pfc, &trial, &out);                                                               \
        if ((out.pwm_enable != 0u) || ((out.faults & (fault_bit)) == 0u))                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

/** @brief 错误配置和输入的逐分支故障矩阵，不允许非法配置使能 PWM。 */
static uint32_t dpc_m2_pfc_matrix(void)
{
    dpc_boost_pfc_f32_t           pfc;
    dpc_boost_pfc_out_f32_t       out;
    const dpc_boost_pfc_cfg_f32_t cfg   = dpc_pfc_fixture();
    const dpc_boost_pfc_in_f32_t  valid = {100.0f, 380.0f, 1.0f, 400.0f, 1u, 1u, 1u};
    DPC_PFC_CFG_BAD(ts, 0.0f);
    DPC_PFC_CFG_BAD(ts, 0.002f);
    DPC_PFC_CFG_BAD(ac_peak, 0.5f);
    DPC_PFC_CFG_BAD(ac_peak, 1501.0f);
    DPC_PFC_CFG_BAD(ac_limit, 325.0f);
    DPC_PFC_CFG_BAD(ac_limit, 2001.0f);
    DPC_PFC_CFG_BAD(bus_min, 0.0f);
    DPC_PFC_CFG_BAD(bus_trip, 99.0f);
    DPC_PFC_CFG_BAD(bus_trip, 3001.0f);
    DPC_PFC_CFG_BAD(current_trip, 0.0f);
    DPC_PFC_CFG_BAD(current_trip, 1001.0f);
    DPC_PFC_CFG_BAD(duty_max, 0.0f);
    DPC_PFC_CFG_BAD(duty_max, 0.98f);
    DPC_PFC_CFG_BAD(zero_band, -1.0f);
    DPC_PFC_CFG_BAD(zero_band, 40.0f);
    DPC_PFC_CFG_BAD(voltage_div, 0u);
    DPC_PFC_CFG_BAD(voltage_div, 1001u);
    DPC_PFC_CFG_BAD(grid.srf.ts, 0.0001f);
    DPC_PFC_CFG_BAD(current.ts, 0.0001f);
    DPC_PFC_CFG_BAD(voltage.ts, 0.0002f);
    DPC_PFC_CFG_BAD(voltage.out_min, 0.1f);
    DPC_PFC_CFG_BAD(voltage.out_min, -0.1f);
    DPC_PFC_CFG_BAD(voltage.out_max, 40.0f);
    DPC_PFC_CFG_BAD(current.out_min, 0.01f);
    DPC_PFC_CFG_BAD(current.out_max, -0.01f);
    DPC_PFC_CFG_BAD(current.out_min, -0.96f);
    DPC_PFC_CFG_BAD(current.out_max, 0.96f);
    DPC_PFC_CFG_BAD(grid.k, 0.0f);
    DPC_PFC_CFG_BAD(voltage.ki, -1.0f);
    DPC_PFC_CFG_BAD(current.kp, -1.0f);
    DPC_PFC_CFG_BAD(slew, 0.0f);
    DPC_PFC_CFG_BAD(slew, DPC_TEST_NAN_F32);
    DPC_PFC_INPUT_BAD(sample_valid, 0u, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(sample_valid, 2u, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(grid_valid, 0u, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(grid_valid, 2u, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(enable, 2u, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(vac, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(vbus, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(il, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(vbus_ref, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_PFC_INPUT_BAD(vac, 400.0f, DPC_FAULT_BUS);
    DPC_PFC_INPUT_BAD(vbus, 40.0f, DPC_FAULT_BUS);
    DPC_PFC_INPUT_BAD(vbus, 480.0f, DPC_FAULT_OVERVOLTAGE);
    DPC_PFC_INPUT_BAD(vbus_ref, 480.0f, DPC_FAULT_OVERVOLTAGE);
    DPC_PFC_INPUT_BAD(il, -0.1f, DPC_FAULT_OVERCURRENT);
    DPC_PFC_INPUT_BAD(il, 31.0f, DPC_FAULT_OVERCURRENT);
    DPC_PFC_INPUT_BAD(vbus_ref, 100.0f, DPC_FAULT_BUS);
    DPC_PFC_INPUT_BAD(vbus, 102.0f, DPC_FAULT_BUS);
    dpc_boost_pfc_fast_step_f32(NULL, &valid, &out);
    DPC_PFC_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT) != 0u);
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(&pfc, &cfg) == DPC_OK);
    dpc_boost_pfc_fast_step_f32(&pfc, NULL, &out);
    DPC_PFC_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT) != 0u);
    DPC_PFC_CHECK(dpc_boost_pfc_clear_f32(NULL) == DPC_ERR_PARAM);
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(&pfc, &cfg) == DPC_OK);
    dpc_boost_pfc_fast_step_f32(&pfc, &valid, NULL);
    dpc_boost_pfc_in_f32_t zero = valid;
    zero.vac                    = 0.0f;
    dpc_boost_pfc_fast_step_f32(&pfc, &zero, &out);
    DPC_PFC_CHECK(out.pwm_enable == 0u && out.faults == 0u);
    return 0u;
}

uint32_t dpc_test_m2_pfc_contracts(void)
{
    dpc_boost_pfc_f32_t     pfc;
    dpc_boost_pfc_cfg_f32_t cfg   = dpc_pfc_fixture();
    dpc_boost_pfc_in_f32_t  input = {100.0f, 380.0f, 1.0f, 400.0f, 1u, 1u, 1u};
    dpc_boost_pfc_out_f32_t output;
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(&pfc, NULL) == DPC_ERR_PARAM);
    cfg.bus_trip = DPC_TEST_NAN_F32;
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(&pfc, &cfg) == DPC_ERR_RANGE);
    cfg             = dpc_pfc_fixture();
    cfg.voltage_div = 0u;
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(&pfc, &cfg) == DPC_ERR_RANGE);
    cfg            = dpc_pfc_fixture();
    cfg.current.ts = 0.0001f;
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(&pfc, &cfg) == DPC_ERR_RANGE);
    cfg = dpc_pfc_fixture();
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(&pfc, &cfg) == DPC_OK);
    DPC_PFC_CHECK(dpc_boost_pfc_clear_f32(&pfc) == DPC_OK);
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK(output.pwm_enable == 1u);
    DPC_PFC_CHECK(output.duty >= 0.0f && output.duty <= cfg.duty_max);
    DPC_PFC_CHECK(dpc_boost_pfc_clear_f32(&pfc) == DPC_ERR_STATE);

    input.vac = DPC_TEST_INF_F32;
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK(output.pwm_enable == 0u);
    DPC_PFC_CHECK((output.faults & DPC_FAULT_INPUT) != 0u);
    input = (dpc_boost_pfc_in_f32_t){100.0f, 380.0f, 1.0f, 400.0f, 1u, 1u, 1u};
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK(output.pwm_enable == 0u);
    input.enable = 0u;
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK(dpc_boost_pfc_clear_f32(&pfc) == DPC_OK);
    input.grid_valid = 0u;
    input.enable     = 1u;
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK(output.pwm_enable == 0u);
    DPC_PFC_CHECK((output.faults & DPC_FAULT_INPUT) != 0u);
    input.enable = 0u;
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK(dpc_boost_pfc_clear_f32(&pfc) == DPC_OK);

    input = (dpc_boost_pfc_in_f32_t){100.0f, 480.0f, 1.0f, 400.0f, 1u, 1u, 1u};
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK((output.faults & DPC_FAULT_OVERVOLTAGE) != 0u);
    input.enable = 0u;
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK(dpc_boost_pfc_clear_f32(&pfc) == DPC_OK);
    input = (dpc_boost_pfc_in_f32_t){100.0f, 380.0f, 31.0f, 400.0f, 1u, 1u, 1u};
    dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
    DPC_PFC_CHECK((output.faults & DPC_FAULT_OVERCURRENT) != 0u);
    DPC_PFC_CHECK(dpc_m2_pfc_matrix() == 0u);
    return 0u;
}

uint32_t dpc_test_m2_pfc_sil(void)
{
    const dpc_boost_pfc_cfg_f32_t cfg = dpc_pfc_fixture();
    dpc_boost_pfc_f32_t           pfc;
    DPC_PFC_CHECK(dpc_boost_pfc_init_f32(&pfc, &cfg) == DPC_OK);
    const dpc_f32_t inductance    = 0.002f;
    const dpc_f32_t capacitance   = 0.001f;
    dpc_f32_t       voltage       = 380.0f;
    dpc_f32_t       current       = 0.0f;
    dpc_f32_t       duty_previous = 0.0f;
    dpc_f32_t       phase         = 0.0f;
    dpc_f32_t       accum_v2      = 0.0f;
    dpc_f32_t       accum_i2      = 0.0f;
    dpc_f32_t       accum_vi      = 0.0f;
    dpc_f32_t       accum_cos     = 0.0f;
    dpc_f32_t       accum_sin     = 0.0f;
    dpc_f32_t       accum_bus     = 0.0f;
    for (uint32_t n = 0u; n < 60000u; ++n)
    {
        dpc_sincos_f32_t trig;
        dpc_trig_sincos_f32(phase, &trig);
        const dpc_f32_t              vac     = 325.0f * trig.sin;
        const dpc_f32_t              vac_abs = (vac < 0.0f) ? -vac : vac;
        const dpc_f32_t              grid_i  = (vac < 0.0f) ? -current : current;
        const dpc_f32_t              load    = (n < 25000u) ? 250.0f : 180.0f;
        const dpc_boost_pfc_in_f32_t input   = {vac, voltage, current, 400.0f, 1u, 1u, 1u};
        dpc_boost_pfc_out_f32_t      output;
        dpc_boost_pfc_fast_step_f32(&pfc, &input, &output);
        DPC_PFC_CHECK(output.faults == 0u);
        DPC_PFC_CHECK((output.duty >= 0.0f) && (output.duty <= cfg.duty_max));
        DPC_PFC_CHECK(dpc_isfinite_f32(voltage) != 0u && dpc_isfinite_f32(current) != 0u);
        const dpc_f32_t conducting = 1.0f - duty_previous;
        /* 同拍 ADC 与下一拍 PWM 的更新延时；无切换细节的平均模型。 */
        current += cfg.ts / inductance * (vac_abs - conducting * voltage);
        current = (current >= 0.0f) ? current : 0.0f;
        voltage += cfg.ts / capacitance * (conducting * current - voltage / load);
        duty_previous = (output.pwm_enable != 0u) ? output.duty : 0.0f;
        if (n >= 56000u)
        {
            accum_v2 += vac * vac;
            accum_i2 += grid_i * grid_i;
            accum_vi += vac * grid_i;
            accum_cos += grid_i * trig.cos;
            accum_sin += grid_i * trig.sin;
            accum_bus += voltage;
        }
        phase += DPC_M_TWO_PI_F32 * 50.0f * cfg.ts;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
    }
    const dpc_f32_t count         = 4000.0f;
    const dpc_f32_t pf            = accum_vi / dpc_port_sqrt_f32(accum_v2 * accum_i2);
    const dpc_f32_t i_fund_square = 2.0f * (accum_cos * accum_cos + accum_sin * accum_sin) / (count * count);
    const dpc_f32_t thd_square    = accum_i2 / (count * i_fund_square) - 1.0f;
    DPC_PFC_CHECK((accum_bus / count > 389.0f) && (accum_bus / count < 411.0f));
    DPC_PFC_CHECK(pf > 0.985f);
    DPC_PFC_CHECK(thd_square < 0.025f);
    DPC_PFC_CHECK(thd_square > -0.025f);
    return 0u;
}
