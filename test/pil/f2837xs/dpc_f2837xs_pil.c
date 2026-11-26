/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_f2837xs_pil.c
 *  @brief F28377S RAM 调试镜像，C28x 和 CLA 均执行黄金向量。
 *  @details 计数来自 CPU Timer2。CLA 批量时间包括触发、等待、同步和回传。
 */
#include "dpc_f2837xs_mailbox.h"
#include "dpc_pi_cases.h"
#include "dpc_pi_checks.h"
#include "cla.h"
#include "cputimer.h"
#include "memcfg.h"
#include "sysctl.h"
#include "L0/core/dpc_barrier.h"

#if DPC_TEST_HAS_M1_SUITE
#include "dpc_m1_checks.h"
#include "dpc_m1_sil.h"
#include "dpc_m1_fixture.h"
#endif

#define DPC_CLA_TIMEOUT 1000000u
#define DPC_PIL_TOL 1.0e-6f

#pragma DATA_SECTION(dpc_cla_input, "CpuToCla1MsgRAM")
volatile dpc_cla_input_t dpc_cla_input;

#pragma DATA_SECTION(dpc_cla_output, "Cla1ToCpuMsgRAM")
volatile dpc_cla_output_t dpc_cla_output;

#if DPC_TEST_HAS_M1_SUITE && DPC_CFG_CLA_MOD_FOC_CURRENT
#pragma DATA_SECTION(dpc_cla_foc_input, "CpuToCla1MsgRAM")
volatile dpc_cla_foc_input_t dpc_cla_foc_input;

#pragma DATA_SECTION(dpc_cla_foc_output, "Cla1ToCpuMsgRAM")
volatile dpc_foc_current_out_f32_t dpc_cla_foc_output;
static volatile dpc_f32_t          dpc_foc_bench_observation;
#endif

typedef struct
{
    uint32_t min_cycles;
    uint32_t max_cycles;
    uint32_t total_cycles;
} dpc_pil_timing_t;

typedef struct
{
    uint32_t         cpu_golden;
    uint32_t         cpu_contracts;
    uint32_t         cpu_port;
    uint32_t         cla_golden;
    uint32_t         timing_status;
    dpc_pil_timing_t cpu;
    dpc_pil_timing_t cla_roundtrip;
    uint32_t         rounds;
    uint32_t         steps_per_round;
    uint32_t         completed;
#if DPC_TEST_HAS_M1_SUITE
    uint32_t m1_components;
    uint32_t m1_limits;
    uint32_t m1_buck_voltage;
    uint32_t m1_buck_current;
    uint32_t m1_encoder_foc;
#if DPC_CFG_CLA_MOD_FOC_CURRENT
    uint32_t         m1_cla;
    uint32_t         foc_steps;
    dpc_pil_timing_t foc_cpu;
    dpc_pil_timing_t foc_cla_roundtrip;
#endif
#endif
} dpc_f2837xs_pil_result_t;

volatile dpc_f2837xs_pil_result_t dpc_f2837xs_pil_result;

static uint32_t dpc_pil_cla_setup(void)
{
    const uint32_t messages = MEMCFG_SECT_MSGCPUTOCLA1 | MEMCFG_SECT_MSGCLA1TOCPU;
    MemCfg_initSections(messages);
    for (uint32_t poll = 0u; poll < DPC_CLA_TIMEOUT; ++poll)
    {
        if (MemCfg_getInitStatus(messages))
        {
            SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_CLA1);
            MemCfg_setLSRAMControllerSel(MEMCFG_SECT_LS4, MEMCFG_LSRAMCONTROLLER_CPU_CLA1);
            MemCfg_setLSRAMControllerSel(MEMCFG_SECT_LS5, MEMCFG_LSRAMCONTROLLER_CPU_CLA1);
            MemCfg_setCLAMemType(MEMCFG_SECT_LS4 | MEMCFG_SECT_LS5, MEMCFG_CLA_MEM_PROGRAM);
            MemCfg_setLSRAMControllerSel(MEMCFG_SECT_LS3, MEMCFG_LSRAMCONTROLLER_CPU_CLA1);
            MemCfg_setCLAMemType(MEMCFG_SECT_LS3, MEMCFG_CLA_MEM_DATA);
            /* 保留完整重定位地址，确认它能由 16 位任务向量表示后再缩窄。 */
            const uintptr_t task_address = (uintptr_t)&dpc_cla_task;
            if (task_address > UINT16_MAX)
            {
                return 2u;
            }
            CLA_mapTaskVector(CLA1_BASE, CLA_MVECT_1, (uint16_t)task_address);
            CLA_setTriggerSource(CLA_TASK_1, CLA_TRIGGER_SOFTWARE);
            CLA_enableIACK(CLA1_BASE);
            CLA_enableTasks(CLA1_BASE, CLA_TASKFLAG_1);
            return 0u;
        }
    }
    return 1u;
}

static uint32_t dpc_pil_cla_command(uint32_t command, dpc_f32_t error)
{
    const uint32_t sequence = dpc_cla_input.sequence + 1u;
    dpc_cla_input.error     = error;
    dpc_cla_input.command   = command;
    dpc_cla_input.sequence  = sequence;
    DPC_MEM_BARRIER();
    CLA_forceTasks(CLA1_BASE, CLA_TASKFLAG_1);
    for (uint32_t poll = 0u; poll < DPC_CLA_TIMEOUT; ++poll)
    {
        /* 先核对完成序号，防止 CLA 尚未开始时误把空闲当成成功。 */
        if ((dpc_cla_output.sequence == sequence) && !CLA_getTaskRunStatus(CLA1_BASE, CLA_TASK_1))
        {
            DPC_MEM_BARRIER();
            return 0u;
        }
    }
    return 1u;
}

static uint16_t dpc_pil_close(dpc_f32_t expected, dpc_f32_t actual)
{
    const dpc_f32_t diff = actual - expected;
    return (uint16_t)(((diff >= -DPC_PIL_TOL) && (diff <= DPC_PIL_TOL)) ? 1u : 0u);
}

static uint32_t dpc_pil_cla_golden(void)
{
    const uint32_t cases = sizeof(dpc_test_pi_cases) / sizeof(dpc_test_pi_cases[0]);
    for (uint32_t scenario = 0u; scenario < cases; ++scenario)
    {
        const dpc_test_pi_case_t *test      = &dpc_test_pi_cases[scenario];
        const uint32_t            case_code = (scenario + 1u) * 1000u;
        dpc_pi_f32_t              initial;
        if (dpc_pi_init_f32(&initial, &test->config) != DPC_OK)
        {
            return case_code;
        }
        dpc_cla_input.init = initial;
        if (dpc_pil_cla_command(DPC_CLA_LOAD, 0.0f) != 0u)
        {
            return case_code;
        }

        for (uint32_t index = 0u; index < test->count; ++index)
        {
            const dpc_test_pi_sample_t *sample = &test->samples[index];
            if ((dpc_pil_cla_command(DPC_CLA_RUN, sample->err) != 0u) ||
                !dpc_pil_close(sample->output, dpc_cla_output.output) ||
                !dpc_pil_close(sample->integral, dpc_cla_output.integral) ||
                (sample->saturated != dpc_cla_output.saturated))
            {
                return case_code + index + 1u;
            }
        }
    }
    return 0u;
}

static void dpc_pil_add_time(volatile dpc_pil_timing_t *timing, uint32_t elapsed)
{
    if (elapsed < timing->min_cycles)
    {
        timing->min_cycles = elapsed;
    }
    if (elapsed > timing->max_cycles)
    {
        timing->max_cycles = elapsed;
    }
    timing->total_cycles += elapsed;
}

static DPC_RAMFUNC __attribute__((noinline)) uint32_t dpc_pil_cpu_cycles(dpc_pi_f32_t *pi)
{
    const uint32_t start = CPUTimer_getTimerCount(CPUTIMER2_BASE);
    for (uint32_t index = 0u; index < DPC_TIMING_PAIRS; ++index)
    {
        (void)dpc_pi_run_f32(pi, 0.25f);
        (void)dpc_pi_run_f32(pi, -0.25f);
    }
    return start - CPUTimer_getTimerCount(CPUTIMER2_BASE);
}

static uint32_t dpc_pil_timing(void)
{
    const dpc_pi_cfg_f32_t cfg = {0.5f, 1.0f, 0.125f, -1.0f, 1.0f};
    dpc_pi_f32_t           pi;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_OK)
    {
        return 1u;
    }
    dpc_cla_input.init = pi;
    if (dpc_pil_cla_command(DPC_CLA_LOAD, 0.0f) != 0u)
    {
        return 2u;
    }

    SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TIMER2);
    CPUTimer_stopTimer(CPUTIMER2_BASE);
    CPUTimer_selectClockSource(CPUTIMER2_BASE, CPUTIMER_CLOCK_SOURCE_SYS, CPUTIMER_CLOCK_PRESCALER_1);
    CPUTimer_setPeriod(CPUTIMER2_BASE, UINT32_MAX);
    CPUTimer_setPreScaler(CPUTIMER2_BASE, 0u);
    CPUTimer_reloadTimerCounter(CPUTIMER2_BASE);
    CPUTimer_startTimer(CPUTIMER2_BASE);

    dpc_f2837xs_pil_result.cpu.min_cycles           = UINT32_MAX;
    dpc_f2837xs_pil_result.cla_roundtrip.min_cycles = UINT32_MAX;
    for (uint32_t round = 0u; round < DPC_TIMING_ROUNDS; ++round)
    {
        dpc_pil_add_time(&dpc_f2837xs_pil_result.cpu, dpc_pil_cpu_cycles(&pi));
        const uint32_t start = CPUTimer_getTimerCount(CPUTIMER2_BASE);
        if (dpc_pil_cla_command(DPC_CLA_BENCH, 0.0f) != 0u)
        {
            return 3u;
        }
        const uint32_t elapsed = start - CPUTimer_getTimerCount(CPUTIMER2_BASE);
        dpc_pil_add_time(&dpc_f2837xs_pil_result.cla_roundtrip, elapsed);
    }
    dpc_f2837xs_pil_result.rounds          = DPC_TIMING_ROUNDS;
    dpc_f2837xs_pil_result.steps_per_round = 2u * DPC_TIMING_PAIRS;
    if ((dpc_f2837xs_pil_result.cpu.min_cycles == 0u) || (dpc_f2837xs_pil_result.cla_roundtrip.min_cycles == 0u))
    {
        return 4u;
    }
    return 0u;
}

#if DPC_TEST_HAS_M1_SUITE && DPC_CFG_CLA_MOD_FOC_CURRENT
static uint16_t dpc_pil_foc_close(dpc_f32_t expected, dpc_f32_t actual)
{
    const dpc_f32_t error = actual - expected;
    return (uint16_t)((error <= 3.0e-5f) && (error >= -3.0e-5f));
}

static uint32_t dpc_pil_foc_compare(dpc_foc_current_f32_t *cpu, dpc_foc_current_in_f32_t *sample)
{
    dpc_foc_current_out_f32_t out;
    dpc_foc_current_run_f32(cpu, sample, &out);
    dpc_cla_foc_input.sample = *sample;
    if ((dpc_pil_cla_command(DPC_CLA_FOC_RUN, 0.0f) != 0u) ||
        !dpc_pil_foc_close(out.duty.a, dpc_cla_foc_output.duty.a) ||
        !dpc_pil_foc_close(out.duty.b, dpc_cla_foc_output.duty.b) ||
        !dpc_pil_foc_close(out.duty.c, dpc_cla_foc_output.duty.c) ||
        !dpc_pil_foc_close(out.current.d, dpc_cla_foc_output.current.d) ||
        !dpc_pil_foc_close(out.current.q, dpc_cla_foc_output.current.q) ||
        !dpc_pil_foc_close(out.voltage.d, dpc_cla_foc_output.voltage.d) ||
        !dpc_pil_foc_close(out.voltage.q, dpc_cla_foc_output.voltage.q) ||
        (out.saturated != dpc_cla_foc_output.saturated))
    {
        return 1u;
    }
    return 0u;
}

static DPC_RAMFUNC __attribute__((noinline)) uint32_t dpc_pil_foc_cpu_cycles(dpc_foc_current_f32_t *         loop,
                                                                             const dpc_foc_current_in_f32_t *in)
{
    dpc_foc_current_out_f32_t out;
    dpc_f32_t                 observation = 0.0f;
    const uint32_t            start       = CPUTimer_getTimerCount(CPUTIMER2_BASE);
    for (uint32_t step = 0u; step < DPC_TIMING_FOC_STEPS; ++step)
    {
        dpc_foc_current_run_f32(loop, in, &out);
        observation += out.duty.a + out.duty.b + out.duty.c;
    }
    /* 消费输出，使编译器保留调制及死区补偿。 */
    dpc_foc_bench_observation = observation;
    return start - CPUTimer_getTimerCount(CPUTIMER2_BASE);
}

static uint32_t dpc_pil_foc_check(void)
{
    static dpc_foc_current_f32_t cpu;
    dpc_foc_current_in_f32_t     sample = {{0.3f, -0.1f, -0.2f}, {0.1f, 1.0f}, 0.2f, 100.0f, 32.0f, 0.03125f};
    if (dpc_foc_current_init_f32(&cpu, &dpc_test_motor_config.current) != DPC_OK)
    {
        return 1u;
    }
    dpc_cla_foc_input.initial = cpu;
    if (dpc_pil_cla_command(DPC_CLA_FOC_LOAD, 0.0f) != 0u)
    {
        return 2u;
    }
    for (uint32_t index = 0u; index < 32u; ++index)
    {
        sample.theta_e = 0.18f * (dpc_f32_t)index;
        sample.ref.q   = (index < 16u) ? 1.0f : 30.0f;
        if (dpc_pil_foc_compare(&cpu, &sample) != 0u)
        {
            return 100u + index;
        }
    }
    if ((dpc_pil_cla_command(DPC_CLA_M1_KERNELS, 0.0f) != 0u) || !dpc_pil_foc_close(0.25f, dpc_cla_foc_output.duty.a) ||
        !dpc_pil_foc_close(0.31f, dpc_cla_foc_output.duty.b) || !dpc_pil_foc_close(0.19f, dpc_cla_foc_output.duty.c))
    {
        return 3u;
    }

    dpc_f2837xs_pil_result.foc_steps                    = DPC_TIMING_FOC_STEPS;
    dpc_f2837xs_pil_result.foc_cpu.min_cycles           = UINT32_MAX;
    dpc_f2837xs_pil_result.foc_cla_roundtrip.min_cycles = UINT32_MAX;
    for (uint32_t round = 0u; round < DPC_TIMING_ROUNDS; ++round)
    {
        dpc_pil_add_time(&dpc_f2837xs_pil_result.foc_cpu, dpc_pil_foc_cpu_cycles(&cpu, &sample));
        dpc_cla_foc_input.sample = sample;
        const uint32_t start     = CPUTimer_getTimerCount(CPUTIMER2_BASE);
        if (dpc_pil_cla_command(DPC_CLA_FOC_BENCH, 0.0f) != 0u)
        {
            return 4u;
        }
        dpc_pil_add_time(&dpc_f2837xs_pil_result.foc_cla_roundtrip, start - CPUTimer_getTimerCount(CPUTIMER2_BASE));
    }
    return 0u;
}
#endif

int main(void)
{
    SysCtl_disableWatchdog();
    dpc_f2837xs_pil_result.cpu_golden    = dpc_test_pi_golden();
    dpc_f2837xs_pil_result.cpu_contracts = dpc_test_pi_contracts();
    dpc_f2837xs_pil_result.cpu_port      = dpc_test_port();
    if (dpc_pil_cla_setup() != 0u)
    {
        dpc_f2837xs_pil_result.cla_golden = UINT32_MAX;
        dpc_f2837xs_pil_result.completed  = 1u;
        return 1;
    }
    dpc_f2837xs_pil_result.cla_golden    = dpc_pil_cla_golden();
    dpc_f2837xs_pil_result.timing_status = dpc_pil_timing();
#if DPC_TEST_HAS_M1_SUITE
    dpc_f2837xs_pil_result.m1_components   = dpc_test_m1_components();
    dpc_f2837xs_pil_result.m1_limits       = dpc_test_m1_app_limits();
    dpc_f2837xs_pil_result.m1_buck_voltage = dpc_test_m1_buck_sil(DPC_BUCK_VOLTAGE_MODE);
    dpc_f2837xs_pil_result.m1_buck_current = dpc_test_m1_buck_sil(DPC_BUCK_CURRENT_MODE);
    dpc_f2837xs_pil_result.m1_encoder_foc  = dpc_test_m1_foc_sil();
#if DPC_CFG_CLA_MOD_FOC_CURRENT
    if (dpc_f2837xs_pil_result.timing_status == 0u)
    {
        dpc_f2837xs_pil_result.m1_cla = dpc_pil_foc_check();
    }
    else
    {
        dpc_f2837xs_pil_result.m1_cla = UINT32_MAX;
    }
#endif
#endif
    dpc_f2837xs_pil_result.completed = 1u;
    return 0;
}
