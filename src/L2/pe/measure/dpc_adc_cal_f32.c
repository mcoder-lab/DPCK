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
dpc_status_t dpc_adc_boot_init_f32(dpc_adc_boot_f32_t *boot, uint16_t required)
{
    if (boot == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_adc_boot_f32_t empty = {0};
    *boot = empty;
    if ((required < 4u) || (required > 4096u))
    {
        return DPC_ERR_RANGE;
    }
    boot->required = required;
    return DPC_OK;
}

dpc_status_t dpc_adc_boot_push_f32(dpc_adc_boot_f32_t *boot, dpc_f32_t raw)
{
    if ((boot == NULL) || (boot->required < 4u) || (boot->count >= boot->required))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f32(raw) == 0u) || (raw < -1.0e6f) || (raw > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t corrected = raw - boot->compensation;
    const dpc_f32_t total = boot->sum + corrected;
    boot->compensation = (total - boot->sum) - corrected;
    boot->sum = total;
    ++boot->count;
    return DPC_OK;
}

dpc_status_t dpc_adc_boot_commit_f32(const dpc_adc_boot_f32_t *boot,
                                      dpc_adc_cal_f32_t *cal, dpc_f32_t gain)
{
    if (cal == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_adc_cal_f32_t empty = {0};
    *cal = empty;
    if ((boot == NULL) || (boot->required < 4u) || (boot->count != boot->required))
    {
        return DPC_ERR_STATE;
    }
    return dpc_adc_cal_init_f32(cal, gain, boot->sum / (dpc_f32_t)boot->required);
}
