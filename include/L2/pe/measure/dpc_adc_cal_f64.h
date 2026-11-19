/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_adc_cal_f32.h。 */
/** @file dpc_adc_cal_f64.h
 *  @brief ADC 输入的零点与比例校正。
 */
#ifndef DPC_ADC_CAL_F64_H
#define DPC_ADC_CAL_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 线性标定系数。 */
typedef struct
{
    dpc_f64_t gain; /**< 比例 [物理单位/计数]，有限且非零。 */
    dpc_f64_t zero; /**< 零点位置 [计数]，有限。 */
} dpc_adc_cal_f64_t;

/** @brief 装载线性 ADC 标定系数。
 *  @param[out] cal 实例，失败时清零。
 *  @param[in] gain 有限非零增益 [单位/计数]。
 *  @param[in] zero 有限零点 [计数]。
 *  @return 状态码。
 *  @note 初始化或后台。
 */
dpc_status_t dpc_adc_cal_init_f64(dpc_adc_cal_f64_t *cal, dpc_f64_t gain, dpc_f64_t zero);

/** @brief 把 ADC 样本转换为物理量。
 *  @param[in] cal 已初始化的标定系数。
 *  @param[in] sample 有限 AD 计数，相减和比例计算须可表示。
 *  @return (sample−zero)·gain，单位由 gain 指定。
 *  @note 快速环，可重入。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_adc_cal_run_f64(const dpc_adc_cal_f64_t *cal, dpc_f64_t sample)
{
    return (sample - cal->zero) * cal->gain;
}

#ifdef __cplusplus
}
#endif
#endif
