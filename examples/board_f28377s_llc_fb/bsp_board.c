/* SPDX-License-Identifier: Apache-2.0 */
/** @file bsp_board.c
 *  @brief TI TMS320F28377S 全桥 LLC（400V -> 48V）板级驱动与物理被控对象仿真桩。
 *  @details
 *    DPC_BOARD_USE_SIM_PLANT = 1：内置全桥 LLC 谐振腔增益模型，上电即闭环自检；
 *    DPC_BOARD_USE_SIM_PLANT = 0：接入实板 ePWM1/2（原边全桥移相/变频）、ePWM3/4（副边 SR）
 *                                 与 ADCA/ADCB 采样寄存器 + CMPSS/TripZone 硬件封波。
 */
#include "dpc_board_bsp.h"

static dpc_f32_t s_sim_vin   = 400.0f;
static dpc_f32_t s_sim_vout  = 12.0f;
static dpc_f32_t s_sim_ires  = 0.0f;
static dpc_f32_t s_sim_load  = 0.45f;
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
    s_sim_vin  = 400.0f;
    s_sim_vout = 12.0f;
    s_sim_ires = 0.0f;
    s_sim_load = 0.45f;
    s_last_pwm = (dpc_board_pwm_cmd_t){0};

#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK - TI F28377S 实板初始化]
     * 1. SysCtrl / PLL 200MHz 配置，EPWMCLK = 100MHz；
     * 2. ePWM1（超前臂）/ ePWM2（滞后臂）：TBPRD = 100e6 / (2 * freq_hz)，TBPHS = phase_shift * TBPRD；
     * 3. ePWM3/4（副边同步整流 SR）：默认 TZFRC 强制拉低，待 out.sr_enable==1 时解除封波；
     * 4. CMPSS1 谐振腔峰值过流保护经 ePWM X-BAR 联锁至 DCxEVT1 逐周期/锁存 TripZone；
     * 5. ADCA SOC0(Vin)/SOC1(Vout)/SOC2(Ires) 由 ePWM1 CTR=ZERO 同步触发，EOC 触发快环 ISR。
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
    /* 推进全桥 LLC 谐振腔增益模型：V_eq = (Vin / n) * bridge_scale * phase_shift * M(f_sw/f_r) */
    if (s_last_pwm.pwm_enable != 0u)
    {
        const dpc_f32_t b_scale = ((s_last_pwm.mode_flags & 1u) != 0u) ? 1.0f : 0.5f;
        const dpc_f32_t f_norm  = (s_last_pwm.freq_hz > 1000.0f) ? (s_last_pwm.freq_hz / 100000.0f) : 1.8f;
        const dpc_f32_t gain    = 1.18f / (0.35f + 0.83f * f_norm);
        const dpc_f32_t v_eq    = (s_sim_vin / 8.0f) * b_scale * s_last_pwm.phase_shift * gain;
        s_sim_vout += 0.06f * (v_eq - s_sim_vout);
        s_sim_ires = 4.0f + 12.0f * s_sim_load;
    }
    else
    {
        s_sim_vout *= 0.998f;
        s_sim_ires = 0.0f;
    }
    /* 将物理量编码为模拟 12-bit ADC 原始码（由主程序 dpc_adc_cal_f32_t 还原） */
    frame->ch[0]        = s_sim_vin * (4095.0f / 500.0f);  /* Vin:  0~500V  */
    frame->ch[1]        = s_sim_vout * (4095.0f / 80.0f);  /* Vout: 0~80V   */
    frame->ch[2]        = 2048.0f + s_sim_ires * 40.0f;    /* Ires: ±50A    */
    frame->ch[3]        = s_sim_load * 4095.0f;            /* Load: 0~1.0   */
    frame->sample_valid = 1u;
    frame->hw_trip      = 0u;
    frame->grid_ok      = 1u;
#else
    /* [BSP HOOK - 实板 ADC 读取]
     * frame->ch[0] = (dpc_f32_t)AdcaResultRegs.ADCRESULT0;
     * frame->ch[1] = (dpc_f32_t)AdcaResultRegs.ADCRESULT1;
     * frame->ch[2] = (dpc_f32_t)AdcbResultRegs.ADCRESULT0;
     * frame->ch[3] = (dpc_f32_t)AdcbResultRegs.ADCRESULT1;
     * frame->hw_trip = (EPwm1Regs.TZFLG.bit.OST != 0u) ? 1u : 0u;
     */
    frame->ch[0]        = 0.0f;
    frame->ch[1]        = 0.0f;
    frame->ch[2]        = 2048.0f;
    frame->ch[3]        = 0.0f;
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
    /* [BSP HOOK - 实板 ePWM 影子寄存器写入]
     * if (cmd->pwm_enable == 0u) { dpc_board_bsp_force_pwm_off(); return; }
     * const uint16_t tbprd = (uint16_t)(50000000.0f / cmd->freq_hz);
     * const uint16_t tbphs = (uint16_t)((1.0f - cmd->phase_shift) * (dpc_f32_t)tbprd);
     * EPwm1Regs.TBPRD = tbprd; EPwm1Regs.CMPA.bit.CMPA = tbprd >> 1;
     * EPwm2Regs.TBPRD = tbprd; EPwm2Regs.TBPHS.bit.TBPHS = tbphs;
     * SR 使能位 = (cmd->mode_flags >> 1u) & 1u；半桥/全桥位 = cmd->mode_flags & 1u。
     */
#endif
}

void dpc_board_bsp_force_pwm_off(void)
{
    s_last_pwm.pwm_enable = 0u;
#if !DPC_BOARD_USE_SIM_PLANT
    /* [BSP HOOK] EPwm1Regs.TZFRC.bit.OST = 1u; EPwm2/3/4 同步封波 */
#endif
}

void dpc_board_bsp_slow_housekeeping(uint32_t app_state, uint32_t faults, dpc_f32_t v_bus, dpc_f32_t i_out)
{
    (void)app_state;
    (void)faults;
    (void)v_bus;
    (void)i_out;
    /* [BSP HOOK] 慢环 1kHz：LED 状态灯闪烁、CAN/SCI 遥测帧发送与故障恢复按键扫描 */
}
