/* SPDX-License-Identifier: Apache-2.0 */
/** @file bsp_board.c
 *  @brief Xilinx Zynq-7000 三相两电平双向 AFE（380Vac <-> 700Vdc）板级驱动与物理仿真桩。
 */
#include "dpc_board_bsp.h"
#include <math.h>

static dpc_f32_t           s_theta = 0.0f;
static dpc_f32_t           s_vdc   = 650.0f;
static dpc_abc_f32_t       s_iabc  = {0.0f, 0.0f, 0.0f};
static uint32_t            s_tick  = 0u;
static dpc_board_pwm_cmd_t s_last_pwm;

dpc_status_t dpc_board_bsp_init(void)
{
    s_theta    = 0.0f;
    s_vdc      = 650.0f;
    s_iabc     = (dpc_abc_f32_t){0.0f, 0.0f, 0.0f};
    s_tick     = 0u;
    s_last_pwm = (dpc_board_pwm_cmd_t){0};
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK - Xilinx Zynq-7000 AFE PS/PL 初始化]
     * 配置 PL 三相六管互补 SVPWM IP 核（带硬件死区与 DESAT 急停封波）及 10kHz IRQ_F2P。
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
    const dpc_f32_t ts  = 100.0e-6f;
    const dpc_f32_t vga = 311.127f * cosf(s_theta);
    const dpc_f32_t vgb = 311.127f * cosf(s_theta - (2.0f * DPC_PI_F32 / 3.0f));
    const dpc_f32_t vgc = 311.127f * cosf(s_theta + (2.0f * DPC_PI_F32 / 3.0f));
    if (s_last_pwm.pwm_enable != 0u)
    {
        const dpc_f32_t d_avg = (s_last_pwm.duty[0] + s_last_pwm.duty[1] + s_last_pwm.duty[2]) / 3.0f;
        const dpc_f32_t vra   = (s_last_pwm.duty[0] - d_avg) * s_vdc;
        const dpc_f32_t vrb   = (s_last_pwm.duty[1] - d_avg) * s_vdc;
        const dpc_f32_t vrc   = (s_last_pwm.duty[2] - d_avg) * s_vdc;
        s_iabc.a += (ts / 3.0e-3f) * (vga - vra - 0.15f * s_iabc.a);
        s_iabc.b += (ts / 3.0e-3f) * (vgb - vrb - 0.15f * s_iabc.b);
        s_iabc.c += (ts / 3.0e-3f) * (vgc - vrc - 0.15f * s_iabc.c);

        /* 前 1500 拍阻性带载（整流），后半程倒灌再生电流（回馈电网） */
        const dpc_f32_t i_load = (s_tick < 1500u) ? 6.0f : -6.0f;
        const dpc_f32_t i_conv = s_last_pwm.duty[0] * s_iabc.a + s_last_pwm.duty[1] * s_iabc.b +
                                 s_last_pwm.duty[2] * s_iabc.c;
        s_vdc += (ts / 2200.0e-6f) * (i_conv - i_load);
    }
    ++s_tick;
    s_theta += 314.159265f * ts;
    if (s_theta >= DPC_TWO_PI_F32)
    {
        s_theta -= DPC_TWO_PI_F32;
    }
    frame->ch[0]        = vga;
    frame->ch[1]        = vgb;
    frame->ch[2]        = vgc;
    frame->ch[3]        = s_iabc.a;
    frame->ch[4]        = s_iabc.b;
    frame->ch[5]        = s_iabc.c;
    frame->ch[6]        = s_vdc;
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
