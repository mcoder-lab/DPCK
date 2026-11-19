/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m3_llc_eps_checks.c
 *  @brief DAB EPS 开关函数积分参考与 LLC 变频/轻载瞬态。
 */
#include "dpc_m3_full_checks.h"
#include "dpck.h"
#include "dpc_test_nonfinite_f32.h"
#include "L3/app/power/dcdc/dpc_dab_eps_f32.h"
#include "L3/app/power/dcdc/dpc_llc_f32.h"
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

/** 检查 50% 桥臂高低电平，输入为开关周期内有界相位。 */
static dpc_f32_t dpc_priv_leg(dpc_f32_t time, dpc_f32_t start)
{
    dpc_f32_t phase = time - start;
    if (phase < 0.0f)
    {
        phase += 1.0f;
    }
    return (phase < 0.5f) ? 1.0f : 0.0f;
}

/** 独立 128 点开关电压积分 + 漏感电流周期平均复原；不是生产控制器公式。 */
static dpc_f32_t dpc_priv_eps_power(const dpc_phase_shift_eps_out_f32_t *phase, dpc_f32_t vp, dpc_f32_t vs,
                                    dpc_f32_t *peak)
{
    dpc_f32_t current[128];
    dpc_f32_t bridge[128];
    dpc_f32_t i    = 0.0f;
    dpc_f32_t mean = 0.0f;
    for (uint32_t k = 0u; k < 128u; ++k)
    {
        const dpc_f32_t t         = ((dpc_f32_t)k + 0.5f) / 128.0f;
        const dpc_f32_t primary   = vp * (dpc_priv_leg(t, phase->primary_a) - dpc_priv_leg(t, phase->primary_b));
        const dpc_f32_t secondary = vs * (dpc_priv_leg(t, phase->secondary_a) - dpc_priv_leg(t, phase->secondary_b));
        /* 每点在中心求电流；该离散积分只用于独立 SIL 参考。 */
        const dpc_f32_t di = (primary - secondary) / (50000.0f * 0.00005f * 128.0f);
        current[k]         = i + 0.5f * di;
        bridge[k]          = secondary;
        mean += current[k];
        i += di;
    }
    mean /= 128.0f;
    dpc_f32_t transferred = 0.0f;
    *peak                 = 0.0f;
    for (uint32_t k = 0u; k < 128u; ++k)
    {
        const dpc_f32_t balanced = current[k] - mean;
        const dpc_f32_t abs_i    = (balanced < 0.0f) ? -balanced : balanced;
        if (abs_i > *peak)
        {
            *peak = abs_i;
        }
        transferred += bridge[k] * balanced;
    }
    return transferred / 128.0f;
}

static dpc_dab_eps_cfg_f32_t dpc_priv_eps_cfg(dpc_f32_t inner)
{
    dpc_dab_eps_cfg_f32_t cfg   = {0};
    cfg.voltage.ts              = 0.00005f;
    cfg.voltage.slew            = 350.0f;
    cfg.voltage.primary_min     = 30.0f;
    cfg.voltage.primary_max     = 60.0f;
    cfg.voltage.secondary_min   = 10.0f;
    cfg.voltage.secondary_trip  = 75.0f;
    cfg.voltage.current_trip    = 20.0f;
    cfg.voltage.phase_limit     = 0.2f;
    cfg.voltage.voltage.ts      = cfg.voltage.ts;
    cfg.voltage.voltage.kp      = 0.018f;
    cfg.voltage.voltage.ki      = 1.2f;
    cfg.voltage.voltage.out_min = -0.2f;
    cfg.voltage.voltage.out_max = 0.2f;
    cfg.inner                   = inner;
    return cfg;
}

uint32_t dpc_test_m3_eps(void)
{
    dpc_phase_shift_eps_out_f32_t waveform;
    dpc_phase_shift_eps_run_f32(0.125f, 0.0f, &waveform);
    DPC_M3_CHECK(waveform.primary_a >= 0.0f && waveform.primary_a <= 0.0f && waveform.primary_b > 0.49999f &&
                 waveform.primary_b < 0.50001f);
    DPC_M3_CHECK(waveform.secondary_a > 0.12499f && waveform.secondary_a < 0.12501f);
    DPC_M3_CHECK(waveform.secondary_b > 0.62499f && waveform.secondary_b < 0.62501f);
    dpc_phase_shift_eps_run_f32(-0.2f, 0.04f, &waveform);
    DPC_M3_CHECK(waveform.secondary_a > 0.839f && waveform.secondary_a < 0.841f);
    DPC_M3_CHECK(waveform.secondary_b > 0.259f && waveform.secondary_b < 0.261f);
    dpc_f32_t peak;
    dpc_phase_shift_eps_run_f32(0.12f, 0.0f, &waveform);
    const dpc_f32_t sps_power = dpc_priv_eps_power(&waveform, 48.0f, 48.0f, &peak);
    const dpc_f32_t predicted = 48.0f * 48.0f / (50000.0f * 0.00005f) * 0.12f * (1.0f - 0.24f);
    DPC_M3_CHECK(sps_power > 0.92f * predicted && sps_power < 1.08f * predicted);
    dpc_phase_shift_eps_run_f32(0.12f, 0.045f, &waveform);
    const dpc_f32_t eps_power = dpc_priv_eps_power(&waveform, 48.0f, 48.0f, &peak);
    DPC_M3_CHECK(eps_power > 0.0f && eps_power < sps_power);
    dpc_phase_shift_eps_run_f32(-0.12f, 0.045f, &waveform);
    const dpc_f32_t reverse_power = dpc_priv_eps_power(&waveform, 48.0f, 48.0f, &peak);
    DPC_M3_CHECK(reverse_power < 0.0f);
#if DPC_CFG_ENABLE_F64
    dpc_phase_shift_eps_out_f64_t f64_phase;
    dpc_phase_shift_eps_run_f64(-0.12, 0.045, &f64_phase);
    DPC_M3_CHECK(f64_phase.secondary_a > 0.924999 && f64_phase.secondary_a < 0.925001);
#endif
    dpc_dab_eps_f32_t     dab;
    dpc_dab_eps_out_f32_t out;
    dpc_dab_eps_cfg_f32_t cfg   = dpc_priv_eps_cfg(0.04f);
    dpc_dab_sps_in_f32_t  input = {48.0f, 34.0f, 0.0f, 48.0f, 1u, 1u, 1u};
    DPC_M3_CHECK(dpc_dab_eps_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_dab_eps_init_f32(&dab, NULL) == DPC_ERR_PARAM);
    cfg.inner = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_dab_eps_init_f32(&dab, &cfg) == DPC_ERR_PARAM);
    cfg.inner = 0.251f;
    DPC_M3_CHECK(dpc_dab_eps_init_f32(&dab, &cfg) == DPC_ERR_RANGE);
    cfg.inner = 0.04f;
    DPC_M3_CHECK(dpc_dab_eps_init_f32(&dab, &cfg) == DPC_OK);
    DPC_M3_CHECK(dpc_dab_eps_clear_f32(&dab) == DPC_OK);
    dpc_f32_t secondary      = 34.0f;
    dpc_f32_t previous_power = 0.0f;
    dpc_f32_t previous_peak  = 0.0f;
    uint32_t  reverse_seen   = 0u;
    for (uint32_t n = 0u; n < 26000u; ++n)
    {
        input.primary        = (n < 10000u) ? 48.0f : 44.0f;
        const dpc_f32_t load = (n < 8000u) ? 45.0f : 30.0f;
        input.reference      = (n < 19000u) ? 48.0f : 43.0f;
        input.secondary      = secondary;
        input.current        = previous_peak;
        dpc_dab_eps_fast_step_f32(&dab, &input, &out);
        if ((out.pwm_enable != 1u) || (out.faults != 0u))
        {
            return 100000u + n;
        }
        DPC_M3_CHECK(out.bridge.inner > 0.039f && out.bridge.inner < 0.041f);
        if (out.bridge.outer < -0.0001f)
        {
            reverse_seen = 1u;
        }
        /* 应用上一拍 EPS 开关物理平均功率，具有 PWM 更新延迟。 */
        secondary += cfg.voltage.ts * (previous_power / secondary - secondary / load) / 0.01f;
        previous_power = dpc_priv_eps_power(&out.bridge, input.primary, secondary, &previous_peak);
        DPC_M3_CHECK(dpc_isfinite_f32(secondary) != 0u && (secondary > 10.0f) && (secondary < 75.0f));
    }
    DPC_M3_CHECK(reverse_seen != 0u);
    DPC_M3_CHECK(secondary > 40.0f && secondary < 46.0f);
    DPC_M3_CHECK(dpc_dab_eps_clear_f32(&dab) == DPC_ERR_STATE);
    input.interlock_ok = 0u;
    dpc_dab_eps_fast_step_f32(&dab, &input, &out);
    DPC_M3_CHECK((out.faults & DPC_FAULT_INPUT) != 0u && out.pwm_enable == 0u);
    input.enable = 0u;
    dpc_dab_eps_fast_step_f32(&dab, &input, &out);
    DPC_M3_CHECK(dpc_dab_eps_clear_f32(&dab) == DPC_OK);

    /* 确认输入缺失/非法使能也必须要求重新观察到停机，不得直接清故障。 */
    dpc_dab_eps_fast_step_f32(&dab, NULL, &out);
    DPC_M3_CHECK((out.faults & DPC_FAULT_INPUT) && out.pwm_enable == 0u);
    DPC_M3_CHECK(dpc_dab_eps_clear_f32(&dab) == DPC_ERR_STATE);
    dpc_dab_eps_fast_step_f32(&dab, &input, &out);
    DPC_M3_CHECK(dpc_dab_eps_clear_f32(&dab) == DPC_OK);
    const dpc_dab_sps_in_f32_t base = {48.0f, 43.0f, 0.0f, 48.0f, 1u, 1u, 1u};
    dpc_dab_sps_in_f32_t       invalid[7];
    uint32_t expected[7] = {DPC_FAULT_INPUT,       DPC_FAULT_INPUT,       DPC_FAULT_BUS,  DPC_FAULT_BUS,
                            DPC_FAULT_OVERVOLTAGE, DPC_FAULT_OVERCURRENT, DPC_FAULT_INPUT};
    for (uint32_t n = 0u; n < 7u; ++n)
    {
        invalid[n] = base;
    }
    invalid[0].enable       = 2u;
    invalid[1].sample_valid = 0u;
    invalid[2].primary      = 1.0f;
    invalid[3].secondary    = 2.0f;
    invalid[4].secondary    = 80.0f;
    invalid[5].current      = -21.0f;
    invalid[6].reference    = DPC_TEST_NAN_F32;
    for (uint32_t n = 0u; n < 7u; ++n)
    {
        dpc_dab_eps_fast_step_f32(&dab, &base, &out);
        DPC_M3_CHECK(out.faults == 0u && out.pwm_enable == 1u);
        dpc_dab_eps_fast_step_f32(&dab, &invalid[n], &out);
        DPC_M3_CHECK(out.pwm_enable == 0u && ((out.faults & expected[n]) != 0u));
        dpc_dab_eps_fast_step_f32(&dab, &base, &out);
        DPC_M3_CHECK(out.pwm_enable == 0u && out.faults != 0u);
        DPC_M3_CHECK(dpc_dab_eps_clear_f32(&dab) == DPC_ERR_STATE);
        dpc_dab_sps_in_f32_t stopped = base;
        stopped.enable               = 0u;
        dpc_dab_eps_fast_step_f32(&dab, &stopped, &out);
        DPC_M3_CHECK(dpc_dab_eps_clear_f32(&dab) == DPC_OK);
    }
    return 0u;
}

static dpc_llc_cfg_f32_t dpc_priv_llc_cfg(void)
{
    dpc_llc_cfg_f32_t cfg  = {0};
    cfg.frequency.ts       = 5.0e-5f;
    cfg.frequency.initial  = 120000.0f;
    cfg.frequency.freq_min = 60000.0f;
    cfg.frequency.freq_max = 120000.0f;
    cfg.frequency.slew     = 3.0e7f;
    cfg.burst.enter_off    = 0.10f;
    cfg.burst.exit_on      = 0.20f;
    cfg.burst.min_on       = 5u;
    cfg.burst.min_off      = 5u;
    cfg.slew               = 500.0f;
    cfg.v_in_min           = 30.0f;
    cfg.v_in_max           = 60.0f;
    cfg.v_out_min          = 10.0f;
    cfg.v_out_trip         = 75.0f;
    cfg.current_trip       = 20.0f;
    cfg.inductive_floor    = 60000.0f;
    cfg.voltage.ts         = cfg.frequency.ts;
    cfg.voltage.kp         = 1600.0f;
    cfg.voltage.ki         = 15000.0f;
    cfg.voltage.out_min    = 0.0f;
    cfg.voltage.out_max    = 60000.0f;
    return cfg;
}

uint32_t dpc_test_m3_llc(void)
{
    dpc_llc_f32_t     llc;
    dpc_llc_cfg_f32_t cfg = dpc_priv_llc_cfg();
    dpc_llc_out_f32_t out;
    dpc_llc_in_f32_t  in = {48.0f, 36.0f, 0.0f, 48.0f, 0.6f, 1u, 1u, 1u};
    DPC_M3_CHECK(dpc_llc_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_llc_init_f32(&llc, NULL) == DPC_ERR_PARAM);
    cfg.inductive_floor = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_llc_init_f32(&llc, &cfg) == DPC_ERR_PARAM);
    cfg.inductive_floor = 62000.0f;
    DPC_M3_CHECK(dpc_llc_init_f32(&llc, &cfg) == DPC_ERR_RANGE);
    cfg = dpc_priv_llc_cfg();
    DPC_M3_CHECK(dpc_llc_init_f32(&llc, &cfg) == DPC_OK);
    DPC_M3_CHECK(dpc_llc_clear_f32(&llc) == DPC_OK);
    dpc_f32_t voltage            = 36.0f;
    dpc_f32_t previous_frequency = cfg.frequency.freq_max;
    dpc_f32_t previous_enable    = 0.0f;
    for (uint32_t n = 0u; n < 30000u; ++n)
    {
        const dpc_f32_t vin       = (n < 13000u) ? 48.0f : 44.0f;
        const dpc_f32_t ref       = (n < 22000u) ? 48.0f : 45.0f;
        const dpc_f32_t load_loss = (n < 8500u) ? 0.2f : 0.8f;
        in.vin                    = vin;
        in.vout                   = voltage;
        in.reference              = ref;
        dpc_llc_fast_step_f32(&llc, &in, &out);
        if ((out.faults != 0u) || ((n >= cfg.burst.min_off) && (out.pwm_enable != 1u)))
        {
            return 200000u + n;
        }
        if (out.pwm_enable != 0u)
        {
            DPC_M3_CHECK(out.duty > 0.49f && out.duty < 0.51f);
            DPC_M3_CHECK((out.frequency >= cfg.frequency.freq_min) && (out.frequency <= cfg.frequency.freq_max));
        }
        /* 独立单极点 FHA 增益近似 + 一拍延迟，位于感性安全频率侧。 */
        const dpc_f32_t gain   = 1.18f - (previous_frequency - 60000.0f) * 5.0e-6f;
        const dpc_f32_t target = previous_enable * (vin * gain - load_loss);
        voltage += cfg.frequency.ts * (target - voltage) / 0.01f;
        previous_frequency = (out.pwm_enable != 0u) ? out.frequency : cfg.frequency.freq_max;
        previous_enable    = (dpc_f32_t)out.pwm_enable;
        DPC_M3_CHECK(dpc_isfinite_f32(voltage) && voltage < 75.0f && voltage > 10.0f);
    }
    DPC_M3_CHECK(voltage > 43.0f && voltage < 47.0f);
    DPC_M3_CHECK(dpc_llc_clear_f32(&llc) == DPC_ERR_STATE);
    in.load_norm = 0.01f;
    for (uint32_t n = 0u; n < 8u; ++n)
    {
        dpc_llc_fast_step_f32(&llc, &in, &out);
    }
    DPC_M3_CHECK(out.pwm_enable == 0u && out.faults == 0u);
    in.load_norm = 0.65f;
    for (uint32_t n = 0u; n < 8u; ++n)
    {
        dpc_llc_fast_step_f32(&llc, &in, &out);
    }
    DPC_M3_CHECK(out.pwm_enable == 1u);
    in.resonant_i = 20.0f;
    dpc_llc_fast_step_f32(&llc, &in, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_OVERCURRENT));
    in.resonant_i = 0.0f;
    dpc_llc_fast_step_f32(&llc, &in, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u);
    in.enable = 0u;
    dpc_llc_fast_step_f32(&llc, &in, &out);
    DPC_M3_CHECK(dpc_llc_clear_f32(&llc) == DPC_OK);

    dpc_llc_fast_step_f32(&llc, NULL, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT));
    DPC_M3_CHECK(dpc_llc_clear_f32(&llc) == DPC_ERR_STATE);
    dpc_llc_fast_step_f32(&llc, &in, &out);
    DPC_M3_CHECK(dpc_llc_clear_f32(&llc) == DPC_OK);
    const dpc_llc_in_f32_t base = {48.0f, 45.0f, 0.0f, 48.0f, 0.65f, 1u, 1u, 1u};
    dpc_llc_in_f32_t       invalid[9];
    const uint32_t         expected[9] = {DPC_FAULT_INPUT,       DPC_FAULT_INPUT, DPC_FAULT_INPUT,
                                  DPC_FAULT_BUS,         DPC_FAULT_BUS,   DPC_FAULT_OVERVOLTAGE,
                                  DPC_FAULT_OVERCURRENT, DPC_FAULT_INPUT, DPC_FAULT_INPUT};
    for (uint32_t n = 0u; n < 9u; ++n)
    {
        invalid[n] = base;
    }
    invalid[0].enable       = 2u;
    invalid[1].sample_valid = 0u;
    invalid[2].interlock_ok = 0u;
    invalid[3].vin          = 20.0f;
    invalid[4].vout         = 5.0f;
    invalid[5].reference    = 80.0f;
    invalid[6].resonant_i   = -21.0f;
    invalid[7].load_norm    = 2.0f;
    invalid[8].reference    = DPC_TEST_NAN_F32;
    for (uint32_t n = 0u; n < 9u; ++n)
    {
        dpc_llc_fast_step_f32(&llc, &base, &out);
        DPC_M3_CHECK(out.faults == 0u);
        dpc_llc_fast_step_f32(&llc, &invalid[n], &out);
        DPC_M3_CHECK(out.pwm_enable == 0u && ((out.faults & expected[n]) != 0u));
        dpc_llc_fast_step_f32(&llc, &base, &out);
        DPC_M3_CHECK(out.pwm_enable == 0u);
        DPC_M3_CHECK(dpc_llc_clear_f32(&llc) == DPC_ERR_STATE);
        dpc_llc_in_f32_t stopped = base;
        stopped.enable           = 0u;
        dpc_llc_fast_step_f32(&llc, &stopped, &out);
        DPC_M3_CHECK(dpc_llc_clear_f32(&llc) == DPC_OK);
    }
    return 0u;
}
