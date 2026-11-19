/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_m2_f64.c
 *  @brief M2 全量双精度 CPU API 的 Unity 单元与数值回归。
 */
#include "dpc_m2_f64_checks.h"
#include "dpc_test_fp.h"
#include "unity.h"
void setUp(void)
{
}
void tearDown(void)
{
}
static void test_numeric(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_f64_numeric());
}
static void test_observers(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_f64_observers());
}
int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_numeric);
    RUN_TEST(test_observers);
    return UNITY_END();
}
