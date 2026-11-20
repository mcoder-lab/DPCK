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
dpc_status_t dpc_adc_boot_init_f64(dpc_adc_boot_f64_t *boot, uint16_t required)
{
    if (boot == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_adc_boot_f64_t empty = {0};
    *boot = empty;
    if ((required < 4u) || (required > 4096u))
    {
        return DPC_ERR_RANGE;
    }
    boot->required = required;
    return DPC_OK;
}

dpc_status_t dpc_adc_boot_push_f64(dpc_adc_boot_f64_t *boot, dpc_f64_t raw)
{
    if ((boot == NULL) || (boot->required < 4u) || (boot->count >= boot->required))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(raw) == 0u) || (raw < -1.0e6) || (raw > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t corrected = raw - boot->compensation;
    const dpc_f64_t total = boot->sum + corrected;
    boot->compensation = (total - boot->sum) - corrected;
    boot->sum = total;
    ++boot->count;
    return DPC_OK;
}

dpc_status_t dpc_adc_boot_commit_f64(const dpc_adc_boot_f64_t *boot,
                                      dpc_adc_cal_f64_t *cal, dpc_f64_t gain)
{
    if (cal == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_adc_cal_f64_t empty = {0};
    *cal = empty;
    if ((boot == NULL) || (boot->required < 4u) || (boot->count != boot->required))
    {
        return DPC_ERR_STATE;
    }
    return dpc_adc_cal_init_f64(cal, gain, boot->sum / (dpc_f64_t)boot->required);
}
