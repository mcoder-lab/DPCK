/* SPDX-License-Identifier: Apache-2.0 */
/** @file qemu_main.c
 *  @brief Cortex-A9 裸机 PI 验证，使用 ARM semihosting 返回测试状态。
 */
#include "dpc_pi_checks.h"
#include "dpc_test_suites.h"
#include "L0/core/dpc_types.h"

#if DPC_TEST_HAS_M1_SUITE
#include "dpc_m1_checks.h"
#include "dpc_m1_sil.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#endif

#if DPC_TEST_HAS_M2_GRID_SUITE
#include "dpc_m2_grid_checks.h"
#endif

#if DPC_TEST_HAS_M2_CTRL_SUITE
#include "dpc_m2_control_checks.h"
#endif

#if DPC_TEST_HAS_M2_PFC_SUITE
#include "dpc_m2_pfc_checks.h"
#endif

#if DPC_TEST_HAS_M2_HALL_SUITE
#include "dpc_m2_hall_checks.h"
#endif

#if DPC_TEST_HAS_M2_SMO_SUITE
#include "dpc_m2_smo_checks.h"
#include "dpc_m2_validation_checks.h"
#endif

#if DPC_TEST_HAS_M2_F64_SUITE
#include "dpc_m2_f64_checks.h"
#endif

#if DPC_CFG_APP_DAB_SPS && DPC_CFG_MOD_FRA && DPC_CFG_MOD_PFM && DPC_CFG_MOD_INTERLEAVE && DPC_CFG_MOD_BURST
#include "dpc_m3_dab_checks.h"
#endif

#if DPC_TEST_HAS_M3_FULL_SUITE
#include "dpc_m3_full_checks.h"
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

#if DPC_TEST_HAS_M1_SUITE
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

#if DPC_TEST_HAS_M2_GRID_SUITE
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

#if DPC_TEST_HAS_M2_CTRL_SUITE
static uint32_t dpc_report_m2_control(void)
{
    const uint32_t contracts = dpc_test_m2_control_contracts();
    const uint32_t golden    = dpc_test_m2_control_golden();
    const uint32_t dynamics  = dpc_test_m2_control_dynamics();
    dpc_report("DPCK M2 control contracts: 0x", contracts);
    dpc_report("DPCK M2 control golden: 0x", golden);
    dpc_report("DPCK M2 control dynamics: 0x", dynamics);
    return contracts | golden | dynamics;
}
#endif

#if DPC_TEST_HAS_M2_PFC_SUITE
static uint32_t dpc_report_m2_pfc(void)
{
    const uint32_t contracts   = dpc_test_m2_pfc_contracts();
    const uint32_t closed_loop = dpc_test_m2_pfc_sil();
    dpc_report("DPCK M2 PFC contracts: 0x", contracts);
    dpc_report("DPCK M2 PFC SIL: 0x", closed_loop);
    return contracts | closed_loop;
}
#endif

#if DPC_TEST_HAS_M2_HALL_SUITE
static uint32_t dpc_report_m2_hall(void)
{
    const uint32_t contracts   = dpc_test_m2_hall_contracts();
    const uint32_t closed_loop = dpc_test_m2_hall_sil();
    dpc_report("DPCK M2 Hall contracts: 0x", contracts);
    dpc_report("DPCK M2 Hall SIL: 0x", closed_loop);
    return contracts | closed_loop;
}
#endif

#if DPC_TEST_HAS_M2_SMO_SUITE
static uint32_t dpc_report_m2_smo(void)
{
    const uint32_t contracts   = dpc_test_m2_smo_contracts();
    const uint32_t closed_loop = dpc_test_m2_smo_sil();
    const uint32_t parameters  = dpc_test_m2_validation_matrix();
    dpc_report("DPCK M2 params: 0x", parameters);
    dpc_report("DPCK M2 SMO contracts: 0x", contracts);
    dpc_report("DPCK M2 SMO startup SIL: 0x", closed_loop);
    return contracts | closed_loop | parameters;
}
#endif

#if DPC_TEST_HAS_M2_F64_SUITE
static uint32_t dpc_report_m2_f64(void)
{
    const uint32_t numeric   = dpc_test_m2_f64_numeric();
    const uint32_t observers = dpc_test_m2_f64_observers();
    dpc_report("DPCK M2 f64 numeric: 0x", numeric);
    dpc_report("DPCK M2 f64 observers: 0x", observers);
    return numeric | observers;
}
#endif

#if DPC_CFG_APP_DAB_SPS && DPC_CFG_MOD_FRA && DPC_CFG_MOD_PFM && DPC_CFG_MOD_INTERLEAVE && DPC_CFG_MOD_BURST
static uint32_t dpc_report_m3_dab(void)
{
    const uint32_t modulation  = dpc_test_m3_modulation();
    const uint32_t fra         = dpc_test_m3_fra();
    const uint32_t safety      = dpc_test_m3_dab_contracts();
    const uint32_t closed_loop = dpc_test_m3_dab_sil();
    dpc_report("DPCK M3 SPS/PFM: 0x", modulation);
    dpc_report("DPCK M3 FRA: 0x", fra);
    dpc_report("DPCK M3 DAB safety: 0x", safety);
    dpc_report("DPCK M3 DAB SIL: 0x", closed_loop);
    return modulation | fra | safety | closed_loop;
}
#endif

#if DPC_TEST_HAS_M3_FULL_SUITE
static uint32_t dpc_report_m3_full(void)
{
    const uint32_t eps   = dpc_test_m3_eps();
    const uint32_t llc   = dpc_test_m3_llc();
    const uint32_t totem = dpc_test_m3_totem_pfc();
    const uint32_t grid  = dpc_test_m3_grid_tie();
    const uint32_t ident = dpc_test_m3_motor_ident();
    const uint32_t bode  = dpc_test_m3_fra_sweep();
    dpc_report("DPCK M3 DAB EPS: 0x", eps);
    dpc_report("DPCK M3 LLC: 0x", llc);
    dpc_report("DPCK M3 Totem PFC: 0x", totem);
    dpc_report("DPCK M3 Grid tie: 0x", grid);
    dpc_report("DPCK M3 Motor ident: 0x", ident);
    dpc_report("DPCK M3 FRA Bode: 0x", bode);
    return eps | llc | totem | grid | ident | bode;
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
#if DPC_TEST_HAS_M1_SUITE
    failed |= dpc_report_m1();
#endif
#if DPC_TEST_HAS_M2_GRID_SUITE
    failed |= dpc_report_m2();
#endif
#if DPC_TEST_HAS_M2_CTRL_SUITE
    failed |= dpc_report_m2_control();
#endif
#if DPC_TEST_HAS_M2_PFC_SUITE
    failed |= dpc_report_m2_pfc();
#endif
#if DPC_TEST_HAS_M2_HALL_SUITE
    failed |= dpc_report_m2_hall();
#endif
#if DPC_TEST_HAS_M2_SMO_SUITE
    failed |= dpc_report_m2_smo();
#endif
#if DPC_TEST_HAS_M2_F64_SUITE
    failed |= dpc_report_m2_f64();
#endif
#if DPC_CFG_APP_DAB_SPS && DPC_CFG_MOD_FRA && DPC_CFG_MOD_PFM && DPC_CFG_MOD_INTERLEAVE && DPC_CFG_MOD_BURST
    failed |= dpc_report_m3_dab();
#endif
#if DPC_TEST_HAS_M3_FULL_SUITE
    failed |= dpc_report_m3_full();
#endif
    const uint32_t exit_args[2] = {0x20026u, (failed == 0u) ? 0u : 1u};
    if (exit_args[1] == 0u)
    {
        (void)dpc_semihost(0x04u, "DPCK ZYNQ PI PASS\n");
#if DPC_TEST_HAS_M1_SUITE
        (void)dpc_semihost(0x04u, "DPCK M1 PASS\n");
#endif
#if DPC_TEST_HAS_M2_GRID_SUITE
        (void)dpc_semihost(0x04u, "DPCK M2 GRID PASS\n");
#endif
#if DPC_TEST_HAS_M2_SMO_SUITE
        (void)dpc_semihost(0x04u, "DPCK M2 FULL PASS\n");
#endif
#if DPC_CFG_APP_DAB_SPS && DPC_CFG_MOD_FRA && DPC_CFG_MOD_PFM && DPC_CFG_MOD_INTERLEAVE && DPC_CFG_MOD_BURST &&        \
    DPC_CFG_MOD_INTERLEAVE && DPC_CFG_MOD_BURST
        (void)dpc_semihost(0x04u, "DPCK M3 DAB SPS PASS\n");
#endif
#if DPC_TEST_HAS_M3_FULL_SUITE
        (void)dpc_semihost(0x04u, "DPCK M3 FULL PASS\n");
#endif
    }
    (void)dpc_semihost(0x20u, exit_args);
    return 1;
}
