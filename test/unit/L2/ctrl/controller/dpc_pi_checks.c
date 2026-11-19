/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pi_checks.c
 *  @brief 跨平台检查初始化、复位、饱和、黄金向量和积分漂移。
 */
#include "dpc_pi_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpc_pi_cases.h"
#include "L0/core/dpc_barrier.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_math_backend.h"
#include "L0/core/dpc_version.h"

#define DPC_TEST_TOL_F32 1.0e-6f

static uint16_t dpc_priv_close_f32(dpc_f32_t expected, dpc_f32_t actual)
{
    dpc_f32_t diff = actual - expected;
    return (uint16_t)(((diff >= -DPC_TEST_TOL_F32) && (diff <= DPC_TEST_TOL_F32)) ? 1u : 0u);
}

uint32_t dpc_test_pi_golden(void)
{
    const uint32_t count = sizeof(dpc_test_pi_cases) / sizeof(dpc_test_pi_cases[0]);
    for (uint32_t scenario = 0u; scenario < count; ++scenario)
    {
        const dpc_test_pi_case_t *test = &dpc_test_pi_cases[scenario];
        dpc_pi_f32_t              pi;
        if (dpc_pi_init_f32(&pi, &test->config) != DPC_OK)
        {
            return (scenario + 1u) * 1000u;
        }
        for (uint32_t index = 0u; index < test->count; ++index)
        {
            const dpc_test_pi_sample_t *sample = &test->samples[index];
            const dpc_f32_t             actual = dpc_pi_run_f32(&pi, sample->err);
            if (!dpc_priv_close_f32(sample->output, actual) ||
                !dpc_priv_close_f32(sample->output, pi.out) ||
                !dpc_priv_close_f32(sample->integral, pi.integ) ||
                (sample->saturated != pi.is_saturated))
            {
                return (scenario + 1u) * 1000u + index + 1u;
            }
        }
    }
    return 0u;
}

uint32_t dpc_test_pi_contracts(void)
{
    dpc_pi_cfg_f32_t cfg = {0.5f, 1.0f, 0.125f, -1.0f, 1.0f};
    dpc_pi_f32_t     pi;

    if (dpc_pi_init_f32(NULL, &cfg) != DPC_ERR_PARAM)
    {
        return __LINE__;
    }
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_OK)
    {
        return __LINE__;
    }
    dpc_pi_reset_f32(&pi, 2.0f);
    if (!dpc_priv_close_f32(1.0f, dpc_pi_run_f32(&pi, 0.0f)))
    {
        return __LINE__;
    }
    if (dpc_pi_init_f32(&pi, NULL) != DPC_ERR_PARAM || !dpc_priv_close_f32(0.0f, pi.out))
    {
        return __LINE__;
    }
    cfg.kp = DPC_TEST_NAN_F32;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_ERR_PARAM)
    {
        return __LINE__;
    }
    cfg.kp = -0.5f;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_ERR_RANGE)
    {
        return __LINE__;
    }
    cfg.kp = 0.5f;
    cfg.ki = DPC_TEST_INF_F32;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_ERR_PARAM)
    {
        return __LINE__;
    }
    cfg.ki = -1.0f;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_ERR_RANGE)
    {
        return __LINE__;
    }
    cfg.ki = 1.0f;
    cfg.ts = 0.0f;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_ERR_RANGE)
    {
        return __LINE__;
    }
    cfg.ts      = 0.125f;
    cfg.out_min = 2.0f;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_ERR_RANGE)
    {
        return __LINE__;
    }
    cfg.out_min = -1.0f;
    cfg.ki      = FLT_MAX;
    cfg.ts      = 2.0f;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_ERR_RANGE || !dpc_priv_close_f32(0.0f, pi.out))
    {
        return __LINE__;
    }
    return 0u;
}

uint32_t dpc_test_pi_long_run(void)
{
    const dpc_pi_cfg_f32_t cfg = {0.5f, 1.0f, 0.125f, -1.0f, 1.0f};
    dpc_pi_f32_t           pi;

    if (dpc_pi_init_f32(&pi, &cfg) != DPC_OK)
    {
        return __LINE__;
    }
    /* 二进制可精确表示的对称输入，两拍后积分应回到初始值。 */
    for (uint32_t pair = 0u; pair < 50000000u; ++pair)
    {
        (void)dpc_pi_run_f32(&pi, 0.25f);
        (void)dpc_pi_run_f32(&pi, -0.25f);
    }
    return dpc_priv_close_f32(0.0f, pi.integ) ? 0u : __LINE__;
}

uint32_t dpc_test_port(void)
{
    dpc_mem_barrier();
    dpc_compiler_barrier();
    if (dpc_config_hash()[0] == '\0')
    {
        return __LINE__;
    }
    if (!dpc_priv_close_f32(0.5f, dpc_port_sin_f32(0.5235987756f)) ||
        !dpc_priv_close_f32(0.5f, dpc_port_sin_f32(2.617993878f)) ||
        !dpc_priv_close_f32(-0.5f, dpc_port_sin_f32(-2.617993878f)) ||
        !dpc_priv_close_f32(2.0f, dpc_port_sqrt_f32(4.0f)))
    {
        return __LINE__;
    }
    return 0u;
}
