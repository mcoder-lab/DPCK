/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_m2_pfc.c
 *  @brief PFC 保护和带负载阶跃的 Unity 软件闭环入口。
 */
#include "dpc_m2_pfc_checks.h"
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
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_pfc_contracts());
}
static void test_closed_loop(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_pfc_sil());
}
int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_contracts);
    RUN_TEST(test_closed_loop);
    return UNITY_END();
}
