/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_power_f32.c
 *  @brief 单相有功与功率因数的慢速读取。
 */
#include "L2/pe/measure/dpc_power_f32.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

dpc_status_t dpc_power_init_f32(dpc_power_f32_t *power, dpc_f32_t ts, dpc_f32_t tau)
{
    if (power == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_power_f32_t empty = {0};
    *power                      = empty;
    const dpc_status_t status = dpc_lpf1_init_f32(&power->p, ts, tau);
    if (status != DPC_OK)
    {
        return status;
    }
    /* 相同采样周期和时间常数，共享已验证的离散系数，状态各自独立。 */
    power->v2 = power->p;
    power->i2 = power->p;
    return DPC_OK;
}

void dpc_power_read_f32(const dpc_power_f32_t *power, dpc_power_out_f32_t *out)
{
    out->active       = power->p.out;
    out->v_rms        = dpc_port_sqrt_fast_f32(power->v2.out);
    out->i_rms        = dpc_port_sqrt_fast_f32(power->i2.out);
    out->apparent     = out->v_rms * out->i_rms;
    out->power_factor = (out->apparent > 0.0f) ? dpc_clamp_f32(out->active / out->apparent, -1.0f, 1.0f) : 0.0f;
}
dpc_status_t dpc_power_abc_init_f32(dpc_power_abc_f32_t *power, dpc_f32_t ts, dpc_f32_t tau)
{
    if (power == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_power_abc_f32_t empty = {0};
    *power = empty;
    const dpc_status_t status = dpc_lpf1_init_f32(&power->p, ts, tau);
    if (status != DPC_OK)
    {
        return status;
    }
    /* 各支路初始滤波状态/系数一致；后续每个通道独立更新。 */
    power->q = power->p;
    power->v2 = power->p;
    power->i2 = power->p;
    return DPC_OK;
}

void dpc_power_abc_update_f32(dpc_power_abc_f32_t *power,
                               const dpc_f32_t voltage[3], const dpc_f32_t current[3])
{
    const dpc_f32_t active = voltage[0]*current[0] + voltage[1]*current[1] +
                             voltage[2]*current[2];
    const dpc_f32_t valpha = (2.0f*voltage[0]-voltage[1]-voltage[2])*(1.0f/3.0f);
    const dpc_f32_t vbeta = (voltage[1]-voltage[2])*0.5773502691896258f;
    const dpc_f32_t ialpha = (2.0f*current[0]-current[1]-current[2])*(1.0f/3.0f);
    const dpc_f32_t ibeta = (current[1]-current[2])*0.5773502691896258f;
    const dpc_f32_t reactive = 1.5f*(vbeta*ialpha-valpha*ibeta);
    const dpc_f32_t v2 = voltage[0]*voltage[0]+voltage[1]*voltage[1]+voltage[2]*voltage[2];
    const dpc_f32_t i2 = current[0]*current[0]+current[1]*current[1]+current[2]*current[2];
    (void)dpc_lpf1_run_f32(&power->p, active);
    (void)dpc_lpf1_run_f32(&power->q, reactive);
    (void)dpc_lpf1_run_f32(&power->v2, v2);
    (void)dpc_lpf1_run_f32(&power->i2, i2);
}

void dpc_power_abc_read_f32(const dpc_power_abc_f32_t *power, dpc_power_abc_out_f32_t *out)
{
    out->active = power->p.out;
    out->reactive = power->q.out;
    out->apparent = dpc_port_sqrt_fast_f32(power->v2.out * power->i2.out);
    out->power_factor = (out->apparent > 0.0f) ?
                         dpc_clamp_f32(out->active / out->apparent, -1.0f, 1.0f) : 0.0f;
}
