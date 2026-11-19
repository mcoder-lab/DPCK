/* SPDX-License-Identifier: Apache-2.0 */
#include "dpc_m1_checks.h"
#include "dpc_test_fp.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_components(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m1_components());
}

static void test_app_limits(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m1_app_limits());
}

static void test_long_run(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m1_long_run());
}

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_components);
    RUN_TEST(test_app_limits);
    RUN_TEST(test_long_run);
    return UNITY_END();
}
