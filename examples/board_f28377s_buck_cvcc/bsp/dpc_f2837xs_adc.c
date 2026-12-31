/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_adc.c
 * @brief   TI TMS320F2837xS 16位差分 / 12位单端 ADC OTP 修调装载与连续触发驱动实现。
 */
#include "dpc_f2837xs_adc.h"
#include "dpc_f2837xs_sys.h"
#include <stddef.h>

static void dpc_priv_f2837xs_adc_apply_mode(uint32_t adc_base, uint32_t otp_inl_addr, uint32_t otp_off_addr,
                                            uint16_t is_16bit_diff)
{
    if (DPC_HWREGH(otp_inl_addr) != UINT16_C(0xFFFF))
    {
        DPC_HWREG(adc_base + DPC_F2837XS_ADC_INLTRIM1_O)      = DPC_HWREG(otp_inl_addr + 0u);
        DPC_HWREG(adc_base + DPC_F2837XS_ADC_INLTRIM2_O)      = DPC_HWREG(otp_inl_addr + 2u);
        DPC_HWREG(adc_base + DPC_F2837XS_ADC_INLTRIM2_O + 2u) = DPC_HWREG(otp_inl_addr + 4u);
    }
    const uint16_t otp_off = DPC_HWREGH(otp_off_addr);
    if ((otp_off != UINT16_C(0xFFFF)) && (otp_off != UINT16_C(0x0000)))
    {
        DPC_HWREGH(adc_base + DPC_F2837XS_ADC_OFFTRIM_O) = otp_off & UINT16_C(0x00FF);
    }

    if (is_16bit_diff != 0u)
    {
        /* PRESCALE=6 (ADCCLK=50MHz @ 200MHz SYSCLK), RESOLUTION=1 (16-bit), SIGNALMODE=1 (Differential)。 */
        DPC_HWREGH(adc_base + DPC_F2837XS_ADC_CTL2_O) = UINT16_C(0x00C6);
    }
    else
    {
        /* 12-bit 单端模式下按 TI 器件手册清除部分 INL 高字修调位，防止 12 位积分非线性偏移。 */
        DPC_HWREG(adc_base + DPC_F2837XS_ADC_INLTRIM1_O) &= UINT32_C(0x0000FFFF);
        DPC_HWREG(adc_base + DPC_F2837XS_ADC_INLTRIM2_O) &= UINT32_C(0x0000FFFF);
        DPC_HWREG(adc_base + DPC_F2837XS_ADC_INLTRIM4_O) &= UINT32_C(0x0000FFFF);
        DPC_HWREG(adc_base + DPC_F2837XS_ADC_INLTRIM5_O) &= UINT32_C(0x0000FFFF);
        DPC_HWREGH(adc_base + DPC_F2837XS_ADC_CTL2_O) = UINT16_C(0x0006);
    }
}

void dpc_f2837xs_adc_powerup_ab(uint16_t adca_16bit_diff, uint16_t adcb_16bit_diff, uint16_t adca_hi_pri_count,
                                uint16_t adcb_hi_pri_count)
{
    DPC_C28X_EALLOW();
    dpc_priv_f2837xs_adc_apply_mode(DPC_F2837XS_ADCA_BASE, DPC_F2837XS_OTP_ADCA_INLTRIM_ADDR,
                                    DPC_F2837XS_OTP_ADCA_OFFTRIM_16B, adca_16bit_diff);
    dpc_priv_f2837xs_adc_apply_mode(DPC_F2837XS_ADCB_BASE, DPC_F2837XS_OTP_ADCB_INLTRIM_ADDR,
                                    DPC_F2837XS_OTP_ADCB_OFFTRIM_12B, adcb_16bit_diff);

    /* INTPULSEPOS=1（转换结果锁存时刻发中断脉冲），ADCPWDNZ=1 上电。 */
    DPC_HWREGH(DPC_F2837XS_ADCA_BASE + DPC_F2837XS_ADC_CTL1_O) = UINT16_C(0x0084);
    DPC_HWREGH(DPC_F2837XS_ADCB_BASE + DPC_F2837XS_ADC_CTL1_O) = UINT16_C(0x0084);
    DPC_C28X_EDIS();

    /* 按数据手册要求模拟核上电至少等待 1000 us 稳定时间。 */
    dpc_f2837xs_sys_delay_us(UINT32_C(1200));

    DPC_C28X_EALLOW();
    DPC_HWREGH(DPC_F2837XS_ADCA_BASE + DPC_F2837XS_ADC_SOCPRICTL_O) = adca_hi_pri_count & UINT16_C(0x001F);
    DPC_HWREGH(DPC_F2837XS_ADCB_BASE + DPC_F2837XS_ADC_SOCPRICTL_O) = adcb_hi_pri_count & UINT16_C(0x001F);
    DPC_HWREGH(DPC_F2837XS_ADCA_BASE + DPC_F2837XS_ADC_SOCOVFCLR_O) = UINT16_C(0xFFFF);
    DPC_HWREGH(DPC_F2837XS_ADCB_BASE + DPC_F2837XS_ADC_SOCOVFCLR_O) = UINT16_C(0xFFFF);
    DPC_C28X_EDIS();
}

void dpc_f2837xs_adc_cfg_socs(uint32_t adc_base, const dpc_f2837xs_adc_soc_cfg_t *socs, uint16_t count)
{
    if (socs == NULL)
    {
        return;
    }
    DPC_C28X_EALLOW();
    for (uint16_t i = 0u; i < count; ++i)
    {
        const uint16_t idx = socs[i].soc_index & UINT16_C(0x000F);
        const uint32_t ctl = ((socs[i].trig_sel & UINT32_C(0x1F)) << 20u) |
                             (((uint32_t)socs[i].channel & UINT32_C(0x0F)) << 15u) |
                             ((uint32_t)socs[i].acqps & UINT32_C(0x1FF));
        DPC_HWREG(adc_base + DPC_F2837XS_ADC_SOC0CTL_O + ((uint32_t)idx * 2u)) = ctl;
    }
    DPC_C28X_EDIS();
}

void dpc_f2837xs_adc_enable_continuous_int1(uint32_t adc_base, uint16_t eoc_index)
{
    DPC_C28X_EALLOW();
    DPC_HWREGH(adc_base + DPC_F2837XS_ADC_INTSEL1N2_O) = UINT16_C(0x0060) | (eoc_index & UINT16_C(0x000F));
    DPC_HWREGH(adc_base + DPC_F2837XS_ADC_INTFLGCLR_O) = UINT16_C(0x000F);
    DPC_HWREGH(adc_base + DPC_F2837XS_ADC_INTOVFCLR_O) = UINT16_C(0x000F);
    DPC_C28X_EDIS();
}

uint16_t dpc_f2837xs_adc_read_soc_overflow(uint32_t adc_base, uint16_t clear_after_read)
{
    const uint16_t ovf = DPC_HWREGH(adc_base + DPC_F2837XS_ADC_SOCOVF_O);
    if (clear_after_read != 0u)
    {
        DPC_C28X_EALLOW();
        DPC_HWREGH(adc_base + DPC_F2837XS_ADC_SOCOVFCLR_O) = UINT16_C(0xFFFF);
        DPC_C28X_EDIS();
    }
    return ovf;
}
