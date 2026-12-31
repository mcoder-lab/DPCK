/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_sys.c
 * @brief   TI TMS320F2837xS 200 MHz 时钟、Flash 零等待段搬运、eCAP1/Timer 时基与看门狗驱动实现。
 */
#include "dpc_f2837xs_sys.h"

#if defined(__TMS320C28XX__)
extern uint16_t RamfuncsLoadStart;
extern uint16_t RamfuncsLoadSize;
extern uint16_t RamfuncsRunStart;
#endif

DPC_RAMFUNC static void dpc_priv_f2837xs_init_flash_200mhz(void)
{
    DPC_C28X_EALLOW();
    DPC_HWREG(DPC_F2837XS_FLASH0_CTRL_BASE + DPC_F2837XS_FLASH_FBAC_O)       = UINT32_C(0x00000000);
    DPC_HWREG(DPC_F2837XS_FLASH0_CTRL_BASE + DPC_F2837XS_FLASH_FBFALLBACK_O) = UINT32_C(0x00000003);
    DPC_HWREG(DPC_F2837XS_FLASH0_CTRL_BASE + DPC_F2837XS_FLASH_FRDCNTL_O)    = (UINT32_C(3) << 8u);
    DPC_HWREG(DPC_F2837XS_FLASH0_CTRL_BASE + DPC_F2837XS_FLASH_FRD_INTF_O)   = UINT32_C(0x00000003);
    DPC_HWREGH(DPC_F2837XS_FLASH0_ECC_BASE + DPC_F2837XS_FLASH_ECC_ENABLE_O) = UINT16_C(0x000A);
    DPC_C28X_EDIS();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
}

static void dpc_priv_f2837xs_init_pll_200mhz(uint32_t xtal_hz)
{
    /* 支持标准 20 MHz 外部晶振（IMULT=20）与 LaunchPad 10 MHz 外部晶振（IMULT=40）锁相至 400 MHz VCO / 2 = 200 MHz。 */
    const uint32_t imult = (xtal_hz == UINT32_C(10000000)) ? UINT32_C(40) : UINT32_C(20);

    DPC_C28X_EALLOW();
    DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SYSPLLCTL1_O) &= ~UINT32_C(0x00000002);
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SYSCLKDIVSEL_O) = UINT32_C(0x00000002);

    DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SRCCTL1_O) &= ~UINT32_C(0x00000010);
    for (volatile uint32_t wait_osc = 0u; wait_osc < UINT32_C(2000); ++wait_osc)
    {
        DPC_C28X_NOP();
    }
    DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SRCCTL1_O) =
        (DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SRCCTL1_O) & ~UINT32_C(0x00000003)) | UINT32_C(1);

    /* 按 F2837xS 勘误规范执行两次 PLL 锁定序列确保 VCO 稳定起振。 */
    for (uint16_t pass = 0u; pass < 2u; ++pass)
    {
        DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SYSPLLMULT_O) = imult;
        DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SYSPLLCTL1_O) |= UINT32_C(0x00000001);
        uint32_t lock_guard = UINT32_C(100000);
        while (((DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SYSPLLSTS_O) & UINT32_C(1)) == 0u) &&
               (lock_guard > 0u))
        {
            --lock_guard;
        }
    }

    DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SYSPLLCTL1_O) |= UINT32_C(0x00000002);
    for (volatile uint32_t settle = 0u; settle < UINT32_C(200); ++settle)
    {
        DPC_C28X_NOP();
    }
    DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_SYSCLKDIVSEL_O) = UINT32_C(1);
    DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_PERCLKDIVSEL_O) = UINT32_C(1);
    DPC_HWREG(DPC_F2837XS_CLKCFG_BASE + DPC_F2837XS_CLK_LOSPCP_O)       = UINT32_C(2);
    DPC_C28X_EDIS();
}

static void dpc_priv_f2837xs_enable_clocks_and_timers(void)
{
    DPC_C28X_EALLOW();
    /* 开启 CLA1 与 Timer0/2，显式清零 TBCLKSYNC 直至所有 ePWM 安全封波初始化完毕。 */
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR0_O) |=
        (DPC_F2837XS_PCLKCR0_CLA1 | DPC_F2837XS_PCLKCR0_TIMER0 | DPC_F2837XS_PCLKCR0_TIMER2);
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR0_O) &= ~DPC_F2837XS_PCLKCR0_TBCLK;

    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR2_O) |= UINT32_C(0x000000FF);
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR3_O) |= UINT32_C(0x00000001);
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR7_O) |= UINT32_C(0x00000001);
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR8_O) |= UINT32_C(0x00000001);
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR13_O) |= UINT32_C(0x00000003);
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR14_O) |= UINT32_C(0x0000000F);
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_TMR2CLKCTL_O) = UINT32_C(0);
    DPC_C28X_EDIS();

    /* eCAP1 作为 CPU 与 CLA1 共用的 200 MHz 32 位自由运行周期计数器（不绑定外部引脚）。 */
    DPC_HWREGH(DPC_F2837XS_ECAP1_BASE + DPC_F2837XS_ECAP_ECCTL2_O) = UINT16_C(0x0080);
    DPC_HWREGH(DPC_F2837XS_ECAP1_BASE + DPC_F2837XS_ECAP_ECCTL1_O) = UINT16_C(0x8000);
    DPC_HWREGH(DPC_F2837XS_ECAP1_BASE + DPC_F2837XS_ECAP_ECEINT_O) = UINT16_C(0);
    DPC_HWREG(DPC_F2837XS_ECAP1_BASE + DPC_F2837XS_ECAP_TSCTR_O)   = UINT32_C(0);
    DPC_HWREGH(DPC_F2837XS_ECAP1_BASE + DPC_F2837XS_ECAP_ECCTL2_O) = UINT16_C(0x0090);

    /* Timer0 配置为 1 kHz 节拍（暂不启动）；Timer2 自由递减运行。 */
    DPC_HWREGH(DPC_F2837XS_CPUTIMER0_BASE + DPC_F2837XS_TIMER_TCR_O)  = UINT16_C(0x0010);
    DPC_HWREG(DPC_F2837XS_CPUTIMER0_BASE + DPC_F2837XS_TIMER_PRD_O)   = UINT32_C(200000 - 1);
    DPC_HWREGH(DPC_F2837XS_CPUTIMER0_BASE + DPC_F2837XS_TIMER_TPR_O)  = UINT16_C(0);
    DPC_HWREGH(DPC_F2837XS_CPUTIMER0_BASE + DPC_F2837XS_TIMER_TPRH_O) = UINT16_C(0);

    DPC_HWREGH(DPC_F2837XS_CPUTIMER2_BASE + DPC_F2837XS_TIMER_TCR_O)  = UINT16_C(0x0010);
    DPC_HWREG(DPC_F2837XS_CPUTIMER2_BASE + DPC_F2837XS_TIMER_PRD_O)   = UINT32_C(0xFFFFFFFF);
    DPC_HWREGH(DPC_F2837XS_CPUTIMER2_BASE + DPC_F2837XS_TIMER_TPR_O)  = UINT16_C(0);
    DPC_HWREGH(DPC_F2837XS_CPUTIMER2_BASE + DPC_F2837XS_TIMER_TPRH_O) = UINT16_C(0);
    DPC_HWREGH(DPC_F2837XS_CPUTIMER2_BASE + DPC_F2837XS_TIMER_TCR_O)  = UINT16_C(0x0820);
}

void dpc_f2837xs_sys_init_200mhz(uint32_t xtal_hz)
{
    DPC_C28X_DINT();
    DPC_C28X_EALLOW();
    DPC_HWREGH(DPC_F2837XS_WD_BASE + DPC_F2837XS_WD_WDCR_O)          = UINT16_C(0x0068);
    DPC_HWREG(DPC_F2837XS_MEMCFG_BASE + DPC_F2837XS_MEM_MSGXINIT_O) = UINT32_C(0x00000003);
    uint32_t msg_guard                                               = UINT32_C(10000);
    while (((DPC_HWREG(DPC_F2837XS_MEMCFG_BASE + DPC_F2837XS_MEM_MSGXINITDONE_O) & UINT32_C(3)) != UINT32_C(3)) &&
           (msg_guard > 0u))
    {
        --msg_guard;
    }
    DPC_C28X_EDIS();

#if defined(__TMS320C28XX__)
    const uintptr_t load_addr  = (uintptr_t)&RamfuncsLoadStart;
    const uintptr_t run_addr   = (uintptr_t)&RamfuncsRunStart;
    const uintptr_t size_words = (uintptr_t)&RamfuncsLoadSize;
    if ((load_addr != run_addr) && (size_words > 0u))
    {
        const uint16_t *src = &RamfuncsLoadStart;
        uint16_t       *dst = &RamfuncsRunStart;
        for (uintptr_t idx = 0u; idx < size_words; ++idx)
        {
            dst[idx] = src[idx];
        }
    }
#endif

    dpc_priv_f2837xs_init_flash_200mhz();
    dpc_priv_f2837xs_init_pll_200mhz(xtal_hz);
    dpc_priv_f2837xs_enable_clocks_and_timers();
}

void dpc_f2837xs_sys_start_1ms_tick(void)
{
    DPC_HWREGH(DPC_F2837XS_CPUTIMER0_BASE + DPC_F2837XS_TIMER_TCR_O) = UINT16_C(0x8820);
}

uint16_t dpc_f2837xs_sys_poll_1ms_tick(void)
{
    const uint16_t tcr = DPC_HWREGH(DPC_F2837XS_CPUTIMER0_BASE + DPC_F2837XS_TIMER_TCR_O);
    if ((tcr & UINT16_C(0x8000)) != 0u)
    {
        DPC_HWREGH(DPC_F2837XS_CPUTIMER0_BASE + DPC_F2837XS_TIMER_TCR_O) = tcr | UINT16_C(0x8000);
        return 1u;
    }
    return 0u;
}

uint32_t dpc_f2837xs_sys_get_cpu_cycles(void)
{
    return UINT32_C(0xFFFFFFFF) - DPC_HWREG(DPC_F2837XS_CPUTIMER2_BASE + DPC_F2837XS_TIMER_TIM_O);
}

void dpc_f2837xs_sys_delay_us(uint32_t us)
{
    const uint32_t start  = dpc_f2837xs_sys_get_cpu_cycles();
    const uint32_t target = us * UINT32_C(200);
    while ((dpc_f2837xs_sys_get_cpu_cycles() - start) < target)
    {
        DPC_C28X_NOP();
    }
}

void dpc_f2837xs_watchdog_enable(void)
{
    dpc_f2837xs_watchdog_feed();
    DPC_C28X_EALLOW();
    DPC_HWREGH(DPC_F2837XS_WD_BASE + DPC_F2837XS_WD_SCSR_O) = UINT16_C(0x0000);
    DPC_HWREGH(DPC_F2837XS_WD_BASE + DPC_F2837XS_WD_WDCR_O) = UINT16_C(0x002B);
    DPC_C28X_EDIS();
}

void dpc_f2837xs_watchdog_feed(void)
{
    DPC_C28X_EALLOW();
    DPC_HWREGH(DPC_F2837XS_WD_BASE + DPC_F2837XS_WD_WDKEY_O) = UINT16_C(0x0055);
    DPC_HWREGH(DPC_F2837XS_WD_BASE + DPC_F2837XS_WD_WDKEY_O) = UINT16_C(0x00AA);
    DPC_C28X_EDIS();
}

void dpc_f2837xs_enable_realtime_debug(void)
{
    DPC_C28X_ERTM();
}
