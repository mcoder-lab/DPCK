/* SPDX-License-Identifier: Apache-2.0 */
/** @file bsp_board.c
 *  @brief Xilinx Zynq-7000 构网型三相储能 PCS（VSG + 虚拟阻抗 + 预同步）板级驱动与仿真桩。
 */
#include "dpc_board_bsp.h"
#include <math.h>

static dpc_abc_f32_t       s_vc   = {0.0f, 0.0f, 0.0f};
static dpc_abc_f32_t       s_io   = {0.0f, 0.0f, 0.0f};
static dpc_f32_t           s_vdc  = 750.0f;
static dpc_board_pwm_cmd_t s_last_pwm;

dpc_status_t dpc_board_bsp_init(void)
{
    s_vc       = (dpc_abc_f32_t){0.0f, 0.0f, 0.0f};
    s_io       = (dpc_abc_f32_t){0.0f, 0.0f, 0.0f};
    s_vdc      = 750.0f;
    s_last_pwm = (dpc_board_pwm_cmd_t){0};
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK - Xilinx Zynq-7000 构网 PCS PS/PL 初始化]
     * 配置 PL 三相 SVPWM 核（10kHz）、并网接触器继电器 GPIO（sync_ready 驱动）及同步 ADC。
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
    const dpc_f32_t ts = 100.0e-6f;
    if (s_last_pwm.pwm_enable != 0u)
    {
        const dpc_f32_t d_avg = (s_last_pwm.duty[0] + s_last_pwm.duty[1] + s_last_pwm.duty[2]) / 3.0f;
        const dpc_f32_t via   = (s_last_pwm.duty[0] - d_avg) * s_vdc;
        const dpc_f32_t vib   = (s_last_pwm.duty[1] - d_avg) * s_vdc;
        const dpc_f32_t vic   = (s_last_pwm.duty[2] - d_avg) * s_vdc;
        s_io.a += (ts / 2.0e-3f) * (via - s_vc.a - 0.1f * s_io.a);
        s_io.b += (ts / 2.0e-3f) * (vib - s_vc.b - 0.1f * s_io.b);
        s_io.c += (ts / 2.0e-3f) * (vic - s_vc.c - 0.1f * s_io.c);
        s_vc.a += (ts / 120.0e-6f) * (s_io.a - s_vc.a / 30.0f);
        s_vc.b += (ts / 120.0e-6f) * (s_io.b - s_vc.b / 30.0f);
        s_vc.c += (ts / 120.0e-6f) * (s_io.c - s_vc.c / 30.0f);
    }
    frame->ch[0]        = s_vc.a;
    frame->ch[1]        = s_vc.b;
    frame->ch[2]        = s_vc.c;
    frame->ch[3]        = s_io.a;
    frame->ch[4]        = s_io.b;
    frame->ch[5]        = s_io.c;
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
