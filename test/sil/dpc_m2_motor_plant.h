/* SPDX-License-Identifier: Apache-2.0 */
#ifndef DPC_M2_MOTOR_PLANT_H
#define DPC_M2_MOTOR_PLANT_H

#include "L1/dsp/dpc_transform_f32.h"

typedef struct
{
    dpc_f32_t id;      /**< 实际 d 轴电流 [A]。 */
    dpc_f32_t iq;      /**< 实际 q 轴电流 [A]。 */
    dpc_f32_t speed;   /**< 实际机械转速 [rad/s]。 */
    dpc_f32_t theta_e; /**< 实际电角度 [rad]。 */
} dpc_m2_motor_plant_f32_t;

void     dpc_m2_plant_currents(const dpc_m2_motor_plant_f32_t *plant, dpc_abc_f32_t *currents);
void     dpc_m2_plant_voltage(const dpc_abc_f32_t *duty, dpc_f32_t bus, dpc_ab_f32_t *voltage);
void     dpc_m2_plant_step(dpc_m2_motor_plant_f32_t *plant, const dpc_abc_f32_t *duty, dpc_f32_t bus, dpc_f32_t load,
                           dpc_f32_t ts);
uint32_t dpc_m2_plant_hall_code(const dpc_m2_motor_plant_f32_t *plant);

#endif
