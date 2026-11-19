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
    dpc_status_t status         = dpc_lpf1_init_f32(&power->p, ts, tau);
    if (status != DPC_OK)
    {
        return status;
    }
    status = dpc_lpf1_init_f32(&power->v2, ts, tau);
    if (status != DPC_OK)
    {
        return status;
    }
    return dpc_lpf1_init_f32(&power->i2, ts, tau);
}

void dpc_power_read_f32(const dpc_power_f32_t *power, dpc_power_out_f32_t *out)
{
    out->active       = power->p.out;
    out->v_rms        = dpc_port_sqrt_f32(power->v2.out);
    out->i_rms        = dpc_port_sqrt_f32(power->i2.out);
    out->apparent     = out->v_rms * out->i_rms;
    out->power_factor = (out->apparent > 0.0f) ? dpc_clamp_f32(out->active / out->apparent, -1.0f, 1.0f) : 0.0f;
}
