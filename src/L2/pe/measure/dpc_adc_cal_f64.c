/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_adc_cal_f32.c。 */
/** @file dpc_adc_cal_f64.c
 *  @brief ADC 输入的零点与比例校正。
 */
#include "L2/pe/measure/dpc_adc_cal_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_adc_cal_init_f64(dpc_adc_cal_f64_t *cal, dpc_f64_t gain, dpc_f64_t zero)
{
    if (cal == NULL)
    {
        return DPC_ERR_PARAM;
    }
    cal->gain = 0.0;
    cal->zero = 0.0;
    if (!dpc_isfinite_f64(gain) || !dpc_isfinite_f64(zero))
    {
        return DPC_ERR_PARAM;
    }
    if ((gain > -DBL_MIN) && (gain < DBL_MIN))
    {
        return DPC_ERR_RANGE;
    }
    cal->gain = gain;
    cal->zero = zero;
    return DPC_OK;
}
