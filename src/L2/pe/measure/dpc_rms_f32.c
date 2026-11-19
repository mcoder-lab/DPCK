/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_rms_f32.c
 *  @brief RMS 滤波器配置与慢速读取。
 */
#include "L2/pe/measure/dpc_rms_f32.h"
#include <stddef.h>

dpc_status_t dpc_rms_init_f32(dpc_rms_f32_t *rms, dpc_f32_t ts, dpc_f32_t tau)
{
    if (rms == NULL)
    {
        return DPC_ERR_PARAM;
    }
    return dpc_lpf1_init_f32(&rms->square, ts, tau);
}

dpc_f32_t dpc_rms_value_f32(const dpc_rms_f32_t *rms)
{
    return dpc_port_sqrt_f32(rms->square.out);
}
