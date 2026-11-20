/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_l0.c
 *  @brief L0 ABI、数学后端、可配置数值策略、屏障、断言和版本回归。
 */
#include "L0/core/dpc_assert.h"
#include "L0/core/dpc_barrier.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_math_backend.h"
#include "L0/core/dpc_math_backend_f64.h"
#include "L0/core/dpc_numeric.h"
#include "L0/core/dpc_version.h"
#include "dpc_l0_vectors.h"
#include "dpc_test_fp.h"
#include "dpc_test_nonfinite_f32.h"
#include "unity.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

static uint32_t dpc_test_assert_count;

#if DPC_CFG_DEBUG_ASSERT_LEVEL
/* 此测试目标不链接通用 abort 回调，以便直接验证调试断言行为。 */
void dpc_assert_failed(const char *file, uint32_t line)
{
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_TRUE(line > 0u);
    ++dpc_test_assert_count;
}
#endif

void setUp(void)
{
    dpc_test_assert_count = 0u;
}

void tearDown(void)
{
}

static void test_abi_and_status(void)
{
    const uint32_t     char_bits = (uint32_t)CHAR_BIT;
    const dpc_status_t errors[4] = {DPC_ERR_PARAM, DPC_ERR_RANGE, DPC_ERR_STATE, DPC_ERR_NUMERIC};
    TEST_ASSERT_TRUE((char_bits == 8u) || (char_bits == 16u));
    TEST_ASSERT_EQUAL_UINT32(32u, sizeof(dpc_f32_t) * CHAR_BIT);
    TEST_ASSERT_EQUAL_UINT32(16u, sizeof(dpc_q15_t) * CHAR_BIT);
    TEST_ASSERT_EQUAL_UINT32(32u, sizeof(dpc_q31_t) * CHAR_BIT);
    TEST_ASSERT_EQUAL_UINT32(16u, sizeof(dpc_status_t) * CHAR_BIT);
    TEST_ASSERT_EQUAL_INT(0, DPC_OK);
    for (size_t i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_TRUE(errors[i] < 0);
    }
    TEST_ASSERT_EQUAL_UINT32(64u, sizeof(dpc_f64_t) * CHAR_BIT);
}

static void test_version_identity(void)
{
    const uint32_t code = ((uint32_t)DPC_VERSION_MAJOR << 16u) |
                          ((uint32_t)DPC_VERSION_MINOR << 8u) |
                          (uint32_t)DPC_VERSION_PATCH;
    const char *hash = dpc_config_hash();
    TEST_ASSERT_EQUAL_UINT32(code, dpc_version_get());
    TEST_ASSERT_EQUAL_STRING(DPC_CONFIG_SHA256, hash);
    TEST_ASSERT_EQUAL_UINT32(64u, strlen(hash));
    TEST_ASSERT_EQUAL_UINT32(64u, strspn(hash, "0123456789abcdef"));
}

static void test_finite_cpu(void)
{
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_isfinite_f32(0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_isfinite_f32(FLT_MAX));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_isfinite_f32(FLT_MIN));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f32(DPC_TEST_INF_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f32(DPC_TEST_NEG_INF_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f32(DPC_TEST_NAN_F32));

    TEST_ASSERT_EQUAL_UINT16(1u, dpc_isfinite_f64(0.0));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_isfinite_f64(DBL_MAX));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f64((dpc_f64_t)DPC_TEST_INF_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f64((dpc_f64_t)DPC_TEST_NAN_F32));
}

static void test_denormal_f32(void)
{
    const dpc_f32_t small = 1.0e-32f;
    const dpc_f32_t large = 1.0e-28f;
#if DPC_CFG_SAFE_DENORMAL
    TEST_ASSERT_EQUAL_FLOAT(0.0f, dpc_flush_tiny_f32(small));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, dpc_flush_tiny_f32(-small));
#else
    TEST_ASSERT_EQUAL_FLOAT(small, dpc_flush_tiny_f32(small));
    TEST_ASSERT_EQUAL_FLOAT(-small, dpc_flush_tiny_f32(-small));
#endif
    TEST_ASSERT_EQUAL_FLOAT(large, dpc_flush_tiny_f32(large));
    TEST_ASSERT_EQUAL_FLOAT(-large, dpc_flush_tiny_f32(-large));
    TEST_ASSERT_EQUAL_FLOAT(DPC_TINY_F32, dpc_flush_tiny_f32(DPC_TINY_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f32(dpc_flush_tiny_f32(DPC_TEST_NAN_F32)));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f32(dpc_flush_tiny_f32(DPC_TEST_INF_F32)));
}

static void test_denormal_f64(void)
{
    const dpc_f64_t small = 1.0e-302;
    const dpc_f64_t large = 1.0e-298;
#if DPC_CFG_SAFE_DENORMAL
    TEST_ASSERT_EQUAL_DOUBLE(0.0, dpc_flush_tiny_f64(small));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, dpc_flush_tiny_f64(-small));
#else
    TEST_ASSERT_EQUAL_DOUBLE(small, dpc_flush_tiny_f64(small));
    TEST_ASSERT_EQUAL_DOUBLE(-small, dpc_flush_tiny_f64(-small));
#endif
    TEST_ASSERT_EQUAL_DOUBLE(large, dpc_flush_tiny_f64(large));
    TEST_ASSERT_EQUAL_DOUBLE(DPC_TINY_F64, dpc_flush_tiny_f64(DPC_TINY_F64));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f64(dpc_flush_tiny_f64((dpc_f64_t)DPC_TEST_INF_F32)));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_isfinite_f64(dpc_flush_tiny_f64((dpc_f64_t)DPC_TEST_NAN_F32)));
}

static void test_trigonometric_golden_f32(void)
{
    const size_t count = sizeof(dpc_l0_sin_f32) / sizeof(dpc_l0_sin_f32[0]);
    for (size_t index = 0u; index < count; ++index)
    {
        const dpc_f32_t angle = dpc_l0_sin_f32[index].input;
        const dpc_f32_t expected = dpc_l0_sin_f32[index].expected;
        TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, expected, dpc_port_sin_poly_f32(angle));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, expected, dpc_port_sin_f32(angle));
    }
}

static void test_trigonometric_dense_f32(void)
{
    /* 端点与所有象限加密扫描，超过黄金向量的离散参考采样。 */
    const dpc_f32_t step = 6.2831853071795865f / 4096.0f;
    for (uint32_t index = 0u; index <= 4096u; ++index)
    {
        const dpc_f32_t angle = -3.1415926535897932f + (dpc_f32_t)index * step;
        TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, sinf(angle), dpc_port_sin_poly_f32(angle));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, sinf(angle), dpc_port_sin_f32(angle));
    }
}

static void test_square_root_golden_f32(void)
{
    const size_t count = sizeof(dpc_l0_sqrt_f32) / sizeof(dpc_l0_sqrt_f32[0]);
    for (size_t index = 0u; index < count; ++index)
    {
        const dpc_f32_t value = dpc_l0_sqrt_f32[index].input;
        const dpc_f32_t expected = dpc_l0_sqrt_f32[index].expected;
        const dpc_f32_t tolerance = 1.0e-6f * ((expected > 1.0f) ? expected : 1.0f);
        TEST_ASSERT_FLOAT_WITHIN(tolerance, expected, dpc_port_sqrt_f32(value));
        if (value > 0.0f)
        {
            TEST_ASSERT_FLOAT_WITHIN(tolerance, 1.0f, dpc_port_rsqrt_f32(value) * expected);
        }
    }
}

#if DPC_CFG_ENABLE_F64
static void test_trigonometric_golden_f64(void)
{
    const size_t count = sizeof(dpc_l0_sin_f64) / sizeof(dpc_l0_sin_f64[0]);
    for (size_t index = 0u; index < count; ++index)
    {
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, dpc_l0_sin_f64[index].expected,
                                  dpc_port_sin_f64(dpc_l0_sin_f64[index].input));
    }
}

static void test_square_root_golden_f64(void)
{
    const size_t count = sizeof(dpc_l0_sqrt_f64) / sizeof(dpc_l0_sqrt_f64[0]);
    for (size_t index = 0u; index < count; ++index)
    {
        const dpc_f64_t value = dpc_l0_sqrt_f64[index].input;
        const dpc_f64_t expected = dpc_l0_sqrt_f64[index].expected;
        const dpc_f64_t tolerance = 1.0e-12 * ((expected > 1.0) ? expected : 1.0);
        TEST_ASSERT_DOUBLE_WITHIN(tolerance, expected, dpc_port_sqrt_f64(value));
        if (value > 0.0)
        {
            TEST_ASSERT_DOUBLE_WITHIN(tolerance, 1.0, dpc_port_rsqrt_f64(value) * expected);
        }
    }
}
#endif

static void test_barriers_and_compiler(void)
{
    uint32_t count = 0u;
    DPC_MEM_BARRIER();
    DPC_COMPILER_BARRIER();
    TEST_ASSERT_TRUE(DPC_LIKELY(++count > 0u));
    TEST_ASSERT_EQUAL_UINT32(1u, count);
    TEST_ASSERT_FALSE(DPC_UNLIKELY((++count & 1u) != 0u));
    TEST_ASSERT_EQUAL_UINT32(2u, count);
}

static void test_assert_level(void)
{
    uint32_t count = 0u;
    DPC_ASSERT(++count > 0u);
#if DPC_CFG_DEBUG_ASSERT_LEVEL == 0
    TEST_ASSERT_EQUAL_UINT32(0u, count);
#else
    TEST_ASSERT_EQUAL_UINT32(1u, count);
#endif
#if DPC_CFG_DEBUG_ASSERT_LEVEL == 1
    DPC_ASSERT((++count & 1u) != 0u);
    TEST_ASSERT_EQUAL_UINT32(2u, count);
    TEST_ASSERT_EQUAL_UINT32(1u, dpc_test_assert_count);
#else
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_test_assert_count);
#endif
}

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_abi_and_status);
    RUN_TEST(test_version_identity);
    RUN_TEST(test_finite_cpu);
    RUN_TEST(test_denormal_f32);
    RUN_TEST(test_denormal_f64);
    RUN_TEST(test_trigonometric_golden_f32);
    RUN_TEST(test_trigonometric_dense_f32);
    RUN_TEST(test_square_root_golden_f32);
#if DPC_CFG_ENABLE_F64
    RUN_TEST(test_trigonometric_golden_f64);
    RUN_TEST(test_square_root_golden_f64);
#endif
    RUN_TEST(test_barriers_and_compiler);
    RUN_TEST(test_assert_level);
    return UNITY_END();
}
