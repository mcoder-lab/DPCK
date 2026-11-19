/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m3_dab_checks.c
 *  @brief M3 SPS/PFM/FRA 数值验证及 DAB 双向功率平均模型。
 */
#include "dpc_m3_dab_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpck.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

#define DPC_M3_CHECK(cond)                                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static dpc_dab_sps_cfg_f32_t dpc_m3_cfg(void)
{
    dpc_dab_sps_cfg_f32_t cfg = {0};
    cfg.ts                    = 0.00005f;
    cfg.slew                  = 350.0f;
    cfg.primary_min           = 30.0f;
    cfg.primary_max           = 60.0f;
    cfg.secondary_min         = 10.0f;
    cfg.secondary_trip        = 70.0f;
    cfg.current_trip          = 15.0f;
    cfg.phase_limit           = 0.2f;
    cfg.voltage.ts            = cfg.ts;
    cfg.voltage.kp            = 0.018f;
    cfg.voltage.ki            = 1.2f;
    cfg.voltage.out_min       = -0.2f;
    cfg.voltage.out_max       = 0.2f;
    return cfg;
}

uint32_t dpc_test_m3_modulation(void)
{
    dpc_phase_shift_out_f32_t bridge;
    dpc_phase_shift_run_f32(0.125f, &bridge);
    DPC_M3_CHECK(bridge.secondary > 0.12499f && bridge.secondary < 0.12501f);
    DPC_M3_CHECK(bridge.duty > 0.49999f && bridge.duty < 0.50001f);
    dpc_phase_shift_run_f32(-0.125f, &bridge);
    DPC_M3_CHECK(bridge.secondary > 0.87499f && bridge.secondary < 0.87501f);
    DPC_M3_CHECK(bridge.shift < -0.12499f);
    dpc_phase_shift_run_f32(0.0f, &bridge);
    DPC_M3_CHECK(bridge.secondary >= 0.0f && bridge.secondary <= 0.0f);

    dpc_pfm_f32_t     pfm;
    dpc_pfm_cfg_f32_t cfg = {0.00005f, 50000.0f, 30000.0f, 80000.0f, 1.0e7f};
    DPC_M3_CHECK(dpc_pfm_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_pfm_init_f32(&pfm, NULL) == DPC_ERR_PARAM);
    cfg.initial = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_pfm_init_f32(&pfm, &cfg) == DPC_ERR_PARAM);
    cfg.initial = 50000.0f;
    cfg.slew    = 0.0f;
    DPC_M3_CHECK(dpc_pfm_init_f32(&pfm, &cfg) == DPC_ERR_RANGE);
    cfg.slew = 1.0e7f;
    DPC_M3_CHECK(dpc_pfm_init_f32(&pfm, &cfg) == DPC_OK);
    DPC_M3_CHECK(dpc_pfm_run_f32(&pfm, 70000.0f) > 50499.0f);
    for (uint32_t n = 0u; n < 70u; ++n)
    {
        (void)dpc_pfm_run_f32(&pfm, 70000.0f);
    }
    DPC_M3_CHECK(pfm.frequency > 69999.0f && pfm.frequency < 70001.0f);
    for (uint32_t n = 0u; n < 160u; ++n)
    {
        (void)dpc_pfm_run_f32(&pfm, 0.0f);
    }
    DPC_M3_CHECK(pfm.frequency >= 30000.0f && pfm.frequency <= 30001.0f);
    for (uint32_t n = 0u; n < 160u; ++n)
    {
        (void)dpc_pfm_run_f32(&pfm, 90000.0f);
    }
    DPC_M3_CHECK(pfm.frequency > 79999.0f && pfm.frequency <= 80000.0f);
    dpc_interleave_f32_t interleave;
    DPC_M3_CHECK(dpc_interleave_init_f32(NULL, 4u) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_interleave_init_f32(&interleave, 1u) == DPC_ERR_RANGE);
    DPC_M3_CHECK(dpc_interleave_init_f32(&interleave, 17u) == DPC_ERR_RANGE);
    DPC_M3_CHECK(dpc_interleave_init_f32(&interleave, 4u) == DPC_OK);
    DPC_M3_CHECK(dpc_interleave_phase_f32(&interleave, 0u, 0.9f) > 0.899f);
    DPC_M3_CHECK(dpc_interleave_phase_f32(&interleave, 1u, 0.9f) > 0.149f);
    DPC_M3_CHECK(dpc_interleave_phase_f32(&interleave, 1u, 0.9f) < 0.151f);
    DPC_M3_CHECK(dpc_interleave_phase_f32(&interleave, 2u, 0.9f) > 0.399f);
    DPC_M3_CHECK(dpc_interleave_phase_f32(&interleave, 3u, 0.9f) < 0.651f);

    dpc_burst_f32_t     burst;
    dpc_burst_cfg_f32_t burst_cfg = {0.15f, 0.25f, 3u, 2u};
    DPC_M3_CHECK(dpc_burst_init_f32(NULL, &burst_cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_burst_init_f32(&burst, NULL) == DPC_ERR_PARAM);
    burst_cfg.enter_off = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_burst_init_f32(&burst, &burst_cfg) == DPC_ERR_PARAM);
    burst_cfg.enter_off = 0.25f;
    DPC_M3_CHECK(dpc_burst_init_f32(&burst, &burst_cfg) == DPC_ERR_RANGE);
    burst_cfg.enter_off = 0.15f;
    burst_cfg.min_off   = 0u;
    DPC_M3_CHECK(dpc_burst_init_f32(&burst, &burst_cfg) == DPC_ERR_RANGE);
    burst_cfg.min_off = 2u;
    DPC_M3_CHECK(dpc_burst_init_f32(&burst, &burst_cfg) == DPC_OK);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.5f, 1u) == 0u);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.5f, 1u) == 1u);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.05f, 1u) == 1u);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.05f, 1u) == 1u);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.05f, 1u) == 0u);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.20f, 1u) == 0u);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.20f, 1u) == 0u);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.5f, 1u) == 1u);
    for (uint32_t n = 0u; n < 10000u; ++n)
    {
        DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.5f, 1u) == 1u);
    }
    DPC_M3_CHECK(burst.dwell == burst.min_on);
    DPC_M3_CHECK(dpc_burst_run_f32(&burst, 0.5f, 0u) == 0u);
    DPC_M3_CHECK(burst.dwell == 0u);
#if DPC_CFG_ENABLE_F64
    dpc_interleave_f64_t      interleave64;
    dpc_burst_f64_t           burst64;
    const dpc_burst_cfg_f64_t cfg64 = {0.15, 0.25, 3u, 2u};
    DPC_M3_CHECK(dpc_interleave_init_f64(&interleave64, 4u) == DPC_OK);
    DPC_M3_CHECK(dpc_interleave_phase_f64(&interleave64, 3u, 0.5) > 0.249999);
    DPC_M3_CHECK(dpc_burst_init_f64(&burst64, &cfg64) == DPC_OK);
    DPC_M3_CHECK(dpc_burst_run_f64(&burst64, 0.5, 1u) == 0u);
    DPC_M3_CHECK(dpc_burst_run_f64(&burst64, 0.5, 1u) == 1u);
#endif
    return 0u;
}

uint32_t dpc_test_m3_fra(void)
{
    dpc_fra_f32_t        fra;
    dpc_fra_result_f32_t result;
    dpc_fra_cfg_f32_t    cfg = {2.0f, 64u, 64u};
    DPC_M3_CHECK(dpc_fra_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_fra_init_f32(&fra, NULL) == DPC_ERR_PARAM);
    cfg.amplitude = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_fra_init_f32(&fra, &cfg) == DPC_ERR_PARAM);
    cfg.amplitude = 0.0f;
    DPC_M3_CHECK(dpc_fra_init_f32(&fra, &cfg) == DPC_ERR_RANGE);
    cfg.amplitude         = 2.0f;
    cfg.samples_per_cycle = 4u;
    DPC_M3_CHECK(dpc_fra_init_f32(&fra, &cfg) == DPC_ERR_RANGE);
    cfg.samples_per_cycle = 64u;
    cfg.cycles            = 0u;
    DPC_M3_CHECK(dpc_fra_init_f32(&fra, &cfg) == DPC_ERR_RANGE);
    cfg.cycles = 64u;
    DPC_M3_CHECK(dpc_fra_init_f32(&fra, &cfg) == DPC_OK);
    DPC_M3_CHECK(dpc_fra_finish_f32(&fra, &result) == DPC_ERR_STATE);
    for (uint32_t n = 0u; n < 4096u; ++n)
    {
        const dpc_f32_t injected = dpc_fra_injection_f32(&fra);
        const dpc_f32_t measured = 2.0f * injected - fra.cosine + 3.0f;
        const uint32_t  done     = dpc_fra_sample_f32(&fra, measured);
        DPC_M3_CHECK(done == ((n == 4095u) ? 1u : 0u));
    }
    DPC_M3_CHECK(dpc_fra_sample_f32(&fra, 0.0f) == 1u);
    DPC_M3_CHECK(dpc_fra_finish_f32(&fra, &result) == DPC_OK);
    DPC_M3_CHECK(result.real > 1.985f && result.real < 2.015f);
    DPC_M3_CHECK(result.imag < -0.485f && result.imag > -0.515f);
#if DPC_CFG_ENABLE_F64
    dpc_fra_f64_t        fra64;
    dpc_fra_cfg_f64_t    cfg64 = {2.0, 64u, 64u};
    dpc_fra_result_f64_t result64;
    DPC_M3_CHECK(dpc_fra_init_f64(&fra64, &cfg64) == DPC_OK);
    for (uint32_t n = 0u; n < 4096u; ++n)
    {
        const dpc_f64_t measured = 2.0 * dpc_fra_injection_f64(&fra64) - fra64.cosine + 3.0;
        (void)dpc_fra_sample_f64(&fra64, measured);
    }
    DPC_M3_CHECK(dpc_fra_finish_f64(&fra64, &result64) == DPC_OK);
    DPC_M3_CHECK(result64.real > 1.999999 && result64.real < 2.000001);
    DPC_M3_CHECK(result64.imag > -0.500001 && result64.imag < -0.499999);
#endif
    /* 不采用 FRA 内部角度直接拼装理论值：使用独立一阶离散对象
     * y[n]=0.85*y[n-1]+0.15*x[n-1]，参考传函 H=(1-a)/(z-a)。
     * Ω=2π/64 时理论复增益约为 0.709696-j0.479130。
     */
    cfg.amplitude         = 1.0f;
    cfg.samples_per_cycle = 64u;
    cfg.cycles            = 64u;
    DPC_M3_CHECK(dpc_fra_init_f32(&fra, &cfg) == DPC_OK);
    dpc_f32_t response = 0.0f;
    dpc_f32_t previous = 0.0f;
    for (uint32_t n = 0u; n < 4096u; ++n)
    {
        response = 0.85f * response + 0.15f * previous;
        previous = dpc_fra_injection_f32(&fra);
        (void)dpc_fra_sample_f32(&fra, response);
    }
    DPC_M3_CHECK(dpc_fra_finish_f32(&fra, &result) == DPC_OK);
    DPC_M3_CHECK(result.real > 0.699f && result.real < 0.720f);
    DPC_M3_CHECK(result.imag > -0.490f && result.imag < -0.468f);

    /* 满容量下验证无持续振荡幅值漂移、计数溢出和错误终止。 */
    cfg.samples_per_cycle = 4096u;
    cfg.cycles            = 256u;
    DPC_M3_CHECK(dpc_fra_init_f32(&fra, &cfg) == DPC_OK);
    for (uint32_t n = 0u; n < 1048576u; ++n)
    {
        const dpc_f32_t current = dpc_fra_injection_f32(&fra);
        (void)dpc_fra_sample_f32(&fra, current);
    }
    DPC_M3_CHECK(dpc_fra_finish_f32(&fra, &result) == DPC_OK);
    DPC_M3_CHECK(result.real > 0.99f && result.real < 1.01f);
    DPC_M3_CHECK(result.imag > -0.015f && result.imag < 0.015f);
    return 0u;
}

#define DPC_DAB_CFG_BAD(field, value, error_code)                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
        dpc_dab_sps_cfg_f32_t trial = dpc_m3_cfg();                                                                    \
        trial.field                 = (value);                                                                         \
        DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &trial) == (error_code));                                              \
        DPC_M3_CHECK(dab.ready == 0u);                                                                                 \
    }                                                                                                                  \
    while (0)

#define DPC_DAB_INPUT_BAD(field, value, fault_code)                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        dpc_dab_sps_in_f32_t trial = valid;                                                                            \
        trial.field                = (value);                                                                          \
        DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &cfg) == DPC_OK);                                                      \
        dpc_dab_sps_fast_step_f32(&dab, &trial, &out);                                                                 \
        DPC_M3_CHECK(out.pwm_enable == 0u && (out.faults & (fault_code)) != 0u);                                       \
        dpc_dab_sps_fast_step_f32(&dab, &valid, &out);                                                                 \
        DPC_M3_CHECK(out.pwm_enable == 0u);                                                                            \
        trial.enable = 0u;                                                                                             \
        dpc_dab_sps_fast_step_f32(&dab, &trial, &out);                                                                 \
        DPC_M3_CHECK(dpc_dab_sps_clear_f32(&dab) == DPC_OK);                                                           \
    }                                                                                                                  \
    while (0)

/** @brief 双向 DAB 初始化的短路分支与软件故障不能自动解除。 */
static uint32_t dpc_m3_dab_invalid_matrix(void)
{
    const dpc_dab_sps_cfg_f32_t cfg   = dpc_m3_cfg();
    const dpc_dab_sps_in_f32_t  valid = {48.0f, 36.0f, 0.0f, 48.0f, 1u, 1u, 1u};
    dpc_dab_sps_f32_t           dab;
    dpc_dab_sps_out_f32_t       out;
    DPC_DAB_CFG_BAD(ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_DAB_CFG_BAD(slew, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_DAB_CFG_BAD(primary_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_DAB_CFG_BAD(primary_max, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_DAB_CFG_BAD(secondary_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_DAB_CFG_BAD(secondary_trip, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_DAB_CFG_BAD(current_trip, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_DAB_CFG_BAD(phase_limit, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_DAB_CFG_BAD(ts, 0.0000001f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(ts, 0.02f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(slew, 0.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(slew, 1000001.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(primary_min, 0.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(primary_max, 29.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(primary_max, 1000001.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(secondary_min, 0.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(secondary_trip, 9.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(secondary_trip, 1000001.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(current_trip, 0.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(current_trip, 1000001.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(phase_limit, 0.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(phase_limit, 0.251f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(voltage.ts, 0.00002f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(voltage.ts, 0.0001f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(voltage.out_min, 0.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(voltage.out_min, -0.21f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(voltage.out_max, 0.0f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(voltage.out_max, 0.21f, DPC_ERR_RANGE);
    DPC_DAB_CFG_BAD(voltage.kp, -1.0f, DPC_ERR_RANGE);
    DPC_DAB_INPUT_BAD(sample_valid, 0u, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(sample_valid, 2u, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(interlock_ok, 0u, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(interlock_ok, 2u, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(enable, 2u, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(primary, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(secondary, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(current, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(reference, DPC_TEST_NAN_F32, DPC_FAULT_INPUT);
    DPC_DAB_INPUT_BAD(primary, 29.0f, DPC_FAULT_BUS);
    DPC_DAB_INPUT_BAD(primary, 61.0f, DPC_FAULT_BUS);
    DPC_DAB_INPUT_BAD(secondary, 9.0f, DPC_FAULT_BUS);
    DPC_DAB_INPUT_BAD(secondary, 70.0f, DPC_FAULT_OVERVOLTAGE);
    DPC_DAB_INPUT_BAD(reference, 70.0f, DPC_FAULT_OVERVOLTAGE);
    DPC_DAB_INPUT_BAD(current, 15.0f, DPC_FAULT_OVERCURRENT);
    DPC_DAB_INPUT_BAD(current, -15.0f, DPC_FAULT_OVERCURRENT);
    DPC_DAB_INPUT_BAD(reference, 9.0f, DPC_FAULT_INPUT);
    dpc_dab_sps_fast_step_f32(NULL, &valid, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u && out.faults == DPC_FAULT_INPUT);
    DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &cfg) == DPC_OK);
    dpc_dab_sps_fast_step_f32(&dab, NULL, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u && out.faults == DPC_FAULT_INPUT);
    DPC_M3_CHECK(dpc_dab_sps_clear_f32(NULL) == DPC_ERR_STATE);
    DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &cfg) == DPC_OK);
    dpc_dab_sps_fast_step_f32(&dab, &valid, NULL);
    return 0u;
}

uint32_t dpc_test_m3_dab_contracts(void)
{
    dpc_dab_sps_f32_t     dab;
    dpc_dab_sps_out_f32_t out;
    dpc_dab_sps_cfg_f32_t cfg = dpc_m3_cfg();
    dpc_dab_sps_in_f32_t  in  = {48.0f, 36.0f, 0.0f, 48.0f, 1u, 1u, 1u};
    DPC_M3_CHECK(dpc_dab_sps_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, NULL) == DPC_ERR_PARAM);
    cfg.phase_limit = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &cfg) == DPC_ERR_PARAM);
    cfg             = dpc_m3_cfg();
    cfg.phase_limit = 0.3f;
    DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &cfg) == DPC_ERR_RANGE);
    cfg            = dpc_m3_cfg();
    cfg.voltage.ts = 0.0001f;
    DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &cfg) == DPC_ERR_RANGE);
    cfg = dpc_m3_cfg();
    DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &cfg) == DPC_OK);
    DPC_M3_CHECK(dpc_dab_sps_clear_f32(&dab) == DPC_OK);
    dpc_dab_sps_fast_step_f32(&dab, &in, &out);
    DPC_M3_CHECK(out.pwm_enable == 1u && out.faults == 0u);
    DPC_M3_CHECK(out.phase.duty > 0.49f && out.phase.duty < 0.51f);
    DPC_M3_CHECK(dpc_dab_sps_clear_f32(&dab) == DPC_ERR_STATE);
    in.interlock_ok = 0u;
    dpc_dab_sps_fast_step_f32(&dab, &in, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT) != 0u);
    in.interlock_ok = 1u;
    dpc_dab_sps_fast_step_f32(&dab, &in, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u);
    in.enable = 0u;
    dpc_dab_sps_fast_step_f32(&dab, &in, &out);
    DPC_M3_CHECK(dpc_dab_sps_clear_f32(&dab) == DPC_OK);
    in.enable  = 1u;
    in.current = 15.0f;
    dpc_dab_sps_fast_step_f32(&dab, &in, &out);
    DPC_M3_CHECK((out.faults & DPC_FAULT_OVERCURRENT) != 0u);
    in.current = 0.0f;
    in.enable  = 0u;
    dpc_dab_sps_fast_step_f32(&dab, &in, &out);
    DPC_M3_CHECK(dpc_dab_sps_clear_f32(&dab) == DPC_OK);
    in.enable    = 1u;
    in.secondary = 70.0f;
    dpc_dab_sps_fast_step_f32(&dab, &in, &out);
    DPC_M3_CHECK((out.faults & DPC_FAULT_OVERVOLTAGE) != 0u);
    DPC_M3_CHECK(dpc_m3_dab_invalid_matrix() == 0u);
    return 0u;
}

uint32_t dpc_test_m3_dab_sil(void)
{
    const dpc_dab_sps_cfg_f32_t cfg = dpc_m3_cfg();
    dpc_dab_sps_f32_t           dab;
    dpc_dab_sps_out_f32_t       out;
    dpc_f32_t                   secondary     = 34.0f;
    dpc_f32_t                   delayed_phase = 0.0f;
    uint32_t                    reverse       = 0u;
    DPC_M3_CHECK(dpc_dab_sps_init_f32(&dab, &cfg) == DPC_OK);
    for (uint32_t n = 0u; n < 26000u; ++n)
    {
        const dpc_f32_t primary   = (n < 10000u) ? 48.0f : 44.0f;
        const dpc_f32_t load      = (n < 8000u) ? 45.0f : 30.0f;
        const dpc_f32_t ref       = (n < 19000u) ? 48.0f : 43.0f;
        const dpc_f32_t magnitude = (delayed_phase < 0.0f) ? -delayed_phase : delayed_phase;
        /* 独立 SPS 理想传输律：P=n*V1*V2/(f*L)*d*(1-2|d|)；
         * 取 n=1、f=50 kHz、L=50 µH，端口电流 P/V2 与 V2 抵消。
         * 是平均模型，未模拟磁芯、ZVS、桥臂死区、器件电流尖峰。
         */
        const dpc_f32_t      dc_current = primary * 0.4f * delayed_phase * (1.0f - 2.0f * magnitude);
        dpc_dab_sps_in_f32_t input      = {primary, secondary, dc_current, ref, 1u, 1u, 1u};
        dpc_dab_sps_fast_step_f32(&dab, &input, &out);
        if ((out.faults != 0u) || (out.pwm_enable != 1u))
        {
            return 100000u + n;
        }
        DPC_M3_CHECK(out.phase.shift >= -cfg.phase_limit && out.phase.shift <= cfg.phase_limit);
        if (out.phase.shift < -0.0001f)
        {
            reverse = 1u;
        }
        /* 先作用上一拍相位，再由 PI 产生下一拍命令。 */
        secondary += cfg.ts * (dc_current - secondary / load) / 0.01f;
        delayed_phase = out.phase.shift;
        DPC_M3_CHECK(dpc_isfinite_f32(secondary) != 0u);
    }
    DPC_M3_CHECK(reverse == 1u);
    DPC_M3_CHECK(secondary > 41.0f && secondary < 45.0f);
    return 0u;
}
