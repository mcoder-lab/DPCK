/* SPDX-License-Identifier: Apache-2.0 */
/** @file bsp_board.c
 *  @brief Xilinx Zynq-7000 三相三电平 Vienna PFC（380Vac -> 720Vdc）板级驱动与物理仿真桩。
 *  @details
 *    DPC_BOARD_USE_SIM_PLANT = 1：内置三相电网 + 分裂母线物理被控对象模型，开箱闭环自检；
 *    DPC_BOARD_USE_SIM_PLANT = 0：对接 Zynq PS/PL AXI-Lite PWM IP 核、PL ADC-DMA 与硬件急停 IRQ。
 */
#include "dpc_board_bsp.h"
#include <math.h>

static dpc_f32_t           s_theta = 0.0f;
static dpc_f32_t           s_vp    = 345.0f;
static dpc_f32_t           s_vn    = 335.0f;
static dpc_abc_f32_t       s_iabc  = {0.0f, 0.0f, 0.0f};
static dpc_board_pwm_cmd_t s_last_pwm;

dpc_status_t dpc_board_bsp_init(void)
{
    s_theta    = 0.0f;
    s_vp       = 345.0f;
    s_vn       = 335.0f;
    s_iabc     = (dpc_abc_f32_t){0.0f, 0.0f, 0.0f};
    s_last_pwm = (dpc_board_pwm_cmd_t){0};
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK - Xilinx Zynq-7000 PS/PL 初始化]
     * 1. XScuGic 注册 PL 侧 PWM 载波过零中断（IRQ_F2P[0]，20kHz）至 dpck_board_fast_isr；
     * 2. 配置 PL AXI-PWM IP 核：三路双向开关占空比寄存器 BASE+0x10/14/18，死区与硬件封波 BASE+0x00；
     * 3. 启动 PL 同步采样 ADC（AD7606 / XADC DMA）读取三相网压、三相电流及上下分裂母线电压。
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
    const dpc_f32_t ts   = 50.0e-6f;
    const dpc_f32_t vga  = 311.127f * cosf(s_theta);
    const dpc_f32_t vgb  = 311.127f * cosf(s_theta - (2.0f * DPC_PI_F32 / 3.0f));
    const dpc_f32_t vgc  = 311.127f * cosf(s_theta + (2.0f * DPC_PI_F32 / 3.0f));
    if (s_last_pwm.pwm_enable != 0u)
    {
        const dpc_f32_t vdc = s_vp + s_vn;
        const dpc_f32_t ma  = s_last_pwm.duty[0];
        const dpc_f32_t mb  = s_last_pwm.duty[1];
        const dpc_f32_t mc  = s_last_pwm.duty[2];
        const dpc_f32_t m0  = (ma + mb + mc) / 3.0f;
        const dpc_f32_t vra = 0.5f * vdc * (ma - m0);
        const dpc_f32_t vrb = 0.5f * vdc * (mb - m0);
        const dpc_f32_t vrc = 0.5f * vdc * (mc - m0);
        s_iabc.a += (ts / 1.5e-3f) * (vga - vra - 0.12f * s_iabc.a);
        s_iabc.b += (ts / 1.5e-3f) * (vgb - vrb - 0.12f * s_iabc.b);
        s_iabc.c += (ts / 1.5e-3f) * (vgc - vrc - 0.12f * s_iabc.c);

        const dpc_f32_t p_in = vga * s_iabc.a + vgb * s_iabc.b + vgc * s_iabc.c;
        const dpc_f32_t i_dc = p_in / ((vdc > 100.0f) ? vdc : 100.0f);
        const dpc_f32_t i_ld = vdc / 120.0f;
        const dpc_f32_t dv   = (ts / 2200.0e-6f) * (i_dc - i_ld);
        const dpc_f32_t bal  = 0.002f * s_last_pwm.phase_shift * (s_vp - s_vn + 20.0f);
        s_vp += 0.5f * dv + bal;
        s_vn += 0.5f * dv - bal;
    }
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
    frame->ch[6]        = s_vp;
    frame->ch[7]        = s_vn;
    frame->sample_valid = 1u;
    frame->hw_trip      = 0u;
    frame->grid_ok      = 1u;
#else
    /* [BSP HOOK] 从 PL AXI-ADC 寄存器读取三相网压、三相电流、上下分裂母线与硬件急停状态 */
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
    /* [BSP HOOK] Xil_Out32(AXI_PWM_BASE + 0x10, duty_sw_ticks); 并控制硬件总使能位 */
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
