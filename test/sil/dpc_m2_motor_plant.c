/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m2_motor_plant.c
 *  @brief 四极对表贴式 PMSM 固定步长平均电机模型，仅用于测试。
 */
#include "dpc_m2_motor_plant.h"
#include "L1/math/dpc_trig_f32.h"

void dpc_m2_plant_currents(const dpc_m2_motor_plant_f32_t *plant, dpc_abc_f32_t *currents)
{
    dpc_sincos_f32_t phase;
    dpc_trig_sincos_f32(plant->theta_e, &phase);
    const dpc_f32_t alpha = phase.cos * plant->id - phase.sin * plant->iq;
    const dpc_f32_t beta  = phase.sin * plant->id + phase.cos * plant->iq;
    currents->a           = alpha;
    currents->b           = -0.5f * alpha + 0.866025404f * beta;
    currents->c           = -0.5f * alpha - 0.866025404f * beta;
}

void dpc_m2_plant_voltage(const dpc_abc_f32_t *duty, dpc_f32_t bus, dpc_ab_f32_t *voltage)
{
    voltage->alpha = (2.0f * duty->a - duty->b - duty->c) * bus / 3.0f;
    voltage->beta  = (duty->b - duty->c) * bus * 0.577350269f;
}

void dpc_m2_plant_step(dpc_m2_motor_plant_f32_t *plant, const dpc_abc_f32_t *duty, dpc_f32_t bus, dpc_f32_t load,
                       dpc_f32_t ts)
{
    dpc_ab_f32_t     voltage;
    dpc_sincos_f32_t phase;
    dpc_m2_plant_voltage(duty, bus, &voltage);
    dpc_trig_sincos_f32(plant->theta_e, &phase);
    const dpc_f32_t vd      = phase.cos * voltage.alpha + phase.sin * voltage.beta;
    const dpc_f32_t vq      = phase.cos * voltage.beta - phase.sin * voltage.alpha;
    const dpc_f32_t omega_e = 4.0f * plant->speed;
    const dpc_f32_t torque  = 6.0f * 0.04f * plant->iq;
    const dpc_f32_t did     = 500.0f * (vd - 0.3f * plant->id + omega_e * 0.0025f * plant->iq);
    const dpc_f32_t diq     = 400.0f * (vq - 0.3f * plant->iq - omega_e * (0.002f * plant->id + 0.04f));
    plant->id += ts * did;
    plant->iq += ts * diq;
    plant->theta_e += ts * omega_e;
    if (plant->theta_e >= DPC_M_TWO_PI_F32)
    {
        plant->theta_e -= DPC_M_TWO_PI_F32;
    }
    else if (plant->theta_e < 0.0f)
    {
        plant->theta_e += DPC_M_TWO_PI_F32;
    }
    plant->speed += ts * 2500.0f * (torque - load - 0.0002f * plant->speed);
}

uint32_t dpc_m2_plant_hall_code(const dpc_m2_motor_plant_f32_t *plant)
{
    const uint32_t codes[6] = {1u, 5u, 4u, 6u, 2u, 3u};
    const uint32_t sector   = (uint32_t)(plant->theta_e * (3.0f / DPC_M_PI_F32));
    return codes[(sector < 6u) ? sector : 5u];
}
