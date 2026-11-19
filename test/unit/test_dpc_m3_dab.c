/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_m3_dab.c
 *  @brief M3 DAB 移相闭环、FRA、PFM 与保护的 Unity 主机入口。
 */
#include "dpc_m3_dab_checks.h"
#include "dpc_test_fp.h"
#include "unity.h"
void setUp(void)
{
}
void tearDown(void)
{
}
static void test_modulation(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_modulation());
}
static void test_fra(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_fra());
}
static void test_dab_safety(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_dab_contracts());
}
static void test_dab_closed_loop(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m3_dab_sil());
}
int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_modulation);
    RUN_TEST(test_fra);
    RUN_TEST(test_dab_safety);
    RUN_TEST(test_dab_closed_loop);
    return UNITY_END();
}
