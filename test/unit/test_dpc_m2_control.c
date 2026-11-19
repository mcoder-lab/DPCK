/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_m2_control.c
 *  @brief M2 扩展 L2 控制器的 Unity 测试入口。
 */
#include "dpc_m2_control_checks.h"
#include "dpc_test_fp.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_contracts(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_control_contracts());
}

static void test_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_control_golden());
}

static void test_dynamics(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_control_dynamics());
}

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_contracts);
    RUN_TEST(test_golden);
    RUN_TEST(test_dynamics);
    return UNITY_END();
}
