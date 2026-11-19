/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_m2_grid.c
 *  @brief M2 电网同步与测量的 Unity 测试入口。
 */
#include "dpc_m2_grid_checks.h"
#include "dpc_test_fp.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_grid_golden());
}

static void test_contracts(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_grid_contracts());
}

static void test_waveforms(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_grid_waveforms());
}

static void test_long_run(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_grid_long_run());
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
    RUN_TEST(test_waveforms);
    RUN_TEST(test_long_run);
    return UNITY_END();
}
