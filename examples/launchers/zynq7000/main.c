/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief Xilinx Zynq-7000 (Vitis Baremetal) 统一零 BSP 依赖启动入口（调用 dpck_app_* 契约）。
 *  @details 导入 Vitis Empty Application(C) 即可直接构建 ELF；实板时在 [BSP HOOK] 处连接
 *           TTC 定时器或 PL 侧 AXI-PWM/ADC-DMA 中断调用 dpck_zynq_fast_isr()。
 */
#include "dpc_app_iface.h"

volatile uint32_t  g_dpck_version = 0u;
volatile uint32_t  g_dpck_ready   = 0u;
volatile uint32_t  g_dpck_faults  = 0u;
volatile dpc_f32_t g_dpck_out     = 0.0f;
volatile dpc_f32_t g_dpck_ref     = 0.0f;
volatile dpc_f32_t g_dpck_fbk     = 0.0f;

/** @brief 快环中断入口钩子（[BSP HOOK] 挂载至 PL IRQ_F2P / TTC0 定时中断）。 */
void dpck_zynq_fast_isr(void)
{
    uint32_t faults = 0u;
    g_dpck_out      = dpck_app_fast_step(g_dpck_ref, g_dpck_fbk, &faults);
    g_dpck_faults   = faults;
}

int main(void)
{
    g_dpck_version = dpc_version_get();
    (void)dpc_config_hash();

    if (dpck_app_init() == DPC_OK)
    {
        g_dpck_ready = 1u;
        for (uint32_t k = 0u; k < 16u; ++k)
        {
            dpck_zynq_fast_isr();
        }
    }

    /* [BSP HOOK] 初始化 GIC 中断、XADC/PL-ADC 与 AXI-PWM 核后进入后台遥测循环。 */
    for (;;)
    {
    }
}
