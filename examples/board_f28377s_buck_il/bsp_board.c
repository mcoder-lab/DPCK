/* SPDX-License-Identifier: Apache-2.0 */
/** @file bsp_board.c
 *  @brief TI TMS320F28377S 三相交错并联 Buck（48V -> 12V）板级驱动与物理仿真桩。
 */
#include "dpc_board_bsp.h"

static dpc_f32_t           s_vout  = 0.0f;
static dpc_f32_t           s_il[3] = {0.0f, 0.0f, 0.0f};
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
    s_vout     = 0.0f;
    s_il[0]    = 0.0f;
    s_il[1]    = 0.0f;
    s_il[2]    = 0.0f;
    s_last_pwm = (dpc_board_pwm_cmd_t){0};
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK - TI F28377S 三相交错 Buck]
     * ePWM1/2/3 以 0° / 120° / 240° TBPHS 同步移相，按 mode_flags(bit0..2) 单独封波切相。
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
    const dpc_f32_t ts   = 10.0e-6f;
    const dpc_f32_t vin  = 48.0f;
    dpc_f32_t       isum = 0.0f;
    for (uint32_t i = 0u; i < 3u; ++i)
    {
        if ((s_last_pwm.pwm_enable != 0u) && (((s_last_pwm.mode_flags >> i) & 1u) != 0u))
        {
            s_il[i] += (ts / 47.0e-6f) * (vin * s_last_pwm.duty[i] - s_vout - 0.04f * s_il[i]);
        }
        else
        {
            s_il[i] *= 0.90f;
        }
        isum += s_il[i];
    }
    s_vout += (ts / 680.0e-6f) * (isum - s_vout / 1.0f);
    if (s_vout < 0.0f)
    {
        s_vout = 0.0f;
    }
    frame->ch[0]        = vin * (4095.0f / 80.0f);
    frame->ch[1]        = s_vout * (4095.0f / 25.0f);
    frame->ch[2]        = 2048.0f + s_il[0] * 100.0f;
    frame->ch[3]        = 2048.0f + s_il[1] * 100.0f;
    frame->ch[4]        = 2048.0f + s_il[2] * 100.0f;
    frame->sample_valid = 1u;
    frame->hw_trip      = 0u;
    frame->grid_ok      = 1u;
#else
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
