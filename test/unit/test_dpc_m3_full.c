/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_m3_full.c
 *  @brief 完整 M3 主机算法、物理平均模型与反常测试入口。
 */
#include "dpc_m3_full_checks.h"
#include "dpc_test_fp.h"
#include "unity.h"
void setUp(void)
{
}
void tearDown(void)
{
}
static void test_eps(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_eps());
}
static void test_llc(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_llc());
}
static void test_totem(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_totem_pfc());
}
static void test_grid(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_grid_tie());
}
static void test_motor(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_motor_ident());
}
static void test_fra_sweep(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_fra_sweep());
}
int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_eps);
    RUN_TEST(test_llc);
    RUN_TEST(test_totem);
    RUN_TEST(test_grid);
    RUN_TEST(test_motor);
    RUN_TEST(test_fra_sweep);
    return UNITY_END();
}
