/* SPDX-License-Identifier: Apache-2.0 */
#include "dpc_m2_hall_checks.h"
#include "dpc_test_fp.h"
#include "unity.h"
void setUp(void)
{
}
void tearDown(void)
{
}
static void test_hall_contracts(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_hall_contracts());
}
static void test_hall_closed_loop(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_m2_hall_sil());
}
int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_hall_contracts);
    RUN_TEST(test_hall_closed_loop);
    return UNITY_END();
}
