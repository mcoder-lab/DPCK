/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_stm32_app.h
 *  @brief ARM Cortex-M / STM32 统一接入封装接口（零 HAL 依赖，供 CubeMX / Keil / IAR 直接调用）。
 */
#ifndef DPCK_STM32_APP_H
#define DPCK_STM32_APP_H

#include "dpck.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 系统初始化阶段调用（在启动 TIM/HRTIM 与 ADC 中断之前）。 */
dpc_status_t dpck_stm32_init(void);

/** @brief 在 ADC 注入转换完成中断（JEOC）或 HRTIM 更新中断中调用。 */
DPC_RAMFUNC dpc_f32_t dpck_stm32_fast_isr(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out);

#ifdef __cplusplus
}
#endif
#endif
