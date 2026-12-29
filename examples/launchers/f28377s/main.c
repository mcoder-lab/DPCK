/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief TI TMS320F28377S (CCS 12.x) 统一零 SDK 启动入口（调用 dpck_app_* 契约）。
 *  @details 上电通过直接写 WDCR 寄存器关闭看门狗，无需 C2000Ware 头文件即可编译链接运行；
 *           上板时在 [BSP HOOK] 处连接 ePWM / ADC EOC 中断即可将 dpck_app_fast_step 挂入快环 ISR。
 */
#include "dpc_app_iface.h"
#if DPC_CFG_ENABLE_CLA
#include "dpck_cla_shared.h"
#endif

#if DPC_CFG_ENABLE_CLA
#pragma DATA_SECTION(g_cpu_to_cla, "CpuToCla1MsgRAM")
volatile dpck_cpu_to_cla_t g_cpu_to_cla;

#pragma DATA_SECTION(g_cla_to_cpu, "Cla1ToCpuMsgRAM")
volatile dpck_cla_to_cpu_t g_cla_to_cpu;
#endif

volatile uint32_t  g_dpck_version = 0u;
volatile uint32_t  g_dpck_ready   = 0u;
volatile uint32_t  g_dpck_faults  = 0u;
volatile dpc_f32_t g_dpck_out     = 0.0f;
volatile dpc_f32_t g_dpck_ref     = 0.0f;
volatile dpc_f32_t g_dpck_fbk     = 0.0f;

static void bsp_disable_watchdog(void)
{
#ifdef __TMS320C28XX__
    volatile uint16_t *const wdcr = (volatile uint16_t *)0x007029u;
    __eallow();
    *wdcr = 0x0068u;
    __edis();
#endif
}

/** @brief 快环中断入口钩子（[BSP HOOK] 挂载至 ADC EOC / ePWM INT ISR）。 */
DPC_RAMFUNC void dpck_f28377s_fast_isr(void)
{
    uint32_t faults = 0u;
    g_dpck_out      = dpck_app_fast_step(g_dpck_ref, g_dpck_fbk, &faults);
    g_dpck_faults   = faults;
}

int main(void)
{
    bsp_disable_watchdog();
    g_dpck_version = dpc_version_get();
    (void)dpc_config_hash();
#if DPC_CFG_ENABLE_CLA
    g_cpu_to_cla.sequence = 1u;
#endif

    if (dpck_app_init() == DPC_OK)
    {
        g_dpck_ready = 1u;
        dpck_f28377s_fast_isr();
    }

    /* [BSP HOOK] 配置 PLL/PIE/ePWM/ADC/TripZone 后开启全局中断，主循环处理通信与遥测。 */
    for (;;)
    {
    }
}
