/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_power_f32.c。 */
/** @file dpc_power_f64.c
 *  @brief 单相有功与功率因数的慢速读取。
 */
#include "L2/pe/measure/dpc_power_f64.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

dpc_status_t dpc_power_init_f64(dpc_power_f64_t *power, dpc_f64_t ts, dpc_f64_t tau)
{
    if (power == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_power_f64_t empty = {0};
    *power                      = empty;
    dpc_status_t status         = dpc_lpf1_init_f64(&power->p, ts, tau);
    if (status != DPC_OK)
    {
        return status;
    }
    status = dpc_lpf1_init_f64(&power->v2, ts, tau);
    if (status != DPC_OK)
    {
        return status;
    }
    return dpc_lpf1_init_f64(&power->i2, ts, tau);
}

void dpc_power_read_f64(const dpc_power_f64_t *power, dpc_power_out_f64_t *out)
{
    out->active       = power->p.out;
    out->v_rms        = dpc_port_sqrt_f64(power->v2.out);
    out->i_rms        = dpc_port_sqrt_f64(power->i2.out);
    out->apparent     = out->v_rms * out->i_rms;
    out->power_factor = (out->apparent > 0.0) ? dpc_clamp_f64(out->active / out->apparent, -1.0, 1.0) : 0.0;
}
