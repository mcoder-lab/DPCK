/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_rms_f32.c。 */
/** @file dpc_rms_f64.c
 *  @brief RMS 滤波器配置与慢速读取。
 */
#include "L2/pe/measure/dpc_rms_f64.h"
#include <stddef.h>

dpc_status_t dpc_rms_init_f64(dpc_rms_f64_t *rms, dpc_f64_t ts, dpc_f64_t tau)
{
    if (rms == NULL)
    {
        return DPC_ERR_PARAM;
    }
    return dpc_lpf1_init_f64(&rms->square, ts, tau);
}

dpc_f64_t dpc_rms_value_f64(const dpc_rms_f64_t *rms)
{
    return dpc_port_sqrt_f64(rms->square.out);
}
