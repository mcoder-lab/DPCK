/* SPDX-License-Identifier: Apache-2.0 */
/** @file board_main.c
 *  @brief 目标板 PI 验证与 PMU 计时，结果留在 DDR 供调试器读取。
 */
#include "dpc_pi_checks.h"
#include "dpc_test_suites.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"

#if DPC_TEST_HAS_M1_SUITE
#include "dpc_m1_checks.h"
#include "dpc_m1_sil.h"
#include "dpc_m1_fixture.h"
#endif

#define DPC_BENCH_STEPS 1024u
#define DPC_BENCH_ROUNDS 32u

typedef struct
{
    uint32_t golden;
    uint32_t contracts;
    uint32_t port;
    uint32_t min_cycles;
    uint32_t max_cycles;
    uint32_t total_cycles;
    uint32_t rounds;
    uint32_t steps_per_round;
    uint32_t completed;
#if DPC_TEST_HAS_M1_SUITE
    uint32_t m1_components;
    uint32_t m1_limits;
    uint32_t m1_buck_voltage;
    uint32_t m1_buck_current;
    uint32_t m1_encoder_foc;
    uint32_t m1_foc_min;
    uint32_t m1_foc_max;
    uint32_t m1_foc_total;
    uint32_t m1_foc_steps;
#endif
} dpc_zynq_pil_result_t;

volatile dpc_zynq_pil_result_t dpc_zynq_pil_result;

static void dpc_pmu_enable(void)
{
    /* PMCR E=1，D=0；PMCNTENSET 的位 31 使能全速周期计数。 */
    const uint32_t pmcr   = 1u;
    const uint32_t enable = 1u << 31u;
    __asm__ __volatile__("mcr p15, 0, %0, c9, c12, 0\n\t"
                         "mcr p15, 0, %1, c9, c12, 1\n\t"
                         "isb"
                         :
                         : "r"(pmcr), "r"(enable)
                         : "memory");
}

static uint32_t dpc_pmu_count(void)
{
    uint32_t value;
    __asm__ __volatile__("isb\n\tmrc p15, 0, %0, c9, c13, 0" : "=r"(value) : : "memory");
    return value;
}

static DPC_RAMFUNC __attribute__((noinline)) uint32_t dpc_bench_cycles(dpc_pi_f32_t *pi)
{
    const uint32_t start = dpc_pmu_count();
    for (uint32_t index = 0u; index < DPC_BENCH_STEPS / 2u; ++index)
    {
        (void)dpc_pi_run_f32(pi, 0.25f);
        (void)dpc_pi_run_f32(pi, -0.25f);
    }
    return dpc_pmu_count() - start;
}

#if DPC_TEST_HAS_M1_SUITE
#define DPC_FOC_BENCH_STEPS 128u
static volatile dpc_f32_t dpc_foc_bench_observation;

static DPC_RAMFUNC __attribute__((noinline)) uint32_t dpc_pmu_foc_batch(dpc_foc_current_f32_t *         loop,
                                                                        const dpc_foc_current_in_f32_t *sample)
{
    dpc_foc_current_out_f32_t out;
    dpc_f32_t                 observation = 0.0f;
    const uint32_t            start       = dpc_pmu_count();
    for (uint32_t step = 0u; step < DPC_FOC_BENCH_STEPS; ++step)
    {
        dpc_foc_current_run_f32(loop, sample, &out);
        observation += out.duty.a + out.duty.b + out.duty.c;
    }
    dpc_foc_bench_observation = observation;
    return dpc_pmu_count() - start;
}

static void dpc_pmu_foc(void)
{
    static DPC_FASTDATA dpc_foc_current_f32_t loop;
    const dpc_foc_current_in_f32_t sample = {{0.3f, -0.1f, -0.2f}, {0.1f, 30.0f}, 0.2f, 100.0f, 32.0f, 0.03125f};
    if (dpc_foc_current_init_f32(&loop, &dpc_test_motor_config.current) != DPC_OK)
    {
        return;
    }
    dpc_zynq_pil_result.m1_foc_min   = UINT32_MAX;
    dpc_zynq_pil_result.m1_foc_steps = DPC_FOC_BENCH_STEPS;
    for (uint32_t round = 0u; round < DPC_BENCH_ROUNDS; ++round)
    {
        const uint32_t elapsed = dpc_pmu_foc_batch(&loop, &sample);
        if (elapsed < dpc_zynq_pil_result.m1_foc_min)
        {
            dpc_zynq_pil_result.m1_foc_min = elapsed;
        }
        if (elapsed > dpc_zynq_pil_result.m1_foc_max)
        {
            dpc_zynq_pil_result.m1_foc_max = elapsed;
        }
        dpc_zynq_pil_result.m1_foc_total += elapsed;
    }
}
#endif

int main(void)
{
    const dpc_pi_cfg_f32_t config = {0.5f, 1.0f, 0.125f, -1.0f, 1.0f};
    dpc_pi_f32_t           pi;
    dpc_zynq_pil_result.golden    = dpc_test_pi_golden();
    dpc_zynq_pil_result.contracts = dpc_test_pi_contracts();
    dpc_zynq_pil_result.port      = dpc_test_port();
    if (dpc_pi_init_f32(&pi, &config) != DPC_OK)
    {
        return 1;
    }

    dpc_pmu_enable();
    dpc_zynq_pil_result.min_cycles = UINT32_MAX;
    for (uint32_t round = 0u; round < DPC_BENCH_ROUNDS; ++round)
    {
        const uint32_t elapsed = dpc_bench_cycles(&pi);
        if (elapsed < dpc_zynq_pil_result.min_cycles)
        {
            dpc_zynq_pil_result.min_cycles = elapsed;
        }
        if (elapsed > dpc_zynq_pil_result.max_cycles)
        {
            dpc_zynq_pil_result.max_cycles = elapsed;
        }
        dpc_zynq_pil_result.total_cycles += elapsed;
    }
    dpc_zynq_pil_result.rounds          = DPC_BENCH_ROUNDS;
    dpc_zynq_pil_result.steps_per_round = DPC_BENCH_STEPS;
#if DPC_TEST_HAS_M1_SUITE
    dpc_zynq_pil_result.m1_components   = dpc_test_m1_components();
    dpc_zynq_pil_result.m1_limits       = dpc_test_m1_app_limits();
    dpc_zynq_pil_result.m1_buck_voltage = dpc_test_m1_buck_sil(DPC_BUCK_VOLTAGE_MODE);
    dpc_zynq_pil_result.m1_buck_current = dpc_test_m1_buck_sil(DPC_BUCK_CURRENT_MODE);
    dpc_zynq_pil_result.m1_encoder_foc  = dpc_test_m1_foc_sil();
    dpc_pmu_foc();
#endif
    dpc_zynq_pil_result.completed = 1u;
    return 0;
}
