/* SPDX-License-Identifier: Apache-2.0 */
/** @file bsp_board.c
 *  @brief TI TMS320F28377S 双向 CLLC 谐振变换器（400V <-> 48V）板级驱动与物理仿真桩。
 */
#include "dpc_board_bsp.h"

static dpc_f32_t           s_v_pri = 400.0f;
static dpc_f32_t           s_v_sec = 42.0f;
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
    s_v_pri    = 400.0f;
    s_v_sec    = 42.0f;
    s_last_pwm = (dpc_board_pwm_cmd_t){0};
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK - TI F28377S 双向 CLLC 硬件初始化]
     * 1. ePWM1/2（原边全桥），ePWM3/4（副边全桥）通过 SYNCO/SYNCI 共频锁相；
     * 2. 正向时 ePWM1/2 主动变频移相，ePWM3/4 按 sec_sr_enable 开启同步整流；
     * 3. 反向时先由 DEAD_DWELL 全封波消磁，再由 ePWM3/4 主动发波、ePWM1/2 做 SR。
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
    if (s_last_pwm.pwm_enable != 0u)
    {
        const dpc_f32_t f_norm = (s_last_pwm.freq_hz > 1000.0f) ? (s_last_pwm.freq_hz / 100000.0f) : 1.8f;
        const dpc_f32_t gain   = 1.20f / (0.35f + 0.85f * f_norm);
        if ((s_last_pwm.mode_flags & 1u) != 0u) /* 原边主动（正向） */
        {
            const dpc_f32_t v_eq = (s_v_pri / 8.0f) * s_last_pwm.phase_shift * gain;
            s_v_sec += 0.08f * (v_eq - s_v_sec);
        }
        else if ((s_last_pwm.mode_flags & 2u) != 0u) /* 副边主动（反向） */
        {
            const dpc_f32_t v_eq = (s_v_sec * 8.0f) * s_last_pwm.phase_shift * gain;
            s_v_pri += 0.08f * (v_eq - s_v_pri);
        }
    }
    frame->ch[0]        = s_v_pri * (4095.0f / 500.0f);
    frame->ch[1]        = s_v_sec * (4095.0f / 80.0f);
    frame->ch[2]        = 2048.0f + 5.0f * 40.0f;
    frame->ch[3]        = 2048.0f + 40.0f * 10.0f;
    frame->sample_valid = 1u;
    frame->hw_trip      = 0u;
    frame->grid_ok      = 1u;
#else
    frame->ch[0]        = 0.0f;
    frame->ch[1]        = 0.0f;
    frame->ch[2]        = 2048.0f;
    frame->ch[3]        = 2048.0f;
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
