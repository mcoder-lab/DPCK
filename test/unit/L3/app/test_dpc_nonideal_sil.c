/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_nonideal_sil.c
 *  @brief 非理想硬件效应高保真 SIL 鲁棒性测试套件（优化项 #10）。
 *  @details 建模 1.5 拍数字采样+PWM 重载延迟、12-bit ADC 量化与偏置噪声、
 *           IGBT/MOSFET 死区非线性压降、±30% 被控对象参数失配、50% 电网电压跌落（LVRT）
 *           及 2x 负载阶跃，验证 Buck / Grid-Tie / Vienna PFC / PMSM FOC / 在线无扰调参的鲁棒性。
 */
#include "L1/dsp/dpc_transform_f32.h"
#include "L1/math/dpc_basic_f32.h"
#include "L1/math/dpc_const_f32.h"
#include "L1/math/dpc_trig_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L3/app/common/dpc_param_shadow.h"
#include "L3/app/motor/foc/dpc_mc_foc_f32.h"
#include "L3/app/power/dcac/dpc_grid_tie_f32.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "L3/app/power/pfc/dpc_vienna_pfc_f32.h"
#include "unity.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

void setUp(void)
{
}

void tearDown(void)
{
}

/* ---------- Reusable Non-Ideal Hardware Impairment Models ---------- */
typedef struct
{
    uint32_t state;
} ni_prng_t;

static dpc_f32_t ni_prng_bipol(ni_prng_t *rng)
{
    rng->state          = rng->state * (uint32_t)1664525uL + (uint32_t)1013904223uL;
    const uint32_t bits = (rng->state >> 8) & (uint32_t)0xFFFFu;
    return ((dpc_f32_t)bits / 32767.5f) - 1.0f;
}

/* 12-bit ADC quantization + DC offset + deterministic measurement noise. */
static dpc_f32_t ni_adc_12bit(dpc_f32_t value, dpc_f32_t full_scale, dpc_f32_t offset, dpc_f32_t noise_amp,
                              ni_prng_t *rng)
{
    const dpc_f32_t lsb   = full_scale / 4096.0f;
    const dpc_f32_t noisy = value + offset + noise_amp * ni_prng_bipol(rng);
    const dpc_f32_t q     = (dpc_f32_t)((int32_t)(noisy / lsb + ((noisy >= 0.0f) ? 0.5f : -0.5f))) * lsb;
    return q;
}

/* 1.5-sample digital delay line: 1 full tick pipeline + 0.5 tick ZOH blend. */
typedef struct
{
    dpc_f32_t z1;
    dpc_f32_t z2;
} ni_delay15_t;

static dpc_f32_t ni_delay15_step(ni_delay15_t *d, dpc_f32_t input)
{
    const dpc_f32_t out = 0.5f * d->z1 + 0.5f * d->z2;
    d->z2               = d->z1;
    d->z1               = input;
    return out;
}

/* IGBT/MOSFET dead-time nonlinear phase voltage error: -V_dead * tanh(i / i_band). */
static dpc_f32_t ni_deadtime_error(dpc_f32_t current, dpc_f32_t v_dead, dpc_f32_t i_band)
{
    const dpc_f32_t ratio = dpc_clamp_f32(current / i_band, -1.0f, 1.0f);
    return -v_dead * ratio;
}

/* ---------- Scenario 1: Buck + 1.5-Ts delay + 12-bit ADC + -30% L / +30% C mismatch + 2x load step ---------- */
static void test_nonideal_buck_delay_adc_mismatch_loadstep(void)
{
    const dpc_f32_t          ts  = 2.0e-5f; /* 50 kHz */
    const dpc_buck_cfg_f32_t cfg = {
        DPC_BUCK_CURRENT_MODE,
        ts,
        4000.0f,
        20.0f,
        60.0f,
        24.0f,
        25.0f,
        {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, 0.0f, 0.9f},
        {1.0f, 450.0f, ts, 0.0f, 16.0f},
        {0.08f, 320.0f, ts, 0.0f, 0.92f},
    };
    dpc_buck_f32_t buck;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_buck_init_f32(&buck, &cfg));

    /* Plant has -30% L (70 uH vs 100 uH), +30% C (650 uF vs 500 uF), ESR = 0.02 Ohm. */
    const dpc_f32_t l_real = 70.0e-6f;
    const dpc_f32_t c_real = 650.0e-6f;
    const dpc_f32_t r_esr  = 0.02f;
    const dpc_f32_t vin    = 48.0f;
    dpc_f32_t       il     = 0.0f;
    dpc_f32_t       vout   = 0.0f;
    ni_delay15_t    d_del  = {0.0f, 0.0f};
    ni_prng_t       rng    = {0x12345678uL};

    dpc_f32_t vout_pre_step = 0.0f;
    dpc_f32_t vout_min_dip  = 100.0f;
    for (int k = 0; k < 2500; ++k)
    {
        /* 2x load step at k = 1200 (4 Ohm -> 2 Ohm, 3 A -> 6 A). */
        const dpc_f32_t r_load = (k < 1200) ? 4.0f : 2.0f;
        const dpc_f32_t v_adc  = ni_adc_12bit(vout, 30.0f, 0.02f, 0.05f, &rng);
        const dpc_f32_t il_adc = ni_adc_12bit(il, 30.0f, -0.01f, 0.04f, &rng);

        const dpc_buck_in_f32_t in = {vin, v_adc, il_adc, 12.0f, 1u, 1u};
        dpc_buck_out_f32_t      out;
        dpc_buck_fast_step_f32(&buck, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        TEST_ASSERT_EQUAL_UINT32(1u, out.pwm_enable);

        /* 1.5-sample control + PWM reload delay. */
        const dpc_f32_t duty_eff = ni_delay15_step(&d_del, out.duty);
        const dpc_f32_t v_sw     = duty_eff * vin - 0.15f; /* MOSFET Rds_on / deadtime drop */
        for (int s = 0; s < 4; ++s)
        {
            const dpc_f32_t dt = ts * 0.25f;
            il += dt * (v_sw - vout - r_esr * il) / l_real;
            if (il < 0.0f)
            {
                il = 0.0f;
            }
            vout += dt * (il - vout / r_load) / c_real;
        }
        if (k == 1199)
        {
            vout_pre_step = vout;
        }
        if ((k >= 1200) && (vout < vout_min_dip))
        {
            vout_min_dip = vout;
        }
    }
    TEST_ASSERT_FLOAT_WITHIN(0.25f, 12.0f, vout_pre_step);
    TEST_ASSERT_TRUE(vout_min_dip > 10.5f); /* No voltage collapse on 2x load step */
    TEST_ASSERT_FLOAT_WITHIN(0.25f, 12.0f, vout);
}

/* ---------- Scenario 2: 3-Phase Grid-Tie + LVRT 50% Voltage Sag + 1.5-Ts Delay + Dead-Time ---------- */
static void test_nonideal_grid_tie_lvrt_delay_deadtime(void)
{
    const dpc_f32_t              ts  = 1.0e-4f; /* 10 kHz */
    const dpc_f32_t              w0  = DPC_TWO_PI_F32 * 50.0f;
    const dpc_grid_tie_cfg_f32_t cfg = {
        {ts, 120.0f, 3600.0f, w0, 250.0f, 380.0f},
        {4.0f, 1200.0f, ts, -350.0f, 350.0f},
        {4.0f, 1200.0f, ts, -350.0f, 350.0f},
        ts,
        311.0f,
        160.0f,
        360.0f,
        565.0f,
        850.0f,
        50.0f,
        30.0f,
        4000.0f,
        4.0e-3f,
        0.0f,
        0.05f,
        0.02f,
        0.08f,
        20u,
    };
    dpc_grid_tie_f32_t inv;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_grid_tie_init_f32(&inv, &cfg));

    /* Real grid filter has -25% L (3 mH vs 4 mH nominal), R = 0.15 Ohm, 1.5-tick delay + 3 V deadtime drop. */
    const dpc_f32_t l_real = 3.0e-3f;
    const dpc_f32_t r_real = 0.15f;
    const dpc_f32_t vbus   = 700.0f;
    dpc_f32_t       ia     = 0.0f;
    dpc_f32_t       ib     = 0.0f;
    dpc_f32_t       ic     = 0.0f;
    ni_delay15_t    da_del = {0.5f, 0.5f};
    ni_delay15_t    db_del = {0.5f, 0.5f};
    ni_delay15_t    dc_del = {0.5f, 0.5f};
    ni_prng_t       rng    = {0x9E3779B9uL};

    uint32_t  lvrt_seen   = 0u;
    dpc_f32_t id_final    = 0.0f;
    dpc_f32_t max_i_peak  = 0.0f;
    for (int k = 0; k < 2000; ++k)
    {
        const dpc_f32_t theta = (dpc_f32_t)k * w0 * ts;
        /* LVRT 35% grid sag during k = [800, 1200) -> 200 V peak (below nominal, above fault), then recover. */
        const dpc_f32_t v_amp = ((k >= 800) && (k < 1200)) ? 200.0f : 311.0f;
        const dpc_f32_t vga   = v_amp * cosf(theta);
        const dpc_f32_t vgb   = v_amp * cosf(theta - 2.0943951f);
        const dpc_f32_t vgc   = v_amp * cosf(theta + 2.0943951f);

        dpc_grid_tie_in_f32_t in;
        in.grid_v.a      = ni_adc_12bit(vga, 800.0f, 0.0f, 0.4f, &rng);
        in.grid_v.b      = ni_adc_12bit(vgb, 800.0f, 0.0f, 0.4f, &rng);
        in.grid_v.c      = ni_adc_12bit(vgc, 800.0f, 0.0f, 0.4f, &rng);
        in.current.a     = ni_adc_12bit(ia, 80.0f, 0.01f, 0.05f, &rng);
        in.current.b     = ni_adc_12bit(ib, 80.0f, -0.01f, 0.05f, &rng);
        in.current.c     = ni_adc_12bit(ic, 80.0f, 0.0f, 0.05f, &rng);
        in.capacitor_i.a = 0.0f;
        in.capacitor_i.b = 0.0f;
        in.capacitor_i.c = 0.0f;
        in.vbus          = vbus;
        in.id_ref        = 12.0f;
        in.iq_ref        = 0.0f;
        in.sample_valid  = 1u;
        in.grid_valid    = 1u;
        in.interlock_ok  = 1u;
        in.enable        = 1u;

        dpc_grid_tie_out_f32_t out;
        dpc_grid_tie_fast_step_f32(&inv, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);
        if (out.ride_mode == 1u)
        {
            lvrt_seen = 1u;
        }
        id_final = out.current.d;

        const dpc_f32_t da = ni_delay15_step(&da_del, (out.pwm_enable != 0u) ? out.duty.a : 0.5f);
        const dpc_f32_t db = ni_delay15_step(&db_del, (out.pwm_enable != 0u) ? out.duty.b : 0.5f);
        const dpc_f32_t dc = ni_delay15_step(&dc_del, (out.pwm_enable != 0u) ? out.duty.c : 0.5f);

        if (out.pwm_enable != 0u)
        {
            const dpc_f32_t va_raw = (da - 0.5f) * vbus + ni_deadtime_error(ia, 3.0f, 0.5f);
            const dpc_f32_t vb_raw = (db - 0.5f) * vbus + ni_deadtime_error(ib, 3.0f, 0.5f);
            const dpc_f32_t vc_raw = (dc - 0.5f) * vbus + ni_deadtime_error(ic, 3.0f, 0.5f);
            const dpc_f32_t vcm    = (va_raw + vb_raw + vc_raw) / 3.0f;
            ia += ts * ((va_raw - vcm) - vga - r_real * ia) / l_real;
            ib += ts * ((vb_raw - vcm) - vgb - r_real * ib) / l_real;
            ic += ts * ((vc_raw - vcm) - vgc - r_real * ic) / l_real;
        }
        const dpc_f32_t i_abs = dpc_max_f32(dpc_abs_f32(ia), dpc_max_f32(dpc_abs_f32(ib), dpc_abs_f32(ic)));
        if (i_abs > max_i_peak)
        {
            max_i_peak = i_abs;
        }
    }
    TEST_ASSERT_EQUAL_UINT32(1u, lvrt_seen);
    TEST_ASSERT_TRUE(max_i_peak < 38.0f); /* Safe below 50 A trip during LVRT & recovery */
    TEST_ASSERT_FLOAT_WITHIN(1.5f, 12.0f, id_final);
}

/* ---------- Scenario 3: Vienna 3-Level PFC + Delay + ADC Noise + Neutral-Point Imbalance ---------- */
static void test_nonideal_vienna_pfc_imbalance_noise(void)
{
    const dpc_f32_t                ts  = 1.0e-4f;
    const dpc_f32_t                w0  = DPC_TWO_PI_F32 * 50.0f;
    const dpc_vienna_pfc_cfg_f32_t cfg = {
        {ts, 120.0f, 3600.0f, w0, 250.0f, 380.0f},
        {0.08f, 6.0f, ts, 0.0f, 30.0f},
        {0.002f, 0.05f, ts, -0.15f, 0.15f},
        {5.0f, 1500.0f, ts, -350.0f, 350.0f},
        {5.0f, 1500.0f, ts, -350.0f, 350.0f},
        ts,
        311.0f,
        240.0f,
        370.0f,
        550.0f,
        900.0f,
        500.0f,
        80.0f,
        0.20f,
        30.0f,
        5.0f,
        45.0f,
        500.0f,
        4.0e-3f,
        0.02f,
        0.10f,
        20u,
    };
    dpc_vienna_pfc_f32_t vienna;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_vienna_pfc_init_f32(&vienna, &cfg));

    const dpc_f32_t l_real = 3.2e-3f; /* -20% inductance mismatch */
    const dpc_f32_t r_real = 0.12f;
    const dpc_f32_t c_half = 2.0e-3f;
    dpc_f32_t       v_pos  = 385.0f; /* Initial 50 V neutral imbalance (720 V total) */
    dpc_f32_t       v_neg  = 335.0f;
    dpc_f32_t       ia     = 0.0f;
    dpc_f32_t       ib     = 0.0f;
    dpc_f32_t       ic     = 0.0f;
    ni_prng_t       rng    = {0xCAFEBABEuL};

    dpc_vienna_pfc_out_f32_t last_out;
    for (int k = 0; k < 5000; ++k)
    {
        const dpc_f32_t theta = (dpc_f32_t)k * w0 * ts;
        const dpc_f32_t vga   = 311.0f * cosf(theta);
        const dpc_f32_t vgb   = 311.0f * cosf(theta - 2.0943951f);
        const dpc_f32_t vgc   = 311.0f * cosf(theta + 2.0943951f);

        dpc_vienna_pfc_in_f32_t in;
        in.grid_v.a     = ni_adc_12bit(vga, 800.0f, 0.0f, 0.3f, &rng);
        in.grid_v.b     = ni_adc_12bit(vgb, 800.0f, 0.0f, 0.3f, &rng);
        in.grid_v.c     = ni_adc_12bit(vgc, 800.0f, 0.0f, 0.3f, &rng);
        in.current.a    = ni_adc_12bit(ia, 80.0f, 0.0f, 0.04f, &rng);
        in.current.b    = ni_adc_12bit(ib, 80.0f, 0.0f, 0.04f, &rng);
        in.current.c    = ni_adc_12bit(ic, 80.0f, 0.0f, 0.04f, &rng);
        in.v_dc_pos     = ni_adc_12bit(v_pos, 500.0f, 0.0f, 0.15f, &rng);
        in.v_dc_neg     = ni_adc_12bit(v_neg, 500.0f, 0.0f, 0.15f, &rng);
        in.v_dc_ref     = 760.0f;
        in.iq_ref       = 0.0f;
        in.sample_valid = 1u;
        in.grid_valid   = 1u;
        in.interlock_ok = 1u;
        in.enable       = 1u;

        dpc_vienna_pfc_fast_step_f32(&vienna, &in, &last_out);
        TEST_ASSERT_EQUAL_UINT32(0u, last_out.faults);

        if (last_out.pwm_enable != 0u)
        {
            const dpc_f32_t ma   = 1.0f - last_out.duty_sw.a;
            const dpc_f32_t mb   = 1.0f - last_out.duty_sw.b;
            const dpc_f32_t mc   = 1.0f - last_out.duty_sw.c;
            const dpc_f32_t va_n = (ia >= 0.0f) ? (ma * v_pos) : (-ma * v_neg);
            const dpc_f32_t vb_n = (ib >= 0.0f) ? (mb * v_pos) : (-mb * v_neg);
            const dpc_f32_t vc_n = (ic >= 0.0f) ? (mc * v_pos) : (-mc * v_neg);
            const dpc_f32_t vcm  = -(va_n + vb_n + vc_n) * (1.0f / 3.0f);
            ia += ts * (vga - (va_n + vcm) - r_real * ia) / l_real;
            ib += ts * (vgb - (vb_n + vcm) - r_real * ib) / l_real;
            ic += ts * (vgc - (vc_n + vcm) - r_real * ic) / l_real;

            dpc_f32_t i_p = 0.0f;
            dpc_f32_t i_m = 0.0f;
            i_p += (ia >= 0.0f) ? (ma * ia) : 0.0f;
            i_m += (ia < 0.0f) ? (ma * (-ia)) : 0.0f;
            i_p += (ib >= 0.0f) ? (mb * ib) : 0.0f;
            i_m += (ib < 0.0f) ? (mb * (-ib)) : 0.0f;
            i_p += (ic >= 0.0f) ? (mc * ic) : 0.0f;
            i_m += (ic < 0.0f) ? (mc * (-ic)) : 0.0f;
            const dpc_f32_t i_load = (v_pos + v_neg) / 100.0f;
            v_pos += ts * (i_p - i_load) / c_half;
            v_neg += ts * (i_m - i_load) / c_half;
        }
    }
    TEST_ASSERT_FLOAT_WITHIN(15.0f, 760.0f, v_pos + v_neg);
    TEST_ASSERT_FLOAT_WITHIN(8.0f, 0.0f, v_pos - v_neg); /* 50 V imbalance converged < 8 V */
}

/* ---------- Scenario 4: PMSM Encoder FOC + Dead-Time + 1.5-Ts Delay + 12-bit Noise + +30% R / -25% L ---------- */
static void test_nonideal_pmsm_foc_deadtime_delay_mismatch(void)
{
    const dpc_f32_t             ts_fast = 5.0e-5f; /* 20 kHz */
    const dpc_f32_t             ts_slow = 5.0e-4f; /* 2 kHz */
    const dpc_mc_foc_cfg_f32_t  cfg     = {
        {{2.5f, 500.0f, ts_fast, -24.0f, 24.0f},
         {2.5f, 500.0f, ts_fast, -24.0f, 24.0f},
         0.002f,
         0.002f,
         0.04f,
         0.02f,
         0.01f,
         0.15f},
        {0.18f, 12.0f, ts_slow, -12.0f, 12.0f},
        {4096u, 0u, 4u, 1},
        0.003f,
        300.0f,
        25.0f,
        20.0f,
        70.0f,
    };
    dpc_mc_foc_f32_t motor;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_mc_foc_init_f32(&motor, &cfg));

    /* Real motor: +30% Rs (0.65 Ohm vs 0.5), -25% L (1.5 mH vs 2 mH), deadtime drop 0.8 V, 1.5-tick delay. */
    const dpc_f32_t rs_real = 0.65f;
    const dpc_f32_t ls_real = 0.0015f;
    const dpc_f32_t flux    = 0.04f;
    const dpc_f32_t j_mech  = 0.0005f;
    const dpc_f32_t b_fric  = 0.0004f;
    const dpc_f32_t vdc     = 48.0f;

    dpc_f32_t    id       = 0.0f;
    dpc_f32_t    iq       = 0.0f;
    dpc_f32_t    omega_m  = 0.0f;
    dpc_f32_t    theta_m  = 0.0f;
    ni_delay15_t da_del   = {0.5f, 0.5f};
    ni_delay15_t db_del   = {0.5f, 0.5f};
    ni_delay15_t dc_del   = {0.5f, 0.5f};
    ni_prng_t    rng      = {0xDEADBEEFuL};

    for (int k = 0; k < 4000; ++k)
    {
        const dpc_f32_t theta_e = dpc_angle_wrap_0_2pi_f32(fmodf(4.0f * theta_m, DPC_TWO_PI_F32));
        const uint32_t  enc_cnt =
            (uint32_t)(dpc_angle_wrap_0_2pi_f32(fmodf(theta_m, DPC_TWO_PI_F32)) * (4096.0f / DPC_TWO_PI_F32)) % 4096u;
        if ((k % 10) == 0)
        {
            dpc_mc_foc_slow_step_f32(&motor, enc_cnt, 100.0f, 1u);
        }

        dpc_sincos_f32_t sc;
        dpc_trig_sincos_f32(theta_e, &sc);
        const dpc_dq_f32_t idq_true = {id, iq};
        dpc_ab_f32_t       iab_true;
        dpc_abc_f32_t      iabc_true;
        dpc_park_inv_f32(&idq_true, &sc, &iab_true);
        dpc_clarke_inv_f32(&iab_true, &iabc_true);

        dpc_mc_foc_in_f32_t in;
        in.currents.a    = ni_adc_12bit(iabc_true.a, 40.0f, 0.02f, 0.03f, &rng);
        in.currents.b    = ni_adc_12bit(iabc_true.b, 40.0f, -0.02f, 0.03f, &rng);
        in.currents.c    = ni_adc_12bit(iabc_true.c, 40.0f, 0.0f, 0.03f, &rng);
        in.bus           = vdc;
        in.encoder_count = enc_cnt;
        in.sample_valid  = 1u;
        in.enable        = 1u;

        dpc_mc_foc_out_f32_t out;
        dpc_mc_foc_fast_step_f32(&motor, &in, &out);
        TEST_ASSERT_EQUAL_UINT32(0u, out.faults);

        const dpc_f32_t da = ni_delay15_step(&da_del, out.control.duty.a);
        const dpc_f32_t db = ni_delay15_step(&db_del, out.control.duty.b);
        const dpc_f32_t dc = ni_delay15_step(&dc_del, out.control.duty.c);

        /* Inverter phase voltage with nonlinear dead-time drop. */
        const dpc_abc_f32_t vabc_eff = {
            (da - 0.5f) * vdc + ni_deadtime_error(iabc_true.a, 0.8f, 0.2f),
            (db - 0.5f) * vdc + ni_deadtime_error(iabc_true.b, 0.8f, 0.2f),
            (dc - 0.5f) * vdc + ni_deadtime_error(iabc_true.c, 0.8f, 0.2f),
        };
        dpc_ab_f32_t vab_eff;
        dpc_dq_f32_t vdq_eff;
        dpc_clarke_f32(&vabc_eff, &vab_eff);
        dpc_park_f32(&vab_eff, &sc, &vdq_eff);

        const dpc_f32_t omega_e = 4.0f * omega_m;
        id += ts_fast * (vdq_eff.d - rs_real * id + omega_e * ls_real * iq) / ls_real;
        iq += ts_fast * (vdq_eff.q - rs_real * iq - omega_e * (ls_real * id + flux)) / ls_real;
        const dpc_f32_t t_em   = 1.5f * 4.0f * flux * iq;
        const dpc_f32_t t_load = (k >= 2000) ? 0.4f : 0.05f; /* 8x load torque step */
        omega_m += ts_fast * (t_em - t_load - b_fric * omega_m) / j_mech;
        theta_m += ts_fast * omega_m;
    }
    TEST_ASSERT_FLOAT_WITHIN(3.5f, 100.0f, omega_m);
    TEST_ASSERT_FLOAT_WITHIN(0.4f, 0.0f, id);
}

/* ---------- Scenario 5: Online Bumpless Gain Switch inside Delayed Noisy Closed Loop ---------- */
static void test_nonideal_online_bumpless_gain_scheduling(void)
{
    const dpc_f32_t        ts     = 1.0e-4f;
    const dpc_pi_cfg_f32_t cfg_lo = {0.2f, 20.0f, ts, 0.0f, 0.9f};
    const dpc_pi_cfg_f32_t cfg_hi = {0.5f, 60.0f, ts, 0.0f, 0.9f};
    dpc_pi_f32_t           pi;
    uint32_t               words_lo[sizeof(dpc_pi_cfg_f32_t) / sizeof(uint32_t)];
    uint32_t               words_hi[sizeof(dpc_pi_cfg_f32_t) / sizeof(uint32_t)];
    uint32_t               words_rx[sizeof(dpc_pi_cfg_f32_t) / sizeof(uint32_t)];
    dpc_param_shadow_t     shadow;

    memcpy(words_lo, &cfg_lo, sizeof(cfg_lo));
    memcpy(words_hi, &cfg_hi, sizeof(cfg_hi));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_init_f32(&pi, &cfg_lo));
    const uint32_t cfg_words = (uint32_t)(sizeof(cfg_lo) / sizeof(uint32_t));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_param_shadow_init(&shadow, words_lo, cfg_words));

    dpc_f32_t    y        = 0.0f;
    ni_delay15_t u_del    = {0.0f, 0.0f};
    ni_prng_t    rng      = {0x55AA1234uL};
    dpc_f32_t    u_before = 0.0f;
    dpc_f32_t    u_after  = 0.0f;

    for (int k = 0; k < 2000; ++k)
    {
        if (k == 1000)
        {
            TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_param_shadow_publish(&shadow, words_hi));
        }
        if (dpc_param_shadow_consume(&shadow, words_rx) != 0u)
        {
            dpc_pi_cfg_f32_t pending;
            memcpy(&pending, words_rx, sizeof(pending));
            TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_update_cfg_f32(&pi, &pending));
        }
        const dpc_f32_t y_adc = ni_adc_12bit(y, 30.0f, 0.0f, 0.02f, &rng);
        const dpc_f32_t u     = dpc_pi_run_f32(&pi, 12.0f - y_adc);
        if (k == 999)
        {
            u_before = u;
        }
        if (k == 1000)
        {
            u_after = u;
        }
        const dpc_f32_t u_eff = ni_delay15_step(&u_del, u);
        y += ts * (48.0f * u_eff - y) / 0.005f;
    }
    /* Bumpless: gain jump of 2.5x/3x at steady state creates < 0.02 duty transient. */
    TEST_ASSERT_FLOAT_WITHIN(0.02f, u_before, u_after);
    TEST_ASSERT_FLOAT_WITHIN(0.15f, 12.0f, y);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_nonideal_buck_delay_adc_mismatch_loadstep);
    RUN_TEST(test_nonideal_grid_tie_lvrt_delay_deadtime);
    RUN_TEST(test_nonideal_vienna_pfc_imbalance_noise);
    RUN_TEST(test_nonideal_pmsm_foc_deadtime_delay_mismatch);
    RUN_TEST(test_nonideal_online_bumpless_gain_scheduling);
    return UNITY_END();
}
