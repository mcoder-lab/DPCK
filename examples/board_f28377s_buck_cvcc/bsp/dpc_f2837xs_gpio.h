/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_gpio.h
 * @brief   TI TMS320F2837xS 参数化 GPIO 无毛刺外设复用、驱动器门控输出与 Input X-BAR TZ1 联锁驱动。
 */
#ifndef DPC_F2837XS_GPIO_H
#define DPC_F2837XS_GPIO_H

#include "L0/core/dpc_types.h"
#include "dpc_f2837xs_regs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 输入采样滤波限定模式。 */
#define DPC_F2837XS_GPIO_QSEL_SYNC   0u
#define DPC_F2837XS_GPIO_QSEL_6SAMP  2u
#define DPC_F2837XS_GPIO_QSEL_ASYNC  3u

/** @brief 按手册 MUX->GMUX->MUX 无毛刺顺序配置引脚外设复用编码（mux_code: bits[3:2]=GMUX, bits[1:0]=MUX）。 */
void dpc_f2837xs_gpio_set_mux(uint16_t pin, uint16_t mux_code);

/** @brief 配置输入引脚限定采样模式。 */
void dpc_f2837xs_gpio_set_qsel(uint16_t pin, uint16_t qsel);

/** @brief 在配置系统时钟前先行初始化外部 PWM 缓冲器门控输出脚为安全关断电平。 */
void dpc_f2837xs_gpio_init_output_safe(uint16_t pin, uint16_t safe_level, uint16_t disable_pullup);

/** @brief 原子置位或清零单个 GPIO 输出引脚电平。 */
void dpc_f2837xs_gpio_write_pin(uint16_t pin, uint16_t level);

/** @brief 读取单个 GPIO 引脚当前输入/输出数据位（返回 0 或 1）。 */
uint16_t dpc_f2837xs_gpio_read_pin(uint16_t pin);

/** @brief 将指定外部硬件保护联锁引脚绑定至 Input X-BAR INPUT1（即 ePWM 低有效 TZ1 源）。 */
void dpc_f2837xs_gpio_bind_tz1_input(uint16_t pin, uint16_t disable_pullup);

#ifdef __cplusplus
}
#endif

#endif /* DPC_F2837XS_GPIO_H */
