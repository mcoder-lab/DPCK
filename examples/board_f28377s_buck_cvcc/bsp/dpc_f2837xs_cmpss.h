/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_cmpss.h
 * @brief   TI TMS320F2837xS 片内模拟比较器（CMPSS）数字多数表决毛刺滤波与 EPWM X-BAR TRIP4 汇总保护驱动。
 */
#ifndef DPC_F2837XS_CMPSS_H
#define DPC_F2837XS_CMPSS_H

#include "L0/core/dpc_types.h"
#include "dpc_f2837xs_regs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 单路片内模拟比较器高侧保护配置描述符。 */
typedef struct
{
    uint32_t cmpss_base;     /**< CMPSS1..4 寄存器基址。 */
    uint16_t dac_hi_code;    /**< 12-bit 高侧保护阈值（0..4095，参考 VDDA）。 */
    uint16_t xbar_mux_index; /**< 对应 EPWM X-BAR TRIP4 的 MUX 索引（CMPSS1=0, CMPSS2=2, CMPSS3=4, CMPSS4=6）。 */
    uint32_t status_bit;     /**< 应用自定义锁存状态掩码位。 */
} dpc_f2837xs_cmpss_chan_t;

/** @brief 初始化一组 CMPSS 高侧比较器（2x 迟滞 + 200MHz 24/32 数字多数表决抗开关毛刺）并路由至 TRIP4。 */
void dpc_f2837xs_cmpss_init_high_channels(const dpc_f2837xs_cmpss_chan_t *chans, uint16_t count,
                                          uint16_t route_to_trip4);

/** @brief 读取已锁存的 CMPSS 高侧比较器触发掩码。 */
uint32_t dpc_f2837xs_cmpss_get_latched(const dpc_f2837xs_cmpss_chan_t *chans, uint16_t count);

/** @brief 清除全部已配置 CMPSS 通道的数字滤波锁存状态。 */
void dpc_f2837xs_cmpss_clear_latched(const dpc_f2837xs_cmpss_chan_t *chans, uint16_t count);

#ifdef __cplusplus
}
#endif

#endif /* DPC_F2837XS_CMPSS_H */
