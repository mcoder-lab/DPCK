/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_gpio.c
 * @brief   TI TMS320F2837xS 参数化 GPIO 外设复用、门控输出与 Input X-BAR TZ1 驱动实现。
 */
#include "dpc_f2837xs_gpio.h"

static void dpc_priv_f2837xs_gpio_set_mux_unlocked(uint16_t pin, uint16_t mux_code)
{
    const uint32_t port      = (uint32_t)(pin / 32u);
    const uint32_t rem       = (uint32_t)(pin % 32u);
    const uint32_t ctrl_base = DPC_F2837XS_GPIO_CTRL_BASE + port * DPC_F2837XS_GPIO_PORT_STRIDE;
    const uint32_t half_off  = (rem >= 16u) ? UINT32_C(2) : UINT32_C(0);
    const uint32_t shift     = (rem % 16u) * 2u;
    const uint32_t mask      = UINT32_C(3) << shift;
    const uint32_t gmux_val  = ((uint32_t)(mux_code >> 2u) & UINT32_C(3)) << shift;
    const uint32_t mux_val   = ((uint32_t)mux_code & UINT32_C(3)) << shift;

    /* 按 TI TRM 要求：先将 MUX 回零为普通 GPIO，再切换 GMUX，最后写入目标 MUX，防止切换瞬态毛刺。 */
    DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_MUX1_O + half_off) &= ~mask;
    DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_GMUX1_O + half_off) =
        (DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_GMUX1_O + half_off) & ~mask) | gmux_val;
    DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_MUX1_O + half_off) |= mux_val;
}

static void dpc_priv_f2837xs_gpio_set_qsel_unlocked(uint16_t pin, uint16_t qsel)
{
    const uint32_t port      = (uint32_t)(pin / 32u);
    const uint32_t rem       = (uint32_t)(pin % 32u);
    const uint32_t ctrl_base = DPC_F2837XS_GPIO_CTRL_BASE + port * DPC_F2837XS_GPIO_PORT_STRIDE;
    const uint32_t half_off  = (rem >= 16u) ? UINT32_C(2) : UINT32_C(0);
    const uint32_t shift     = (rem % 16u) * 2u;
    const uint32_t mask      = UINT32_C(3) << shift;
    DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_QSEL1_O + half_off) =
        (DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_QSEL1_O + half_off) & ~mask) | (((uint32_t)qsel & UINT32_C(3)) << shift);
}

void dpc_f2837xs_gpio_set_mux(uint16_t pin, uint16_t mux_code)
{
    DPC_C28X_EALLOW();
    dpc_priv_f2837xs_gpio_set_mux_unlocked(pin, mux_code);
    DPC_C28X_EDIS();
}

void dpc_f2837xs_gpio_set_qsel(uint16_t pin, uint16_t qsel)
{
    DPC_C28X_EALLOW();
    dpc_priv_f2837xs_gpio_set_qsel_unlocked(pin, qsel);
    DPC_C28X_EDIS();
}

void dpc_f2837xs_gpio_init_output_safe(uint16_t pin, uint16_t safe_level, uint16_t disable_pullup)
{
    const uint32_t port      = (uint32_t)(pin / 32u);
    const uint32_t bit       = UINT32_C(1) << (pin % 32u);
    const uint32_t ctrl_base = DPC_F2837XS_GPIO_CTRL_BASE + port * DPC_F2837XS_GPIO_PORT_STRIDE;
    const uint32_t data_base = DPC_F2837XS_GPIO_DATA_BASE + port * DPC_F2837XS_GPIO_DATA_STRIDE;

    /* 先预设数据锁存器电平，再切换方向寄存器为推挽输出，彻底消除上电瞬间窄脉冲。 */
    if (safe_level != 0u)
    {
        DPC_HWREG(data_base + DPC_F2837XS_GPDAT_SET_O) = bit;
    }
    else
    {
        DPC_HWREG(data_base + DPC_F2837XS_GPDAT_CLEAR_O) = bit;
    }

    DPC_C28X_EALLOW();
    dpc_priv_f2837xs_gpio_set_mux_unlocked(pin, 0u);
    if (disable_pullup != 0u)
    {
        DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_PUD_O) |= bit;
    }
    else
    {
        DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_PUD_O) &= ~bit;
    }
    DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_DIR_O) |= bit;
    DPC_C28X_EDIS();
}

void dpc_f2837xs_gpio_write_pin(uint16_t pin, uint16_t level)
{
    const uint32_t port      = (uint32_t)(pin / 32u);
    const uint32_t bit       = UINT32_C(1) << (pin % 32u);
    const uint32_t data_base = DPC_F2837XS_GPIO_DATA_BASE + port * DPC_F2837XS_GPIO_DATA_STRIDE;
    if (level != 0u)
    {
        DPC_HWREG(data_base + DPC_F2837XS_GPDAT_SET_O) = bit;
    }
    else
    {
        DPC_HWREG(data_base + DPC_F2837XS_GPDAT_CLEAR_O) = bit;
    }
}

uint16_t dpc_f2837xs_gpio_read_pin(uint16_t pin)
{
    const uint32_t port      = (uint32_t)(pin / 32u);
    const uint32_t bit       = UINT32_C(1) << (pin % 32u);
    const uint32_t data_base = DPC_F2837XS_GPIO_DATA_BASE + port * DPC_F2837XS_GPIO_DATA_STRIDE;
    return (uint16_t)(((DPC_HWREG(data_base + DPC_F2837XS_GPDAT_DAT_O) & bit) != 0u) ? 1u : 0u);
}

void dpc_f2837xs_gpio_bind_tz1_input(uint16_t pin, uint16_t disable_pullup)
{
    const uint32_t port      = (uint32_t)(pin / 32u);
    const uint32_t bit       = UINT32_C(1) << (pin % 32u);
    const uint32_t ctrl_base = DPC_F2837XS_GPIO_CTRL_BASE + port * DPC_F2837XS_GPIO_PORT_STRIDE;

    DPC_C28X_EALLOW();
    dpc_priv_f2837xs_gpio_set_mux_unlocked(pin, 0u);
    DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_DIR_O) &= ~bit;
    if (disable_pullup != 0u)
    {
        DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_PUD_O) |= bit;
    }
    else
    {
        DPC_HWREG(ctrl_base + DPC_F2837XS_GPIO_PUD_O) &= ~bit;
    }
    dpc_priv_f2837xs_gpio_set_qsel_unlocked(pin, DPC_F2837XS_GPIO_QSEL_6SAMP);
    DPC_HWREGH(DPC_F2837XS_INPUT_XBAR_BASE + DPC_F2837XS_INPUTXBAR_INPUT1_O) = pin;
    DPC_C28X_EDIS();
}
