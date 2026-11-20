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
    dpc_f64_t gain;         /**< 比例 [物理单位/计数]，有限且非零。 */
    dpc_f64_t zero;         /**< 零点位置 [计数]，有限。 */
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


/** @brief ADC 上电零点采样状态，生产标定不写入现有 dpc_adc_cal 结构。 */
typedef struct
{
    dpc_f64_t sum;          /**< 计数样本总和 [count]。 */
    dpc_f64_t compensation; /**< 求和误差补偿。 */
    uint16_t  required;     /**< 完成所需采样数 [4,4096]。 */
    uint16_t  count;        /**< 已采样数。 */
} dpc_adc_boot_f64_t;

/** @brief 开始禁 PWM 状态下的上电零点采样。
 *  @param[out] boot 失败清零。
 *  @param[in] required 样本数量 [4,4096]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_adc_boot_init_f64(dpc_adc_boot_f64_t *boot, uint16_t required);

/** @brief 收集一拍 ADC 静止零偏样本。
 *  @param[in,out] boot 有效采样状态。
 *  @param[in] raw 计数 [-1e6,1e6]，非有限拒绝且不推进状态。
 *  @return DPC_OK / DPC_ERR_RANGE / DPC_ERR_STATE。
 *  @note 不除法的快路径，调用方须保证功率级静止、无真实电流。
 */
dpc_status_t dpc_adc_boot_push_f64(dpc_adc_boot_f64_t *boot, dpc_f64_t raw);

/** @brief 上电采样齐备后发布新 ADC 零点及比例。
 *  @param[in] boot 满样本数的状态。
 *  @param[out] cal 现有标定结构，失败归零。
 *  @param[in] gain 有限非零单位/计数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 仅 CPU 配置阶段，有一次除法，不得与快环读标定并发。
 */
dpc_status_t dpc_adc_boot_commit_f64(const dpc_adc_boot_f64_t *boot,
                                      dpc_adc_cal_f64_t *cal, dpc_f64_t gain);

#ifdef __cplusplus
}
#endif
#endif
