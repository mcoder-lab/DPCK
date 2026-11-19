/* SPDX-License-Identifier: Apache-2.0 */
/** @file qemu_main.c
 *  @brief Cortex-A9 裸机 PI 验证，使用 ARM semihosting 返回测试状态。
 */
#include "dpc_pi_checks.h"
#include "L0/core/dpc_types.h"

#if DPC_CFG_M1
#include "dpc_m1_checks.h"
#include "dpc_m1_sil.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#endif

#if DPC_CFG_M2_GRID
#include "dpc_m2_grid_checks.h"
#endif

static uint32_t dpc_semihost(uint32_t command, const void *argument)
{
    /* ARM 状态下 SVC 0x123456 由 QEMU 捕获；仅测试固件使用。 */
    register uint32_t    op __asm__("r0")  = command;
    register const void *arg __asm__("r1") = argument;
    __asm__ __volatile__("svc 0x123456" : "+r"(op) : "r"(arg) : "memory", "cc");
    return op;
}

static void dpc_print_result(char *message, uint32_t code)
{
    /* 故障码可区分场景和样本，无需引入 stdio 或操作系统。 */
    const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0u; index < 8u; ++index)
    {
        message[index] = digits[(code >> ((7u - index) * 4u)) & 0x0fu];
    }
    (void)dpc_semihost(0x04u, message);
}

static void dpc_report(const char *label, uint32_t code)
{
    char status[] = "00000000\n";
    (void)dpc_semihost(0x04u, label);
    dpc_print_result(status, code);
}

#if DPC_CFG_M1
static uint32_t dpc_report_m1(void)
{
    const uint32_t components = dpc_test_m1_components();
    const uint32_t limits     = dpc_test_m1_app_limits();
    const uint32_t long_run   = dpc_test_m1_long_run();
    const uint32_t voltage    = dpc_test_m1_buck_sil(DPC_BUCK_VOLTAGE_MODE);
    const uint32_t current    = dpc_test_m1_buck_sil(DPC_BUCK_CURRENT_MODE);
    const uint32_t motor      = dpc_test_m1_foc_sil();
    dpc_report("DPCK M1 components: 0x", components);
    dpc_report("DPCK M1 limits: 0x", limits);
    dpc_report("DPCK M1 DSP long-run: 0x", long_run);
    dpc_report("DPCK M1 Buck voltage: 0x", voltage);
    dpc_report("DPCK M1 Buck current: 0x", current);
    dpc_report("DPCK M1 encoder FOC: 0x", motor);
    return components | limits | long_run | voltage | current | motor;
}
#endif

#if DPC_CFG_M2_GRID
static uint32_t dpc_report_m2(void)
{
    const uint32_t golden    = dpc_test_m2_grid_golden();
    const uint32_t contracts = dpc_test_m2_grid_contracts();
    const uint32_t waveforms = dpc_test_m2_grid_waveforms();
    const uint32_t long_run  = dpc_test_m2_grid_long_run();
    dpc_report("DPCK M2 golden: 0x", golden);
    dpc_report("DPCK M2 contracts: 0x", contracts);
    dpc_report("DPCK M2 waveforms: 0x", waveforms);
    dpc_report("DPCK M2 long-run: 0x", long_run);
    return golden | contracts | waveforms | long_run;
}
#endif

int main(void)
{
    const uint32_t golden    = dpc_test_pi_golden();
    const uint32_t contracts = dpc_test_pi_contracts();
    const uint32_t long_run  = dpc_test_pi_long_run();
    const uint32_t port      = dpc_test_port();
    uint32_t       failed    = golden | contracts | long_run | port;
    dpc_report("DPCK ZYNQ PI golden: 0x", golden);
    dpc_report("DPCK ZYNQ PI contracts: 0x", contracts);
    dpc_report("DPCK ZYNQ PI long-run: 0x", long_run);
    dpc_report("DPCK ZYNQ L0 port: 0x", port);
#if DPC_CFG_M1
    failed |= dpc_report_m1();
#endif
#if DPC_CFG_M2_GRID
    failed |= dpc_report_m2();
#endif
    const uint32_t exit_args[2] = {0x20026u, (failed == 0u) ? 0u : 1u};
    if (exit_args[1] == 0u)
    {
        (void)dpc_semihost(0x04u, "DPCK ZYNQ PI PASS\n");
#if DPC_CFG_M1
        (void)dpc_semihost(0x04u, "DPCK M1 PASS\n");
#endif
#if DPC_CFG_M2_GRID
        (void)dpc_semihost(0x04u, "DPCK M2 GRID PASS\n");
#endif
    }
    (void)dpc_semihost(0x20u, exit_args);
    return 1;
}
