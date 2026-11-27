/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_board_bsp.h
 *  @brief DPCK 准上板电源实战工程统一硬件抽象（BSP）契约。
 *  @details
 *    默认宏 DPC_BOARD_USE_SIM_PLANT = 1：启用内置物理被控对象模型，零硬件依赖、开箱即闭环自检；
 *    实板上电前将 DPC_BOARD_USE_SIM_PLANT 置 0，并在 bsp_board.c 的 [BSP HOOK] 处填入真实
 *    ADC 采样寄存器、ePWM / PL AXI-PWM 比较寄存器与硬件 TripZone / CMPSS 封波逻辑即可上板运行。
 */
#ifndef DPC_BOARD_BSP_H
#define DPC_BOARD_BSP_H

#include "dpck.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef DPC_BOARD_USE_SIM_PLANT
/** 1 = 内置物理闭环仿真（开箱自检/HIL 验证）；0 = 实板硬件寄存器模式（C2000Ware / Vitis BSP）。 */
#define DPC_BOARD_USE_SIM_PLANT 1u
#endif

/** 原始 12/16-bit ADC 通道快照（最多支持 8 通道同拍触发采样）。 */
typedef struct
{
    dpc_f32_t ch[8];       /**< 原始 ADC 码值（或标定前电压量）。 */
    uint32_t  sample_valid;/**< 同拍转换完成且无溢出标志（1 有效）。 */
    uint32_t  hw_trip;     /**< 硬件比较器 / TripZone / 驱动 FAULT 引脚状态（1 表示硬件跳闸）。 */
    uint32_t  grid_ok;     /**< 电网/母线预充继电器闭合许可（1 许可）。 */
} dpc_board_adc_frame_t;

/** 统一 PWM 输出命令结构（兼容移相全桥/LLC/图腾柱/交错/三相桥）。 */
typedef struct
{
    dpc_f32_t freq_hz;     /**< 开关频率 [Hz]（定频拓扑可填额定值）。 */
    dpc_f32_t duty[4];     /**< 最多 4 路桥臂占空比 [0, 1]。 */
    dpc_f32_t phase_shift; /**< 移相度或外移相角 [-]。 */
    dpc_f32_t inner_phase; /**< 扩展移相内移相角（可选）。 */
    uint32_t  mode_flags;  /**< 拓扑特定模式位（如半桥/SR/工频臂极性/方向）。 */
    uint32_t  pwm_enable;  /**< 主发波总许可（0 必须立即硬件封波）。 */
} dpc_board_pwm_cmd_t;

/** @brief 硬件看门狗关闭、时钟/ADC/ePWM/PL-AXI 初始化与安全封波。 */
dpc_status_t dpc_board_bsp_init(void);

/** @brief 同拍读取 ADC 采样与硬件 TripZone/联锁状态（仿真模式下推进物理被控对象一拍）。 */
void dpc_board_bsp_read_adc(dpc_board_adc_frame_t *frame);

/** @brief 将本拍控制输出写入硬件 PWM 影子寄存器（或送入仿真模型）。 */
void dpc_board_bsp_write_pwm(const dpc_board_pwm_cmd_t *cmd);

/** @brief 紧急硬件封波（强制拉低所有驱动输出并置位软件 TripZone）。 */
void dpc_board_bsp_force_pwm_off(void);

/** @brief 慢环周期调用：LED 心跳、预充继电器状态更新与串口/JTAG 遥测钩子。 */
void dpc_board_bsp_slow_housekeeping(uint32_t app_state, uint32_t faults, dpc_f32_t v_bus, dpc_f32_t i_out);

#ifdef __cplusplus
}
#endif
#endif
