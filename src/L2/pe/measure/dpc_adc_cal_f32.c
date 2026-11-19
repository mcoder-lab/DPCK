/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_adc_cal_f32.c
 *  @brief ADC 输入的零点与比例校正。
 */
#include "L2/pe/measure/dpc_adc_cal_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_adc_cal_init_f32(dpc_adc_cal_f32_t *cal, dpc_f32_t gain, dpc_f32_t zero)
{
    if (cal == NULL)
    {
        return DPC_ERR_PARAM;
    }
    cal->gain = 0.0f;
    cal->zero = 0.0f;
    if (!dpc_isfinite_f32(gain) || !dpc_isfinite_f32(zero))
    {
        return DPC_ERR_PARAM;
    }
    if ((gain > -FLT_MIN) && (gain < FLT_MIN))
    {
        return DPC_ERR_RANGE;
    }
    cal->gain = gain;
    cal->zero = zero;
    return DPC_OK;
}
