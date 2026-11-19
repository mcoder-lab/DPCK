/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m1_sil.c
 *  @brief 平均 Buck 与 PMSM 同源控制器的固定步长闭环回归。
 */
#include "dpc_m1_sil.h"
#include "dpc_m1_fixture.h"
#include <math.h>

#define DPC_SIL_REQUIRE(condition)                                                                                     \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

typedef struct
{
    dpc_f32_t il;
    dpc_f32_t vout;
} dpc_sil_buck_plant_f32_t;

typedef struct
{
    dpc_f32_t id;
    dpc_f32_t iq;
    dpc_f32_t speed;
    dpc_f32_t theta_m;
} dpc_sil_motor_plant_f32_t;

static void dpc_sil_buck_update(dpc_sil_buck_plant_f32_t *plant, dpc_f32_t duty, dpc_f32_t bus, dpc_f32_t load)
{
    /* 平均模型：L=0.5 mH，C=2 mF，电感串联阻抗 0.15 Ω。
     * 中点法在同一拍内保持实际占空比和负载不变。
     */
    const dpc_f32_t di    = 2000.0f * (bus * duty - plant->vout - 0.15f * plant->il);
    const dpc_f32_t dv    = 500.0f * (plant->il - plant->vout / load);
    const dpc_f32_t i_mid = plant->il + 0.5f * DPC_TEST_M1_TS * di;
    const dpc_f32_t v_mid = plant->vout + 0.5f * DPC_TEST_M1_TS * dv;
    plant->il += DPC_TEST_M1_TS * 2000.0f * (bus * duty - v_mid - 0.15f * i_mid);
    plant->vout += DPC_TEST_M1_TS * 500.0f * (i_mid - v_mid / load);
}

uint32_t dpc_test_m1_buck_sil(uint32_t mode)
{
    static dpc_buck_cfg_f32_t cfg;
    static dpc_buck_f32_t     buck;
    dpc_sil_buck_plant_f32_t  plant = {0.0f, 0.0f};
    dpc_buck_out_f32_t        out;
    dpc_f32_t                 duty_delay = 0.0f;
    cfg                                  = dpc_test_buck_config;
    cfg.mode                             = mode;
    DPC_SIL_REQUIRE(dpc_buck_init_f32(&buck, &cfg) == DPC_OK);

    for (uint32_t step = 0u; step < 7600u; ++step)
    {
        const dpc_f32_t         source = (step >= 3600u) ? 20.0f : 24.0f;
        const dpc_f32_t         load   = (step >= 2400u) ? 2.0f : 4.0f;
        const dpc_buck_in_f32_t in     = {source, plant.vout, plant.il, 12.0f, 1u, 1u};
        dpc_buck_fast_step_f32(&buck, &in, &out);
        DPC_SIL_REQUIRE((out.pwm_enable == 1u) && (out.faults == 0u));
        DPC_SIL_REQUIRE((out.duty >= 0.0f) && (out.duty <= 0.95f));
        dpc_sil_buck_update(&plant, duty_delay, source, load);
        duty_delay = out.duty;
        DPC_SIL_REQUIRE((plant.vout < 12.8f) && (plant.vout >= -0.05f));
        if ((step == 2399u) || (step == 3599u) || (step == 7599u))
        {
            DPC_SIL_REQUIRE((plant.vout > 11.7f) && (plant.vout < 12.3f));
        }
    }
    return 0u;
}

static void dpc_sil_currents(const dpc_sil_motor_plant_f32_t *plant, dpc_abc_f32_t *out)
{
    const dpc_f32_t theta = 4.0f * plant->theta_m;
    const dpc_f32_t sa    = sinf(theta);
    const dpc_f32_t ca    = cosf(theta);
    const dpc_f32_t alpha = ca * plant->id - sa * plant->iq;
    const dpc_f32_t beta  = sa * plant->id + ca * plant->iq;
    out->a                = alpha;
    out->b                = -0.5f * alpha + 0.866025404f * beta;
    out->c                = -0.5f * alpha - 0.866025404f * beta;
}

static dpc_f32_t dpc_sil_deadtime(dpc_f32_t duty, dpc_f32_t current)
{
    dpc_f32_t normalized = 3.333333333f * current;
    if (normalized > 1.0f)
    {
        normalized = 1.0f;
    }
    else if (normalized < -1.0f)
    {
        normalized = -1.0f;
    }
    else
    {
        /* 过零区保持连续。 */
    }
    return duty - 0.002f * normalized;
}

static void dpc_sil_motor_update(dpc_sil_motor_plant_f32_t *plant, const dpc_mc_foc_in_f32_t *in,
                                 const dpc_abc_f32_t *duty, dpc_f32_t load)
{
    const dpc_f32_t a       = dpc_sil_deadtime(duty->a, in->currents.a);
    const dpc_f32_t b       = dpc_sil_deadtime(duty->b, in->currents.b);
    const dpc_f32_t c       = dpc_sil_deadtime(duty->c, in->currents.c);
    const dpc_f32_t alpha   = in->bus * (2.0f * a - b - c) / 3.0f;
    const dpc_f32_t beta    = in->bus * (b - c) * 0.577350269f;
    const dpc_f32_t sa      = sinf(4.0f * plant->theta_m);
    const dpc_f32_t ca      = cosf(4.0f * plant->theta_m);
    const dpc_f32_t vd      = ca * alpha + sa * beta;
    const dpc_f32_t vq      = ca * beta - sa * alpha;
    const dpc_f32_t omega_e = 4.0f * plant->speed;
    const dpc_f32_t torque  = 6.0f * (0.04f - 0.0005f * plant->id) * plant->iq;

    /* 物理方程使用实际转子角和桥臂输出，控制器只读取量化后的编码器。
     * R=0.3 Ω，Ld=2 mH，Lq=2.5 mH，J=0.0004 kg·m²，四极对。
     */
    const dpc_f32_t did = 500.0f * (vd - 0.3f * plant->id + omega_e * 0.0025f * plant->iq);
    const dpc_f32_t diq = 400.0f * (vq - 0.3f * plant->iq - omega_e * (0.002f * plant->id + 0.04f));

    plant->id += DPC_TEST_M1_TS * did;
    plant->iq += DPC_TEST_M1_TS * diq;
    plant->theta_m += DPC_TEST_M1_TS * plant->speed;
    plant->speed += DPC_TEST_M1_TS * 2500.0f * (torque - load - 0.0002f * plant->speed);
    if (plant->theta_m >= DPC_M_TWO_PI_F32)
    {
        plant->theta_m -= DPC_M_TWO_PI_F32;
    }
    else if (plant->theta_m < 0.0f)
    {
        plant->theta_m += DPC_M_TWO_PI_F32;
    }
    else
    {
        /* 角度仍在一圈内。 */
    }
}

uint32_t dpc_test_m1_foc_sil(void)
{
    static dpc_mc_foc_f32_t   motor;
    dpc_sil_motor_plant_f32_t plant = {0.0f, 0.0f, 0.0f, 0.0f};
    dpc_abc_f32_t             delay = {0.5f, 0.5f, 0.5f};
    dpc_mc_foc_out_f32_t      out;
    DPC_SIL_REQUIRE(dpc_mc_foc_init_f32(&motor, &dpc_test_motor_config) == DPC_OK);

    for (uint32_t step = 0u; step < 12000u; ++step)
    {
        dpc_mc_foc_in_f32_t in;
        dpc_sil_currents(&plant, &in.currents);
        in.bus = (step >= 4800u) ? 36.0f : 48.0f;
        /* 角度按一圈量化，掩码消除角度端点的浮点向上舍入。 */
        in.encoder_count           = ((uint32_t)(plant.theta_m * (4096.0f / DPC_M_TWO_PI_F32))) & 4095u;
        in.sample_valid            = 1u;
        in.enable                  = 1u;
        const dpc_f32_t speed_goal = (step >= 6400u) ? -60.0f : 100.0f;
        if ((step % 20u) == 0u)
        {
            dpc_mc_foc_slow_step_f32(&motor, in.encoder_count, speed_goal, 1u);
        }
        dpc_mc_foc_fast_step_f32(&motor, &in, &out);
        DPC_SIL_REQUIRE((out.pwm_enable == 1u) && (out.faults == 0u));
        DPC_SIL_REQUIRE((out.control.duty.a >= 0.02f) && (out.control.duty.a <= 0.98f));
        DPC_SIL_REQUIRE((out.control.duty.b >= 0.02f) && (out.control.duty.b <= 0.98f));
        DPC_SIL_REQUIRE((out.control.duty.c >= 0.02f) && (out.control.duty.c <= 0.98f));
        const dpc_f32_t load = (step >= 3600u) ? 0.12f : 0.0f;
        dpc_sil_motor_update(&plant, &in, &delay, load);
        delay = out.control.duty;
        DPC_SIL_REQUIRE((plant.speed > -77.0f) && (plant.speed < 119.0f));
        if ((step == 3599u) || (step == 6399u) || (step == 11999u))
        {
            const dpc_f32_t error = plant.speed - speed_goal;
            DPC_SIL_REQUIRE((error > -3.0f) && (error < 3.0f));
            DPC_SIL_REQUIRE((plant.id > -0.3f) && (plant.id < 0.3f));
        }
    }
    return 0u;
}
