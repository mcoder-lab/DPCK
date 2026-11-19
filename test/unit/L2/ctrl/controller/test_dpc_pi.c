/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_pi.c
 *  @brief Unity 主机测试入口。
 */
#include "dpc_pi_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpc_test_fp.h"
#include "dpck.h"
#include "unity.h"

#include <math.h>
#include <string.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_pi_golden());
}

static void test_contracts(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_pi_contracts());
}

static void test_long_run(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_pi_long_run());
}

static void test_reset_nonfinite(void)
{
    static const dpc_pi_cfg_f32_t cfg = {0.5f, 1.0f, 0.125f, 0.25f, 1.0f};
    dpc_pi_f32_t                  pi;
    const dpc_f32_t               nan_value = DPC_TEST_NAN_F32;

    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_init_f32(&pi, &cfg));
    dpc_pi_reset_f32(&pi, nan_value);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.25f, pi.out);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.25f, pi.integ);
}

static void test_port(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_port());
    TEST_ASSERT_EQUAL_STRING(DPC_CONFIG_SHA256, dpc_config_hash());
    TEST_ASSERT_EQUAL_UINT32(64u, strlen(dpc_config_hash()));
}

static void test_parameter_boundaries(void)
{
    const dpc_pi_cfg_f32_t invalid[] = {
        {1.0f, 1.0f, DPC_TEST_INF_F32, -1.0f, 1.0f},
        {1.0f, 1.0f, 0.5f, DPC_TEST_NEG_INF_F32, 1.0f},
        {1.0f, 1.0f, 0.5f, -1.0f, DPC_TEST_NAN_F32},
    };
    dpc_pi_f32_t pi;
    for (uint32_t index = 0u; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_pi_init_f32(&pi, &invalid[index]));
    }
    const dpc_pi_cfg_f32_t valid = {0.0f, 1.0f, 2.0f, -1.0f, 1.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_pi_init_f32(&pi, &valid));
    dpc_pi_reset_f32(&pi, -2.0f);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -1.0f, pi.out);
}

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_golden);
    RUN_TEST(test_contracts);
    RUN_TEST(test_reset_nonfinite);
    RUN_TEST(test_port);
    RUN_TEST(test_parameter_boundaries);
    RUN_TEST(test_long_run);
    return UNITY_END();
}
