/* SPDX-License-Identifier: Apache-2.0 */
/** @file bsp_board.c
 *  @brief TI TMS320F28377S 单相图腾柱无桥 PFC（220Vac -> 400Vdc）板级驱动与物理仿真桩。
 */
#include "dpc_board_bsp.h"
#include <math.h>

static dpc_f32_t           s_theta     = 0.0f;
static dpc_f32_t           s_vbus      = 350.0f;
static dpc_f32_t           s_il        = 0.0f;
static dpc_board_pwm_cmd_t s_last_pwm;

static void f28377s_disable_watchdog(void)
{
#ifdef __TMS320C28XX__
    volatile uint16_t *const wdcr = (volatile uint16_t *)0x007029u;
    __eallow();
    *wdcr = 0x0068u;
    __edis();
#endif
}

dpc_status_t dpc_board_bsp_init(void)
{
    f28377s_disable_watchdog();
    s_theta    = 0.0f;
    s_vbus     = 350.0f;
    s_il       = 0.0f;
    s_last_pwm = (dpc_board_pwm_cmd_t){0};
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK - TI F28377S 图腾柱 PFC 硬件初始化]
     * 1. ePWM1（高频 SiC/GaN 桥臂 65kHz，死区 150ns）；
     * 2. ePWM2（工频低频臂，软件强制高/低，严格服从 out.lf_positive/lf_negative/blanking）；
     * 3. CMPSS1 交流电感逐周期过流封波，防过零电流尖峰击穿。
     */
#endif
    dpc_board_bsp_force_pwm_off();
    return DPC_OK;
}

void dpc_board_bsp_read_adc(dpc_board_adc_frame_t *frame)
{
    if (frame == NULL)
    {
        return;
    }
#if DPC_BOARD_USE_SIM_PLANT
    const dpc_f32_t ts  = 50.0e-6f;
    const dpc_f32_t vac = 311.127f * sinf(s_theta);
    if (s_last_pwm.pwm_enable != 0u)
    {
        const dpc_f32_t sign    = (vac >= 0.0f) ? 1.0f : -1.0f;
        const dpc_f32_t d_prime = 1.0f - s_last_pwm.duty[0];
        const dpc_f32_t v_sw    = sign * d_prime * s_vbus;
        s_il += (ts / 1.2e-3f) * (vac - v_sw - 0.1f * s_il);
        const dpc_f32_t i_dc = sign * d_prime * s_il;
        s_vbus += (ts / 1000.0e-6f) * (i_dc - s_vbus / 200.0f);
    }
    s_theta += 314.159265f * ts;
    if (s_theta >= DPC_TWO_PI_F32)
    {
        s_theta -= DPC_TWO_PI_F32;
    }
    frame->ch[0]        = 2048.0f + vac * 4.5f;         /* Vac:  ±450V */
    frame->ch[1]        = s_vbus * (4095.0f / 520.0f);  /* Vbus: 0~520V */
    frame->ch[2]        = 2048.0f + s_il * 50.0f;       /* IL:   ±40A   */
    frame->sample_valid = 1u;
    frame->hw_trip      = 0u;
    frame->grid_ok      = 1u;
#else
    /* [BSP HOOK] 读取 ADCA/B Vac、Vbus、IL 采样与硬件 TZ 标志 */
    frame->ch[0]        = 2048.0f;
    frame->ch[1]        = 0.0f;
    frame->ch[2]        = 2048.0f;
    frame->sample_valid = 0u;
    frame->hw_trip      = 1u;
    frame->grid_ok      = 0u;
#endif
}

void dpc_board_bsp_write_pwm(const dpc_board_pwm_cmd_t *cmd)
{
    if (cmd == NULL)
    {
        dpc_board_bsp_force_pwm_off();
        return;
    }
    s_last_pwm = *cmd;
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK] 写高频臂占空比 cmd->duty[0]；按 mode_flags(bit0=lf_pos, bit1=lf_neg, bit2=blanking) 控工频臂 */
#endif
}

void dpc_board_bsp_force_pwm_off(void)
{
    s_last_pwm.pwm_enable = 0u;
}

void dpc_board_bsp_slow_housekeeping(uint32_t app_state, uint32_t faults, dpc_f32_t v_bus, dpc_f32_t i_out)
{
    (void)app_state;
    (void)faults;
    (void)v_bus;
    (void)i_out;
}
