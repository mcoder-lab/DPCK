/* SPDX-License-Identifier: Apache-2.0 */
/** @file qemu_main.c
 *  @brief Cortex-A9 裸机 PI 验证，使用 ARM semihosting 返回测试状态。
 */
#include "dpc_pi_checks.h"
#include "L0/core/dpc_types.h"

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

int main(void)
{
    const uint32_t golden       = dpc_test_pi_golden();
    const uint32_t contracts    = dpc_test_pi_contracts();
    const uint32_t long_run     = dpc_test_pi_long_run();
    const uint32_t port         = dpc_test_port();
    const uint32_t exit_args[2] = {
        0x20026u, (golden == 0u && contracts == 0u && long_run == 0u && port == 0u) ? 0u : 1u};
    char status[] = "00000000\n";

    (void)dpc_semihost(0x04u, "DPCK ZYNQ PI golden: 0x");
    dpc_print_result(status, golden);
    (void)dpc_semihost(0x04u, "DPCK ZYNQ PI contracts: 0x");
    dpc_print_result(status, contracts);
    (void)dpc_semihost(0x04u, "DPCK ZYNQ PI long-run: 0x");
    dpc_print_result(status, long_run);
    (void)dpc_semihost(0x04u, "DPCK ZYNQ L0 port: 0x");
    dpc_print_result(status, port);
    if (exit_args[1] == 0u)
    {
        (void)dpc_semihost(0x04u, "DPCK ZYNQ PI PASS\n");
    }
    (void)dpc_semihost(0x20u, exit_args);
    return 1;
}
