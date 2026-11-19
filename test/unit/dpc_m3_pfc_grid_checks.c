/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m3_pfc_grid_checks.c
 *  @brief 无桥 PFC 过零/电流谐波及三相并网 dq 独立平均电感模型。
 */
#include "dpc_m3_full_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "L3/app/power/pfc/dpc_totem_pfc_f32.h"
#include "L3/app/power/dcac/dpc_grid_tie_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_trig_f32.h"
#include "L0/core/dpc_math_backend.h"

#define DPC_M3_CHECK(cond)                                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static dpc_totem_pfc_cfg_f32_t dpc_priv_totem_cfg(void)
{
    dpc_totem_pfc_cfg_f32_t cfg  = {0};
    cfg.boost.ts                 = 5.0e-5f;
    cfg.boost.ac_peak            = 325.0f;
    cfg.boost.ac_limit           = 365.0f;
    cfg.boost.bus_min            = 100.0f;
    cfg.boost.bus_trip           = 475.0f;
    cfg.boost.current_trip       = 30.0f;
    cfg.boost.duty_max           = 0.95f;
    cfg.boost.zero_band          = 5.0f;
    cfg.boost.slew               = 1000.0f;
    cfg.boost.voltage_div        = 20u;
    cfg.boost.grid.srf.ts        = cfg.boost.ts;
    cfg.boost.grid.srf.kp        = 90.0f;
    cfg.boost.grid.srf.ki        = 2000.0f;
    cfg.boost.grid.srf.omega_nom = 314.15926536f;
    cfg.boost.grid.srf.omega_min = 251.32741229f;
    cfg.boost.grid.srf.omega_max = 376.99111843f;
    cfg.boost.grid.k             = 1.414213562f;
    cfg.boost.grid.input_scale   = 1.0f / 325.0f;
    cfg.boost.voltage.kp         = 0.02f;
    cfg.boost.voltage.ki         = 3.0f;
    cfg.boost.voltage.ts         = 0.001f;
    cfg.boost.voltage.out_min    = 0.0f;
    cfg.boost.voltage.out_max    = 15.0f;
    cfg.boost.current.kp         = 0.08f;
    cfg.boost.current.ki         = 100.0f;
    cfg.boost.current.ts         = cfg.boost.ts;
    cfg.boost.current.out_min    = -0.5f;
    cfg.boost.current.out_max    = 0.5f;
    cfg.polarity_band            = 12.0f;
    cfg.reversal_current         = 0.25f;
    cfg.blank_samples            = 4u;
    return cfg;
}

uint32_t dpc_test_m3_totem_pfc(void)
{
    dpc_totem_pfc_f32_t     pfc;
    dpc_totem_pfc_out_f32_t out;
    dpc_totem_pfc_cfg_f32_t cfg = dpc_priv_totem_cfg();
    DPC_M3_CHECK(dpc_totem_pfc_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_totem_pfc_init_f32(&pfc, NULL) == DPC_ERR_PARAM);
    cfg.polarity_band = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_totem_pfc_init_f32(&pfc, &cfg) == DPC_ERR_PARAM);
    cfg               = dpc_priv_totem_cfg();
    cfg.blank_samples = 0u;
    DPC_M3_CHECK(dpc_totem_pfc_init_f32(&pfc, &cfg) == DPC_ERR_RANGE);
    cfg = dpc_priv_totem_cfg();
    DPC_M3_CHECK(dpc_totem_pfc_init_f32(&pfc, &cfg) == DPC_OK);
    dpc_totem_pfc_in_f32_t in = {120.0f, 380.0f, 2.0f, 400.0f, 1u, 1u, 1u, 1u};
    DPC_M3_CHECK(dpc_totem_pfc_clear_f32(&pfc) == DPC_OK);
    for (uint32_t n = 0u; n < cfg.blank_samples; ++n)
    {
        dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
        DPC_M3_CHECK(out.hf_enable == 0u && out.blanking == 1u);
    }
    dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
    DPC_M3_CHECK(out.hf_enable == 1u && out.lf_positive == 1u && out.lf_negative == 0u);
    in.vac       = -120.0f;
    in.il_signed = -2.0f;
    for (uint32_t n = 0u; n < cfg.blank_samples; ++n)
    {
        dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
        DPC_M3_CHECK(out.hf_enable == 0u && out.blanking == 1u);
    }
    dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
    DPC_M3_CHECK(out.hf_enable == 1u && out.lf_positive == 0u && out.lf_negative == 1u);
    in.il_signed = 2.0f;
    dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
    DPC_M3_CHECK(out.hf_enable == 0u && (out.faults & DPC_FAULT_INPUT));
    in.il_signed = -2.0f;
    dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
    DPC_M3_CHECK(out.hf_enable == 0u);
    in.enable = 0u;
    dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
    DPC_M3_CHECK(dpc_totem_pfc_clear_f32(&pfc) == DPC_OK);
    in.enable       = 1u;
    in.interlock_ok = 0u;
    dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
    DPC_M3_CHECK(out.hf_enable == 0u && out.faults != 0u);
    in.enable = 0u;
    dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
    DPC_M3_CHECK(dpc_totem_pfc_clear_f32(&pfc) == DPC_OK);

    /* 独立平均 Boost 电感/母线方程，一拍 PWM 作用延迟。 */
    dpc_f32_t voltage       = 380.0f;
    dpc_f32_t current       = 0.0f;
    dpc_f32_t previous_duty = 0.0f;
    dpc_f32_t phase         = 0.0f;
    dpc_f32_t sum_v2        = 0.0f;
    dpc_f32_t sum_i2        = 0.0f;
    dpc_f32_t sum_vi        = 0.0f;
    dpc_f32_t sum_cos       = 0.0f;
    dpc_f32_t sum_sin       = 0.0f;
    dpc_f32_t sum_bus       = 0.0f;
    uint32_t  positive      = 0u;
    uint32_t  negative      = 0u;
    uint32_t  blanked       = 0u;
    for (uint32_t n = 0u; n < 60000u; ++n)
    {
        dpc_sincos_f32_t trig;
        dpc_trig_sincos_f32(phase, &trig);
        const dpc_f32_t vac       = 325.0f * trig.sin;
        const dpc_f32_t magnitude = (vac < 0.0f) ? -vac : vac;
        const dpc_f32_t signed_i  = (vac < 0.0f) ? -current : current;
        const dpc_f32_t load      = (n < 25000u) ? 250.0f : 180.0f;
        in                        = (dpc_totem_pfc_in_f32_t){vac, voltage, signed_i, 400.0f, 1u, 1u, 1u, 1u};
        dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
        if (out.faults != 0u)
        {
            return 100000u + n;
        }
        DPC_M3_CHECK((out.lf_positive & out.lf_negative) == 0u);
        DPC_M3_CHECK((out.hf_enable == 0u) || (out.lf_positive != 0u || out.lf_negative != 0u));
        DPC_M3_CHECK(out.duty >= 0.0f && out.duty <= cfg.boost.duty_max);
        if (out.lf_positive != 0u)
        {
            ++positive;
        }
        if (out.lf_negative != 0u)
        {
            ++negative;
        }
        if (out.blanking != 0u)
        {
            ++blanked;
        }
        const dpc_f32_t conducting = 1.0f - previous_duty;
        current += cfg.boost.ts / 0.002f * (magnitude - conducting * voltage);
        current = (current > 0.0f) ? current : 0.0f;
        voltage += cfg.boost.ts / 0.001f * (conducting * current - voltage / load);
        previous_duty = (out.hf_enable != 0u) ? out.duty : 0.0f;
        if (n >= 56000u)
        {
            sum_v2 += vac * vac;
            sum_i2 += signed_i * signed_i;
            sum_vi += vac * signed_i;
            sum_cos += signed_i * trig.cos;
            sum_sin += signed_i * trig.sin;
            sum_bus += voltage;
        }
        phase += DPC_M_TWO_PI_F32 * 50.0f * cfg.boost.ts;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
        DPC_M3_CHECK(dpc_isfinite_f32(current) && dpc_isfinite_f32(voltage));
    }
    const dpc_f32_t pf          = sum_vi / dpc_port_sqrt_f32(sum_v2 * sum_i2);
    const dpc_f32_t fundamental = 2.0f * (sum_cos * sum_cos + sum_sin * sum_sin) / (4000.0f * 4000.0f);
    const dpc_f32_t thd2        = sum_i2 / (4000.0f * fundamental) - 1.0f;
    DPC_M3_CHECK((sum_bus / 4000.0f > 380.0f) && (sum_bus / 4000.0f < 418.0f));
    DPC_M3_CHECK(pf > 0.95f && thd2 < 0.15f && thd2 > -0.05f);
    DPC_M3_CHECK(positive > 100u && negative > 100u && blanked > 20u);
    dpc_totem_pfc_fast_step_f32(&pfc, NULL, &out);
    DPC_M3_CHECK(out.hf_enable == 0u && (out.faults & DPC_FAULT_INPUT));
    DPC_M3_CHECK(dpc_totem_pfc_clear_f32(&pfc) == DPC_ERR_STATE);
    in.enable = 0u;
    dpc_totem_pfc_fast_step_f32(&pfc, &in, &out);
    DPC_M3_CHECK(dpc_totem_pfc_clear_f32(&pfc) == DPC_OK);

    const dpc_totem_pfc_in_f32_t base = {120.0f, 380.0f, 2.0f, 400.0f, 1u, 1u, 1u, 1u};
    dpc_totem_pfc_in_f32_t       invalid[12];
    const uint32_t expected[12] = {DPC_FAULT_INPUT, DPC_FAULT_INPUT, DPC_FAULT_INPUT,       DPC_FAULT_INPUT,
                                   DPC_FAULT_BUS,   DPC_FAULT_BUS,   DPC_FAULT_OVERVOLTAGE, DPC_FAULT_OVERCURRENT,
                                   DPC_FAULT_INPUT, DPC_FAULT_INPUT, DPC_FAULT_OVERVOLTAGE, DPC_FAULT_BUS};
    for (uint32_t n = 0u; n < 12u; ++n)
    {
        invalid[n] = base;
    }
    invalid[0].enable       = 2u;
    invalid[1].sample_valid = 0u;
    invalid[2].grid_valid   = 0u;
    invalid[3].interlock_ok = 0u;
    invalid[4].vac          = 400.0f;
    invalid[5].vbus         = 50.0f;
    invalid[6].vbus         = 480.0f;
    invalid[7].il_signed    = 31.0f;
    invalid[8].il_signed    = -2.0f;
    invalid[9].vac          = DPC_TEST_NAN_F32;
    invalid[10].vbus_ref    = 480.0f;
    invalid[11].vbus_ref    = 50.0f;
    for (uint32_t n = 0u; n < 12u; ++n)
    {
        dpc_totem_pfc_fast_step_f32(&pfc, &base, &out);
        DPC_M3_CHECK(out.faults == 0u);
        dpc_totem_pfc_fast_step_f32(&pfc, &invalid[n], &out);
        DPC_M3_CHECK(out.hf_enable == 0u && ((out.faults & expected[n]) != 0u));
        DPC_M3_CHECK(out.lf_positive == 0u && out.lf_negative == 0u);
        DPC_M3_CHECK(dpc_totem_pfc_clear_f32(&pfc) == DPC_ERR_STATE);
        dpc_totem_pfc_in_f32_t stopped = base;
        stopped.enable                 = 0u;
        dpc_totem_pfc_fast_step_f32(&pfc, &stopped, &out);
        DPC_M3_CHECK(dpc_totem_pfc_clear_f32(&pfc) == DPC_OK);
    }
    return 0u;
}

static dpc_grid_tie_cfg_f32_t dpc_priv_grid_cfg(void)
{
    dpc_grid_tie_cfg_f32_t cfg = {0};
    cfg.ts                     = 5.0e-5f;
    cfg.grid_nominal           = 120.0f;
    cfg.grid_min               = 72.0f;
    cfg.grid_max               = 150.0f;
    cfg.bus_min                = 300.0f;
    cfg.bus_trip               = 500.0f;
    cfg.current_trip           = 25.0f;
    cfg.current_limit          = 15.0f;
    cfg.reference_slew         = 1200.0f;
    cfg.filter_l               = 0.006f;
    cfg.active_damping         = 0.5f;
    cfg.ride_reactive          = 0.10f;
    cfg.duty_guard             = 0.02f;
    cfg.lock_tol               = 0.08f;
    cfg.lock_samples           = 60u;
    cfg.pll.ts                 = cfg.ts;
    cfg.pll.kp                 = 90.0f;
    cfg.pll.ki                 = 2000.0f;
    cfg.pll.omega_nom          = 314.15926536f;
    cfg.pll.omega_min          = 251.32741229f;
    cfg.pll.omega_max          = 376.99111843f;
    cfg.d.ts                   = cfg.ts;
    cfg.d.kp                   = 8.0f;
    cfg.d.ki                   = 220.0f;
    cfg.d.out_min              = -100.0f;
    cfg.d.out_max              = 100.0f;
    cfg.q                      = cfg.d;
    return cfg;
}

uint32_t dpc_test_m3_grid_tie(void)
{
    dpc_grid_tie_f32_t     grid;
    dpc_grid_tie_out_f32_t out;
    dpc_grid_tie_cfg_f32_t cfg = dpc_priv_grid_cfg();
    DPC_M3_CHECK(dpc_grid_tie_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_grid_tie_init_f32(&grid, NULL) == DPC_ERR_PARAM);
    cfg.grid_nominal = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_grid_tie_init_f32(&grid, &cfg) == DPC_ERR_PARAM);
    cfg          = dpc_priv_grid_cfg();
    cfg.grid_max = 115.0f;
    DPC_M3_CHECK(dpc_grid_tie_init_f32(&grid, &cfg) == DPC_ERR_RANGE);
    cfg = dpc_priv_grid_cfg();
    DPC_M3_CHECK(dpc_grid_tie_init_f32(&grid, &cfg) == DPC_OK);
    DPC_M3_CHECK(dpc_grid_tie_clear_f32(&grid) == DPC_OK);
    dpc_grid_tie_in_f32_t in = {0};
    in.vbus                  = 400.0f;
    in.sample_valid          = 1u;
    in.grid_valid            = 1u;
    in.interlock_ok          = 1u;
    in.enable                = 1u;
    dpc_ab_f32_t current_ab  = {0};
    dpc_f32_t    phase       = 0.0f;
    uint32_t     normal      = 0u;
    uint32_t     lvrt        = 0u;
    uint32_t     hvrt        = 0u;
    uint32_t     active      = 0u;
    for (uint32_t n = 0u; n < 42000u; ++n)
    {
        dpc_sincos_f32_t trig;
        dpc_trig_sincos_f32(phase, &trig);
        dpc_f32_t peak = 120.0f;
        if ((n >= 22000u) && (n < 27000u))
        {
            peak = 100.0f;
        }
        else if ((n >= 28000u) && (n < 33000u))
        {
            peak = 140.0f;
        }
        const dpc_ab_f32_t grid_ab = {peak * trig.cos, peak * trig.sin};
        dpc_clarke_inv_f32(&grid_ab, &in.grid_v);
        dpc_clarke_inv_f32(&current_ab, &in.current);
        in.capacitor_i = (dpc_abc_f32_t){0};
        in.id_ref      = (n < 16000u) ? 5.0f : 8.0f;
        in.iq_ref      = ((n >= 17000u) && (n < 22000u)) ? 2.0f : 0.0f;
        if (n >= 35000u)
        {
            in.id_ref = 6.0f;
        }
        dpc_grid_tie_fast_step_f32(&grid, &in, &out);
        if (out.faults != 0u)
        {
            return 200000u + n;
        }
        DPC_M3_CHECK(out.duty.a >= 0.0f && out.duty.a <= 1.0f);
        if (out.pwm_enable != 0u)
        {
            dpc_abc_f32_t requested = {(out.duty.a - 0.5f) * in.vbus, (out.duty.b - 0.5f) * in.vbus,
                                       (out.duty.c - 0.5f) * in.vbus};
            dpc_ab_f32_t  vinv;
            dpc_clarke_f32(&requested, &vinv);
            current_ab.alpha += cfg.ts * (vinv.alpha - grid_ab.alpha - 0.15f * current_ab.alpha) / cfg.filter_l;
            current_ab.beta += cfg.ts * (vinv.beta - grid_ab.beta - 0.15f * current_ab.beta) / cfg.filter_l;
            ++active;
            if (out.ride_mode == 1u)
            {
                ++lvrt;
            }
            else if (out.ride_mode == 2u)
            {
                ++hvrt;
            }
            else
            {
                ++normal;
            }
        }
        else
        {
            current_ab = (dpc_ab_f32_t){0};
        }
        phase += DPC_M_TWO_PI_F32 * 50.0f * cfg.ts;
        if (phase >= DPC_M_TWO_PI_F32)
        {
            phase -= DPC_M_TWO_PI_F32;
        }
        DPC_M3_CHECK(dpc_isfinite_f32(current_ab.alpha) && dpc_isfinite_f32(current_ab.beta));
    }
    DPC_M3_CHECK(active > 20000u && normal > 12000u && lvrt > 1000u && hvrt > 1000u);
    DPC_M3_CHECK(out.locked == 1u && out.pwm_enable == 1u);
    DPC_M3_CHECK(out.current.d > 5.3f && out.current.d < 6.7f);
    DPC_M3_CHECK(out.current.q > -0.7f && out.current.q < 0.7f);
    DPC_M3_CHECK(out.active_p > 700.0f);
    DPC_M3_CHECK(dpc_grid_tie_clear_f32(&grid) == DPC_ERR_STATE);
    in.grid_valid = 0u;
    dpc_grid_tie_fast_step_f32(&grid, &in, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT));
    in.grid_valid = 1u;
    dpc_grid_tie_fast_step_f32(&grid, &in, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u);
    in.enable = 0u;
    dpc_grid_tie_fast_step_f32(&grid, &in, &out);
    DPC_M3_CHECK(dpc_grid_tie_clear_f32(&grid) == DPC_OK);
    in.enable = 1u;
    in.vbus   = 510.0f;
    dpc_grid_tie_fast_step_f32(&grid, &in, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_BUS));
    in.enable = 0u;
    dpc_grid_tie_fast_step_f32(&grid, &in, &out);
    DPC_M3_CHECK(dpc_grid_tie_clear_f32(&grid) == DPC_OK);
    dpc_grid_tie_fast_step_f32(&grid, NULL, &out);
    DPC_M3_CHECK(out.pwm_enable == 0u && (out.faults & DPC_FAULT_INPUT));
    DPC_M3_CHECK(dpc_grid_tie_clear_f32(&grid) == DPC_ERR_STATE);
    dpc_grid_tie_fast_step_f32(&grid, &in, &out);
    DPC_M3_CHECK(dpc_grid_tie_clear_f32(&grid) == DPC_OK);

    dpc_grid_tie_in_f32_t base = {0};
    base.grid_v                = (dpc_abc_f32_t){120.0f, -60.0f, -60.0f};
    base.vbus                  = 400.0f;
    base.id_ref                = 6.0f;
    base.sample_valid          = 1u;
    base.grid_valid            = 1u;
    base.interlock_ok          = 1u;
    base.enable                = 1u;
    dpc_grid_tie_in_f32_t invalid[15];
    const uint32_t expected[15] = {DPC_FAULT_INPUT, DPC_FAULT_INPUT,       DPC_FAULT_INPUT,       DPC_FAULT_INPUT,
                                   DPC_FAULT_BUS,   DPC_FAULT_BUS,         DPC_FAULT_OVERCURRENT, DPC_FAULT_OVERCURRENT,
                                   DPC_FAULT_INPUT, DPC_FAULT_BUS,         DPC_FAULT_OVERVOLTAGE, DPC_FAULT_INPUT,
                                   DPC_FAULT_BUS,   DPC_FAULT_OVERCURRENT, DPC_FAULT_INPUT};
    for (uint32_t n = 0u; n < 15u; ++n)
    {
        invalid[n] = base;
    }
    invalid[0].enable        = 2u;
    invalid[1].sample_valid  = 0u;
    invalid[2].grid_valid    = 0u;
    invalid[3].interlock_ok  = 0u;
    invalid[4].vbus          = 250.0f;
    invalid[5].vbus          = 510.0f;
    invalid[6].current.a     = 25.0f;
    invalid[7].capacitor_i.b = 26.0f;
    invalid[8].id_ref        = 20.0f;
    invalid[9].grid_v        = (dpc_abc_f32_t){0};
    invalid[10].grid_v       = (dpc_abc_f32_t){200.0f, -100.0f, -100.0f};
    invalid[11].grid_v.a     = DPC_TEST_NAN_F32;
    invalid[12].grid_v.a     = 2000.0f;
    invalid[13].current.b    = -25.0f;
    invalid[14].iq_ref       = -20.0f;
    for (uint32_t n = 0u; n < 15u; ++n)
    {
        dpc_grid_tie_fast_step_f32(&grid, &base, &out);
        DPC_M3_CHECK(out.faults == 0u);
        dpc_grid_tie_fast_step_f32(&grid, &invalid[n], &out);
        DPC_M3_CHECK(out.pwm_enable == 0u && ((out.faults & expected[n]) != 0u));
        DPC_M3_CHECK(dpc_grid_tie_clear_f32(&grid) == DPC_ERR_STATE);
        dpc_grid_tie_fast_step_f32(&grid, &base, &out);
        DPC_M3_CHECK(out.pwm_enable == 0u);
        dpc_grid_tie_in_f32_t stopped = base;
        stopped.enable                = 0u;
        dpc_grid_tie_fast_step_f32(&grid, &stopped, &out);
        DPC_M3_CHECK(dpc_grid_tie_clear_f32(&grid) == DPC_OK);
    }
    return 0u;
}
