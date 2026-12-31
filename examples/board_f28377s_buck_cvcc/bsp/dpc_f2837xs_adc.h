/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_adc.h
 * @brief   TI TMS320F2837xS 16位差分 / 12位单端 ADC 出厂 OTP 修调装载、高优先级 SOC 队列与连续 EOC 触发驱动。
 */
#ifndef DPC_F2837XS_ADC_H
#define DPC_F2837XS_ADC_H

#include "L0/core/dpc_types.h"
#include "dpc_f2837xs_regs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 单个 ADC SOC 采样通道配置描述符。 */
typedef struct
{
    uint16_t soc_index; /**< SOC 编号 [0, 15]。 */
    uint16_t channel;   /**< 模拟通道号（差分模式填偶通道号）。 */
    uint32_t trig_sel;  /**< 硬件触发源编码（如 DPC_F2837XS_ADC_TRIG_EPWM2_SOCA）。 */
    uint16_t acqps;     /**< 采样保持窗口 SYSCLK 拍数减 1（16-bit >= 63，12-bit >= 14）。 */
} dpc_f2837xs_adc_soc_cfg_t;

/** @brief 装载 ADCA/ADCB 出厂 OTP INL/Offset 修调并上电稳定模拟核（支持 16-bit 差分与 12-bit 单端组合）。 */
void dpc_f2837xs_adc_powerup_ab(uint16_t adca_16bit_diff, uint16_t adcb_16bit_diff, uint16_t adca_hi_pri_count,
                                uint16_t adcb_hi_pri_count);

/** @brief 批量配置指定 ADC 模块的一组 SOC 触发源、通道与采样窗口。 */
void dpc_f2837xs_adc_cfg_socs(uint32_t adc_base, const dpc_f2837xs_adc_soc_cfg_t *socs, uint16_t count);

/** @brief 配置指定 ADC 的 INT1 在目标 EOC 完成时刻连续产生硬件脉冲（免每拍软件清标志直连触发 CLA1）。 */
void dpc_f2837xs_adc_enable_continuous_int1(uint32_t adc_base, uint16_t eoc_index);

/** @brief 读取并可选清除指定 ADC 模块的 SOC 请求溢出标志寄存器。 */
uint16_t dpc_f2837xs_adc_read_soc_overflow(uint32_t adc_base, uint16_t clear_after_read);

#ifdef __cplusplus
}
#endif

#endif /* DPC_F2837XS_ADC_H */
