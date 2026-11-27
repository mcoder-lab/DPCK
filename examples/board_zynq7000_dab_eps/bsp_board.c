/* SPDX-License-Identifier: Apache-2.0 */
/** @file bsp_board.c
 *  @brief Xilinx Zynq-7000 隔离双向双有源桥 DAB EPS（48V <-> 44V）板级驱动与物理仿真桩。
 */
#include "dpc_board_bsp.h"

static dpc_f32_t           s_vpri = 48.0f;
static dpc_f32_t           s_vsec = 32.0f;
static dpc_f32_t           s_il   = 0.0f;
static dpc_board_pwm_cmd_t s_last_pwm;

dpc_status_t dpc_board_bsp_init(void)
{
    s_vpri     = 48.0f;
    s_vsec     = 32.0f;
    s_il       = 0.0f;
    s_last_pwm = (dpc_board_pwm_cmd_t){0};
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK - Xilinx Zynq-7000 DAB EPS PS/PL 初始化]
     * 将 out.bridge.inner（原边内移相）与 out.bridge.outer（桥间外移相）写入 PL 高精度移相 PWM IP。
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
    const dpc_f32_t ts = 50.0e-6f;
    if (s_last_pwm.pwm_enable != 0u)
    {
        const dpc_f32_t d_out  = s_last_pwm.phase_shift;
        const dpc_f32_t p_xfer = 2200.0f * d_out * (1.0f - 2.0f * ((d_out < 0.0f) ? -d_out : d_out));
        const dpc_f32_t i_out  = p_xfer / ((s_vsec > 10.0f) ? s_vsec : 10.0f);
        s_il                   = i_out;
        s_vsec += (ts / 1200.0e-6f) * (i_out - s_vsec / 12.0f);
    }
    frame->ch[0]        = s_vpri;
    frame->ch[1]        = s_vsec;
    frame->ch[2]        = s_il;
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
