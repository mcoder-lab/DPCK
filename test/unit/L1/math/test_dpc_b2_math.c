/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b2_math.c
 *  @brief B2 全部 L1 数学组件的 Python 黄金向量、非法参数和边界回归。
 */
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_const_f32.h"
#include "L1/math/dpc_basic_f32.h"
#include "L1/math/dpc_angle_f32.h"
#include "L1/math/dpc_trig_f32.h"
#include "L1/math/dpc_fastmath_f32.h"
#include "L1/math/dpc_interp1d_f32.h"
#include "L1/math/dpc_poly_f32.h"
#include "L1/math/dpc_interp2d_f32.h"
#include "L1/math/dpc_matrix_f32.h"
#include "L1/math/dpc_stat_f32.h"
#if DPC_CFG_ENABLE_F64
#include "L1/math/dpc_const_f64.h"
#include "L1/math/dpc_basic_f64.h"
#include "L1/math/dpc_angle_f64.h"
#include "L1/math/dpc_trig_f64.h"
#include "L1/math/dpc_fastmath_f64.h"
#include "L1/math/dpc_interp1d_f64.h"
#include "L1/math/dpc_poly_f64.h"
#include "L1/math/dpc_interp2d_f64.h"
#include "L1/math/dpc_matrix_f64.h"
#include "L1/math/dpc_stat_f64.h"
#endif
#include "dpc_b2_vectors.h"
#include "dpc_test_fp.h"
#include "dpc_test_nonfinite_f32.h"
#include "unity.h"
#include <float.h>
#include <stddef.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_basic_and_const(void)
{
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, DPC_M_PI_F32, DPC_PI_F32);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 180.0f, dpc_angle_rad_to_deg_f32(DPC_PI_F32));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, DPC_PI_F32, dpc_angle_deg_to_rad_f32(180.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 3.0f, dpc_abs_f32(-3.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -1.0f, dpc_min_f32(-1.0f, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 2.0f, dpc_max_f32(-1.0f, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -1.0f, dpc_sign_f32(-2.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_sign_f32(0.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, dpc_sign_f32(2.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_deadband_f32(0.25f, 0.5f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.5f, dpc_deadband_f32(1.0f, 0.5f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -0.5f, dpc_deadband_f32(-1.0f, 0.5f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, dpc_clamp_f32(4.0f, -1.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_sat_nan_safe_f32(DPC_TEST_NAN_F32, -1.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 2.0f, dpc_sat_nan_safe_f32(DPC_TEST_INF_F32, 2.0f, 4.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, dpc_sat_nan_safe_f32(4.0f, -1.0f, 1.0f));
}

static void test_angle_wrap(void)
{
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_angle_wrap_0_2pi_f32(-DPC_TWO_PI_F32));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, DPC_HALF_PI_F32,
                              dpc_angle_wrap_0_2pi_f32(-3.0f * DPC_HALF_PI_F32));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_angle_wrap_0_2pi_f32(DPC_TWO_PI_F32));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -DPC_HALF_PI_F32,
                              dpc_angle_wrap_pm_pi_f32(3.0f * DPC_HALF_PI_F32));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.1831853f, dpc_angle_diff_f32(0.1f, 6.2f));
}

static void test_trigonometry_golden(void)
{
    const size_t count = sizeof(dpc_b2_sin_f32) / sizeof(dpc_b2_sin_f32[0]);
    for (size_t i = 0u; i < count; ++i)
    {
        const dpc_f32_t angle = dpc_b2_sin_f32[i].x;
        const dpc_f32_t expected = dpc_b2_sin_f32[i].expected;
        dpc_sincos_f32_t sc;
        dpc_trig_sincos_f32(angle, &sc);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-6f, expected, dpc_trig_sin_f32(angle));
        TEST_ASSERT_FLOAT_WITHIN(2.0e-6f, expected, sc.sin);
        TEST_ASSERT_FLOAT_WITHIN(2.0e-6f, sc.cos, dpc_trig_cos_f32(angle));
    }
}

static void test_atan2_contract(void)
{
    dpc_f32_t angle = 10.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_trig_atan2_f32(1.0f, 0.0f, &angle));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, DPC_HALF_PI_F32, angle);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_trig_atan2_f32(-1.0f, -1.0f, &angle));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -0.75f * DPC_PI_F32, angle);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_trig_atan2_f32(0.0f, 0.0f, &angle));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, angle);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_trig_atan2_f32(DPC_TEST_NAN_F32, 1.0f, &angle));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_trig_atan2_f32(1.0f, 0.0f, NULL));
}

static void test_fastmath_golden(void)
{
    const size_t count = sizeof(dpc_b2_hypot_f32) / sizeof(dpc_b2_hypot_f32[0]);
    for (size_t i = 0u; i < count; ++i)
    {
        const dpc_b2_triple_f32_t v = dpc_b2_hypot_f32[i];
        dpc_f32_t result = -1.0f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fastmath_hypot_f32(v.x, v.y, &result));
        const dpc_f32_t tol = 0.00001f * ((v.expected > 1.0f) ? v.expected : 1.0f);
        TEST_ASSERT_FLOAT_WITHIN(tol, v.expected, result);
    }
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.25f, dpc_fastmath_recip_f32(4.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 3.0f, dpc_fastmath_sqrt_f32(9.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.25f, dpc_fastmath_rsqrt_f32(16.0f));
}

static void test_fastmath_invalid(void)
{
    dpc_f32_t result = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fastmath_hypot_f32(DPC_TEST_NAN_F32, 1.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, result);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC, dpc_fastmath_hypot_f32(FLT_MAX, FLT_MAX, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, result);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fastmath_hypot_f32(1.0f, 2.0f, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fastmath_hypot_f32(FLT_MAX, 0.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(1.0e32f, FLT_MAX, result);
}

static void test_interp1d_golden(void)
{
    const dpc_f32_t xs[4] = {0.0f, 0.25f, 1.5f, 4.0f};
    const dpc_f32_t ys[4] = {1.0f, 2.0f, -3.0f, 5.0f};
    dpc_f32_t inverses[3] = {0};
    dpc_interp1d_irregular_f32_t table;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp1d_irregular_init_f32(&table, xs, ys, inverses, 4u));
    uint32_t segment = UINT32_MAX;
    TEST_ASSERT_FLOAT_WITHIN(0.0f, ys[2], dpc_interp1d_irregular_cached_f32(&table, xs[2], &segment));
    TEST_ASSERT_EQUAL_UINT32(2u, segment);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, ys[1], dpc_interp1d_irregular_cached_f32(&table, xs[1], &segment));
    TEST_ASSERT_EQUAL_UINT32(1u, segment);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, ys[0], dpc_interp1d_irregular_cached_f32(&table, DPC_TEST_NAN_F32, &segment));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, ys[0], dpc_interp1d_irregular_cached_f32(&table, DPC_TEST_INF_F32, &segment));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, ys[3], dpc_interp1d_irregular_cached_f32(&table, 5.0f, &segment));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, ys[0], dpc_interp1d_irregular_cached_f32(&table, -1.0f, &segment));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, ys[2], dpc_interp1d_irregular_cached_f32(&table, xs[2], NULL));
    const size_t count = sizeof(dpc_b2_irregular_f32) / sizeof(dpc_b2_irregular_f32[0]);
    for (size_t i = 0u; i < count; ++i)
    {
        TEST_ASSERT_FLOAT_WITHIN(0.00005f, dpc_b2_irregular_f32[i].expected,
                                  dpc_interp1d_irregular_run_f32(&table, dpc_b2_irregular_f32[i].x));
    }
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, ys[0], dpc_interp1d_irregular_run_f32(&table, DPC_TEST_NAN_F32));
}

static void test_irregular_lookup_lengths(void)
{
    dpc_f32_t xs[66];
    dpc_f32_t ys[66];
    dpc_f32_t inverse[65];
    dpc_interp1d_irregular_f32_t table;
    for (uint32_t i = 0u; i < 66u; ++i)
    {
        xs[i] = (dpc_f32_t)(i * i);
        ys[i] = (dpc_f32_t)i;
    }
    for (uint32_t count = 2u; count <= 66u; ++count)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp1d_irregular_init_f32(&table, xs, ys, inverse, count));
        for (uint32_t i = 0u; i < count - 1u; ++i)
        {
            const dpc_f32_t x = (xs[i] + xs[i + 1u]) * 0.5f;
            const dpc_f32_t expected = ys[i] + 0.5f;
            TEST_ASSERT_FLOAT_WITHIN(0.00001f, expected, dpc_interp1d_irregular_run_f32(&table, x));
            /* 从两端交替跳转，包含单段、相邻段与跨多段回退。 */
            uint32_t segment = (i % 2u == 0u) ? count - 2u : 0u;
            TEST_ASSERT_FLOAT_WITHIN(0.00001f, expected, dpc_interp1d_irregular_cached_f32(&table, x, &segment));
            TEST_ASSERT_EQUAL_UINT32(i, segment);
        }
    }
}

static void test_irregular_near_right_knot(void)
{
    const dpc_f32_t xs[] = {-1.0f, 0.0f, 3.0f};
    const dpc_f32_t ys[] = {1048576.0f, 0.0f, -3.0f};
    dpc_f32_t inv[2];
    dpc_interp1d_irregular_f32_t table;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp1d_irregular_init_f32(&table, xs, ys, inv, 3u));
    /* 左段解析解为 -2^20 x，右节点附近从左端计算距离会舍入成 1。 */
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.015625f, dpc_interp1d_irregular_run_f32(&table, -FLT_EPSILON / 8.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_interp1d_irregular_run_f32(&table, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -1.5f, dpc_interp1d_irregular_run_f32(&table, 1.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, ys[0], dpc_interp1d_irregular_run_f32(&table, DPC_TEST_INF_F32));
    const dpc_f32_t limits[] = {-0.5f * FLT_MAX, 0.5f * FLT_MAX, 0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp1d_irregular_init_f32(&table, xs, limits, inv, 3u));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_interp1d_irregular_run_f32(&table, -0.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, limits[1], dpc_interp1d_irregular_run_f32(&table, -FLT_EPSILON / 8.0f));
}

static void test_interp1d_invalid(void)
{
    const dpc_f32_t xs[3] = {0.0f, 1.0f, 1.0f};
    const dpc_f32_t ys[3] = {1.0f, 2.0f, 3.0f};
    dpc_f32_t inverses[2] = {7.0f, 7.0f};
    dpc_interp1d_irregular_f32_t table;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_interp1d_irregular_init_f32(&table, xs, ys, inverses, 3u));
    TEST_ASSERT_NULL(table.x);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 7.0f, inverses[0]);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_interp1d_irregular_init_f32(&table, xs, ys, inverses, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_interp1d_irregular_init_f32(NULL, xs, ys, inverses, 3u));
}

static void test_interp2d_plane(void)
{
    const dpc_f32_t values[9] = {2.0f, 2.75f, 3.5f, -2.0f, -1.25f, -0.5f, -6.0f, -5.25f, -4.5f};
    dpc_interp2d_f32_t table;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp2d_init_f32(&table, values, 3u, 3u, -2.0f,
                                                           1.5f, 0.0f, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 0.375f, dpc_interp2d_run_f32(&table, -1.25f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 3.5f, dpc_interp2d_run_f32(&table, 10.0f, -1.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, -6.0f, dpc_interp2d_run_f32(&table, -10.0f, 10.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 2.0f, dpc_interp2d_run_f32(&table, DPC_TEST_NAN_F32, 0.0f));
}

static void test_interp2d_clamped_edges_preserve_small_values(void)
{
    const dpc_f32_t small = 1.0f / 64.0f;
    const dpc_f32_t values[] = {1.0e6f, small, -1.0e6f, 3.0f * small};
    dpc_interp2d_f32_t table;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp2d_init_f32(&table, values, 2u, 2u, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, small, dpc_interp2d_run_f32(&table, 1.0f, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 2.0f * small, dpc_interp2d_run_f32(&table, 2.0f, 0.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 3.0f * small, dpc_interp2d_run_f32(&table, 1.0f, 1.0f));
    const dpc_f32_t transposed[] = {1.0e6f, -1.0e6f, small, 3.0f * small};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp2d_init_f32(&table, transposed, 2u, 2u, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, small, dpc_interp2d_run_f32(&table, DPC_TEST_NAN_F32, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 3.0f * small, dpc_interp2d_run_f32(&table, 2.0f, 2.0f));
}

static void test_interp2d_invalid(void)
{
    const dpc_f32_t values[4] = {0.0f, 1.0f, 2.0f, 3.0f};
    dpc_interp2d_f32_t table;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, values, 1u, 2u, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_NULL(table.values);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, values, 2u, 2u, 0.0f, 0.0f, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_interp2d_init_f32(NULL, values, 2u, 2u, 0.0f, 1.0f, 0.0f, 1.0f));
}

static void test_poly_golden(void)
{
    const dpc_f32_t coeff[4] = {1.0f, -2.0f, 3.0f, -0.5f};
    dpc_poly_f32_t poly;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_poly_init_f32(&poly, coeff, 4u));
    const size_t count = sizeof(dpc_b2_poly_f32) / sizeof(dpc_b2_poly_f32[0]);
    for (size_t i = 0u; i < count; ++i)
    {
        dpc_f32_t result = 0.0f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_poly_eval_f32(&poly, dpc_b2_poly_f32[i].x, &result));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-4f, dpc_b2_poly_f32[i].expected, result);
    }
}

static void test_poly_invalid(void)
{
    const dpc_f32_t coeff[2] = {1.0f, 2.0f};
    dpc_poly_f32_t poly;
    dpc_f32_t result = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_poly_init_f32(&poly, coeff, 0u));
    TEST_ASSERT_NULL(poly.coeff);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_poly_init_f32(NULL, coeff, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_poly_init_f32(&poly, coeff, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_poly_eval_f32(&poly, 1000001.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, result);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_poly_eval_f32(&poly, 0.0f, NULL));
}

static void test_matrix_golden(void)
{
    const dpc_f32_t values[9] = {1.0f, 2.0f, 3.0f, 0.0f, -1.0f, 4.0f, 2.0f, 0.0f, 1.0f};
    const dpc_f32_t vector[3] = {1.0f, 2.0f, 3.0f};
    dpc_matrix_f32_t a;
    dpc_matrix_f32_t product;
    dpc_f32_t output[4] = {0};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&a, values, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_mul_f32(&a, &a, &product));
    for (uint32_t i = 0u; i < 9u; ++i)
    {
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, dpc_b2_mat3_squared_f32[i], product.values[i]);
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_mul_vec_f32(&a, vector, output));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 14.0f, output[0]);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 10.0f, output[1]);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 5.0f, output[2]);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_transpose_f32(&a, &a));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 2.0f, a.values[3]);
}

static void test_matrix_invalid(void)
{
    const dpc_f32_t values[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    dpc_matrix_f32_t a;
    dpc_matrix_f32_t result;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_init_f32(&a, values, 1u));
    TEST_ASSERT_EQUAL_UINT16(0u, a.size);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&a, values, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_mul_f32(NULL, &a, &result));
    TEST_ASSERT_EQUAL_UINT16(0u, result.size);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_mul_f32(&a, &a, NULL));
}

static void test_statistics_golden(void)
{
    const dpc_f32_t values[7] = {-3.0f, 0.0f, 5.0f, 5.0f, 1.0f, -2.0f, 4.0f};
    dpc_stat_f32_t stat;
    dpc_f32_t variance = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_init_f32(&stat));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_variance_f32(&stat, &variance));
    for (uint32_t i = 0u; i < 7u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_update_f32(&stat, values[i]));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_variance_f32(&stat, &variance));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, DPC_B2_STAT_MEAN_F32, stat.mean);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, DPC_B2_STAT_VAR_F32, variance);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, -3.0f, stat.min);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 5.0f, stat.max);
}

static void test_statistics_bounds(void)
{
    dpc_stat_f32_t stat;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_init_f32(&stat));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_update_f32(&stat, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT32(0u, stat.count);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_stat_update_f32(&stat, 1000001.0f));
    TEST_ASSERT_EQUAL_UINT32(0u, stat.count);
    stat.count = DPC_STAT_MAX_COUNT_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_stat_update_f32(&stat, 1.0f));
}

static void test_compensated_statistics(void)
{
    dpc_stat_compensated_f32_t s;
    dpc_f32_t variance = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_compensated_init_f32(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_compensated_update_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_compensated_init_f32(&s));
    /* 四个样本中仅一个高出 1 ULP，解析方差为 3/4096。 */
    for (uint32_t i = 0u; i < 4096u; ++i)
    {
        const dpc_f32_t x = ((i & 3u) == 0u) ? 800000.0625f : 800000.0f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_compensated_update_f32(&s, x));
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_compensated_update_f32(&s, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_compensated_update_f32(&s, DPC_TEST_INF_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_stat_compensated_update_f32(&s, -1000001.0f));
    TEST_ASSERT_EQUAL_UINT32(4096u, s.stats.count);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 800000.0f, s.stats.min);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 800000.0625f, s.stats.max);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-7f, 0.015625f, (s.stats.mean - 800000.0f) + s.mean_tail);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_variance_f32(&s.stats, &variance));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-9f, 3.0f / 4096.0f, variance);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_compensated_init_f32(&s));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, s.mean_tail);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, s.m2_tail);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_compensated_update_f32(&s, -1000000.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_compensated_update_f32(&s, 1000000.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_variance_f32(&s.stats, &variance));
    TEST_ASSERT_FLOAT_WITHIN(1.0e5f, 1.0e12f, variance);
}

#if DPC_CFG_ENABLE_F64
static void test_compensated_statistics_f64(void)
{
    dpc_stat_compensated_f64_t s;
    dpc_f64_t variance = 0.0;
    const dpc_f64_t step = 1.0 / 8589934592.0;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_compensated_init_f64(&s));
    for (uint32_t i = 0u; i < 4096u; ++i)
    {
        const dpc_f64_t x = ((i & 3u) == 0u) ? 800000.0 + step : 800000.0;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_compensated_update_f64(&s, x));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_variance_f64(&s.stats, &variance));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-34, 0.1875 * step * step, variance);
}
#endif

static void test_statistics_long_run(void)
{
    dpc_stat_f32_t stat;
    dpc_f32_t variance = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_init_f32(&stat));
    for (uint32_t i = 0u; i < 100000u; ++i)
    {
        const dpc_f32_t sample = ((i & 1u) == 0u) ? 1.0f : -1.0f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_update_f32(&stat, sample));
    }
    TEST_ASSERT_EQUAL_UINT32(100000u, stat.count);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_variance_f32(&stat, &variance));
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.0f, stat.mean);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, variance);
}


static void test_extra_basic_angle_and_trig(void)
{
    dpc_f32_t angle = 9.0f;
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 2.0f, dpc_min_f32(2.0f, 3.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 3.0f, dpc_max_f32(3.0f, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -2.0f, dpc_clamp_f32(-4.0f, -2.0f, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, -1.0f, dpc_sat_nan_safe_f32(-3.0f, -1.0f, 2.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.0f, dpc_angle_wrap_0_2pi_f32(0.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, DPC_HALF_PI_F32,
                              dpc_angle_wrap_0_2pi_f32(5.0f * DPC_HALF_PI_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_trig_atan2_f32(1.0f, DPC_TEST_NAN_F32, &angle));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, angle);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_trig_atan2_f32(1.0f, 1.0f, &angle));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 0.25f * DPC_PI_F32, angle);
}

static void test_extra_fastmath_cases(void)
{
    dpc_f32_t result = 5.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fastmath_hypot_f32(0.0f, DPC_TEST_INF_F32, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, result);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fastmath_hypot_f32(-4.0f, -3.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 5.0f, result);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fastmath_hypot_f32(-1.0f, -10.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 10.049875f, result);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fastmath_hypot_f32(0.0f, 0.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, result);
}

static void test_extra_interp1d_bad_tables(void)
{
    const dpc_f32_t xs[3] = {0.0f, 1.0f, 2.0f};
    const dpc_f32_t ys[3] = {1.0f, 2.0f, 3.0f};
    const dpc_f32_t negative_x[3] = {2.0f, 1.0f, 0.0f};
    const dpc_f32_t nan_x[3] = {0.0f, DPC_TEST_NAN_F32, 2.0f};
    const dpc_f32_t nan_y[3] = {1.0f, DPC_TEST_NAN_F32, 3.0f};
    dpc_f32_t inv[2] = {0};
    dpc_interp1d_irregular_f32_t table;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_interp1d_irregular_init_f32(&table, NULL, ys, inv, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_interp1d_irregular_init_f32(&table, xs, NULL, inv, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_interp1d_irregular_init_f32(&table, xs, ys, NULL, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_interp1d_irregular_init_f32(&table, xs, ys, inv, 65537u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_interp1d_irregular_init_f32(&table, negative_x, ys, inv, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_interp1d_irregular_init_f32(&table, nan_x, ys, inv, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_interp1d_irregular_init_f32(&table, xs, nan_y, inv, 3u));
    TEST_ASSERT_NULL(table.x);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp1d_irregular_init_f32(&table, xs, ys, inv, 3u));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 3.0f, dpc_interp1d_irregular_run_f32(&table, 100.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 1.0f, dpc_interp1d_irregular_run_f32(&table, -100.0f));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 2.0f, dpc_interp1d_irregular_run_f32(&table, 1.0f));
}

static void test_extra_interp2d_bad_params(void)
{
    const dpc_f32_t values[4] = {0.0f, 1.0f, 2.0f, 3.0f};
    const dpc_f32_t nan_values[4] = {0.0f, DPC_TEST_NAN_F32, 2.0f, 3.0f};
    dpc_interp2d_f32_t table;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_interp2d_init_f32(&table, NULL, 2u, 2u, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_interp2d_init_f32(&table, values, 2u, 2u, DPC_TEST_NAN_F32, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,
                          dpc_interp2d_init_f32(&table, values, 2u, 2u, 0.0f, 1.0f, DPC_TEST_NAN_F32, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, values, 65u, 2u, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, values, 2u, 65u, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, values, 2u, 2u, 0.0f, FLT_MAX, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, values, 2u, 2u, 0.0f, 1.0f, 0.0f, FLT_MAX));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, values, 2u, 2u, 1.0e20f, FLT_MIN, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, values, 2u, 2u, 0.0f, 1.0f, 1.0e20f, FLT_MIN));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&table, nan_values, 2u, 2u, 0.0f, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_NULL(table.values);
}

static void test_extra_matrix_input_validation(void)
{
    const dpc_f32_t identity[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    const dpc_f32_t bad[4] = {1.0f, DPC_TEST_NAN_F32, 0.0f, 1.0f};
    const dpc_f32_t huge[4] = {1000001.0f, 0.0f, 0.0f, 1.0f};
    dpc_matrix_f32_t a;
    dpc_matrix_f32_t b;
    dpc_matrix_f32_t result;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_init_f32(NULL, identity, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_init_f32(&a, NULL, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_init_f32(&a, bad, 2u));
    TEST_ASSERT_EQUAL_UINT16(0u, a.size);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&a, huge, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&b, huge, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_mul_f32(&a, &b, &result));
    TEST_ASSERT_EQUAL_UINT16(0u, result.size);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&a, identity, 2u));
    a.values[0] = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_transpose_f32(&a, &result));
    TEST_ASSERT_EQUAL_UINT16(0u, result.size);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_transpose_f32(&a, NULL));
}

static void test_extra_matrix_mismatch_and_vector_failures(void)
{
    const dpc_f32_t identity[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    const dpc_f32_t identity3[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    dpc_f32_t input[4] = {DPC_TEST_NAN_F32, 2.0f, 3.0f, 4.0f};
    dpc_f32_t output[4] = {9.0f, 9.0f, 9.0f, 9.0f};
    dpc_matrix_f32_t a;
    dpc_matrix_f32_t b;
    dpc_matrix_f32_t result;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&a, identity, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&b, identity3, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_mul_f32(&a, &b, &result));
    TEST_ASSERT_EQUAL_UINT16(0u, result.size);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_mul_vec_f32(&a, input, output));
    for (uint32_t i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, output[i]);
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_mul_vec_f32(&a, NULL, output));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_mul_vec_f32(NULL, input, output));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_mul_vec_f32(&a, input, NULL));
    input[0] = 3.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_mul_vec_f32(&a, input, input));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 3.0f, input[0]);
    TEST_ASSERT_FLOAT_WITHIN(1.0e-6f, 2.0f, input[1]);
}

static void test_extra_poly_bad_and_overflow(void)
{
    const dpc_f32_t coeff[2] = {1.0f, 2.0f};
    const dpc_f32_t bad[2] = {1.0f, DPC_TEST_NAN_F32};
    const dpc_f32_t excess[2] = {1.0f, 1000001.0f};
    dpc_f32_t big[DPC_POLY_MAX_COEFF_F32];
    dpc_f32_t result = 9.0f;
    dpc_poly_f32_t poly;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_poly_init_f32(&poly, NULL, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_poly_init_f32(&poly, coeff, 17u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_poly_init_f32(&poly, bad, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_poly_init_f32(&poly, excess, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_poly_init_f32(&poly, coeff, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_poly_eval_f32(&poly, DPC_TEST_NAN_F32, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, result);
    poly.count = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_poly_eval_f32(&poly, 1.0f, &result));
    poly.count = 17u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_poly_eval_f32(&poly, 1.0f, &result));
    for (uint32_t i = 0u; i < DPC_POLY_MAX_COEFF_F32; ++i)
    {
        big[i] = 1000000.0f;
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_poly_init_f32(&poly, big, DPC_POLY_MAX_COEFF_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_poly_eval_f32(&poly, 1000.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, result);
}

static void test_extra_stat_bad_and_reset(void)
{
    dpc_stat_f32_t stat;
    dpc_f32_t variance = 9.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_init_f32(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_update_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_init_f32(&stat));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_variance_f32(NULL, &variance));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, variance);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_stat_variance_f32(&stat, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_stat_update_f32(&stat, -1000001.0f));
    TEST_ASSERT_EQUAL_UINT32(0u, stat.count);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_update_f32(&stat, -2.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_update_f32(&stat, 5.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_init_f32(&stat));
    TEST_ASSERT_EQUAL_UINT32(0u, stat.count);
}
static void test_b2_remaining_validated_boundaries(void)
{
    const dpc_f32_t identity[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    const dpc_f32_t out_of_range[4] = {100000016.0f, 0.0f, 0.0f, 1.0f};
    const dpc_f32_t negative_range[4] = {-100000016.0f, 0.0f, 0.0f, 1.0f};
    const dpc_f32_t values[4] = {0.0f, 1.0f, 2.0f, 3.0f};
    const dpc_f32_t coeff[2] = {1.0f, 2.0f};
    dpc_f32_t input[4] = {DPC_MATRIX_MAX_VALUE_F32 + 16.0f, 2.0f, 0.0f, 0.0f};
    dpc_f32_t output[4] = {9.0f, 9.0f, 9.0f, 9.0f};
    dpc_f32_t result = 9.0f;
    dpc_matrix_f32_t a;
    dpc_matrix_f32_t b;
    dpc_interp2d_f32_t grid;
    dpc_poly_f32_t poly;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_init_f32(&a, identity, 5u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_init_f32(&a, identity, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_init_f32(&a, out_of_range, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_init_f32(&a, negative_range, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&a, identity, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_transpose_f32(NULL, &b));
    a.size = 5u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_matrix_mul_f32(&a, &b, &b));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f32(&a, identity, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_matrix_mul_vec_f32(&a, input, output));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, output[0]);

    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_poly_eval_f32(NULL, 1.0f, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, result);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_poly_init_f32(&poly, coeff, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_poly_eval_f32(&poly, -1000001.0f, &result));
    poly.coeff = NULL;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_poly_eval_f32(&poly, 1.0f, &result));

    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&grid, values, 2u, 2u, 0.0f, 1.0f, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&grid, values, 2u, 2u, FLT_MAX, 1.0f, 0.0f, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,
                          dpc_interp2d_init_f32(&grid, values, 2u, 2u, 0.0f, 1.0f, -FLT_MAX, 1.0f));
    TEST_ASSERT_NULL(grid.values);
}

#if DPC_CFG_ENABLE_F64
static void test_precision_f64(void)
{
    const size_t count = sizeof(dpc_b2_poly_f64) / sizeof(dpc_b2_poly_f64[0]);
    const dpc_f64_t coeff[4] = {1.0, -2.0, 3.0, -0.5};
    const dpc_f64_t x[4] = {0.0, 0.25, 1.5, 4.0};
    const dpc_f64_t values[4] = {1.0, 2.0, -3.0, 5.0};
    dpc_f64_t inv[3] = {0};
    dpc_f64_t value = 0.0;
    dpc_poly_f64_t poly;
    dpc_interp1d_irregular_f64_t table;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_poly_init_f64(&poly, coeff, 4u));
    for (size_t i = 0u; i < count; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_poly_eval_f64(&poly, dpc_b2_poly_f64[i].x, &value));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-11, dpc_b2_poly_f64[i].expected, value);
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp1d_irregular_init_f64(&table, x, values, inv, 4u));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, 3.0,
                              dpc_interp1d_irregular_run_f64(&table, 3.375));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-13, 0.25, dpc_fastmath_recip_f64(4.0));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-13, 0.5, dpc_fastmath_rsqrt_f64(4.0));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, DPC_HALF_PI_F64, dpc_trig_cos_f64(0.0) * DPC_HALF_PI_F64);
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, 0.0, dpc_sat_nan_safe_f64((dpc_f64_t)DPC_TEST_NAN_F32,
                                                                  -1.0, 1.0));
}

static void test_precision_f64_matrix_stat(void)
{
    const dpc_f64_t values[4] = {1.0, 2.0, 3.0, 4.0};
    dpc_matrix_f64_t matrix;
    dpc_matrix_f64_t product;
    dpc_stat_f64_t stat;
    dpc_f64_t variance = 0.0;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_init_f64(&matrix, values, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_matrix_mul_f64(&matrix, &matrix, &product));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-13, 7.0, product.values[0]);
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-13, 22.0, product.values[3]);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_init_f64(&stat));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_update_f64(&stat, 1.0));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_update_f64(&stat, 3.0));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_stat_variance_f64(&stat, &variance));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-13, 1.0, variance);
}
static void test_irregular_near_right_knot_f64(void)
{
    const dpc_f64_t xs[] = {-1.0, 0.0, 3.0};
    const dpc_f64_t ys[] = {-1048576.0, 0.0, 3.0};
    dpc_f64_t inv[2];
    dpc_interp1d_irregular_f64_t table;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp1d_irregular_init_f64(&table, xs, ys, inv, 3u));
    TEST_ASSERT_DOUBLE_WITHIN(0.0, -131072.0 * DBL_EPSILON,
                              dpc_interp1d_irregular_run_f64(&table, -DBL_EPSILON / 8.0));
}

static void test_precision_f64_trig_hypot_and_interp2d(void)
{
    const size_t sin_count = sizeof(dpc_b2_sin_f64) / sizeof(dpc_b2_sin_f64[0]);
    for (size_t i = 0u; i < sin_count; ++i)
    {
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, dpc_b2_sin_f64[i].expected,
                                  dpc_trig_sin_f64(dpc_b2_sin_f64[i].x));
    }
    const size_t hypot_count = sizeof(dpc_b2_hypot_f64) / sizeof(dpc_b2_hypot_f64[0]);
    for (size_t i = 0u; i < hypot_count; ++i)
    {
        const dpc_b2_triple_f64_t v = dpc_b2_hypot_f64[i];
        dpc_f64_t value = -1.0;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fastmath_hypot_f64(v.x, v.y, &value));
        const dpc_f64_t tol = 1.0e-12 * ((v.expected > 1.0) ? v.expected : 1.0);
        TEST_ASSERT_DOUBLE_WITHIN(tol, v.expected, value);
    }
    dpc_f64_t angle = 9.0;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_trig_atan2_f64(1.0, 0.0, &angle));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, DPC_HALF_PI_F64, angle);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_trig_atan2_f64(0.0, 0.0, &angle));
    TEST_ASSERT_DOUBLE_WITHIN(0.0, 0.0, angle);

    const dpc_f64_t values[4] = {0.0, 1.0, 2.0, 3.0};
    dpc_interp2d_f64_t table;
    TEST_ASSERT_EQUAL_INT(DPC_OK,
                          dpc_interp2d_init_f64(&table, values, 2u, 2u, 0.0, 1.0, 0.0, 1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, 1.5, dpc_interp2d_run_f64(&table, 0.5, 0.5));
    const dpc_f64_t small = 1.0 / 68719476736.0;
    const dpc_f64_t edge[] = {1.0e6, small, -1.0e6, 3.0 * small};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_interp2d_init_f64(&table, edge, 2u, 2u, 0.0, 1.0, 0.0, 1.0));
    TEST_ASSERT_DOUBLE_WITHIN(0.0, small, dpc_interp2d_run_f64(&table, 1.0, 0.0));
    TEST_ASSERT_DOUBLE_WITHIN(0.0, 2.0 * small, dpc_interp2d_run_f64(&table, 2.0, 0.5));
}

#endif

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_basic_and_const);
    RUN_TEST(test_angle_wrap);
    RUN_TEST(test_trigonometry_golden);
    RUN_TEST(test_atan2_contract);
    RUN_TEST(test_fastmath_golden);
    RUN_TEST(test_fastmath_invalid);
    RUN_TEST(test_interp1d_golden);
    RUN_TEST(test_irregular_lookup_lengths);
    RUN_TEST(test_irregular_near_right_knot);
    RUN_TEST(test_interp1d_invalid);
    RUN_TEST(test_interp2d_plane);
    RUN_TEST(test_interp2d_clamped_edges_preserve_small_values);
    RUN_TEST(test_interp2d_invalid);
    RUN_TEST(test_poly_golden);
    RUN_TEST(test_poly_invalid);
    RUN_TEST(test_matrix_golden);
    RUN_TEST(test_matrix_invalid);
    RUN_TEST(test_statistics_golden);
    RUN_TEST(test_statistics_bounds);
    RUN_TEST(test_extra_basic_angle_and_trig);
    RUN_TEST(test_extra_fastmath_cases);
    RUN_TEST(test_extra_interp1d_bad_tables);
    RUN_TEST(test_extra_interp2d_bad_params);
    RUN_TEST(test_extra_matrix_input_validation);
    RUN_TEST(test_extra_matrix_mismatch_and_vector_failures);
    RUN_TEST(test_extra_poly_bad_and_overflow);
    RUN_TEST(test_extra_stat_bad_and_reset);
    RUN_TEST(test_b2_remaining_validated_boundaries);
    RUN_TEST(test_statistics_long_run);
    RUN_TEST(test_compensated_statistics);
#if DPC_CFG_ENABLE_F64
    RUN_TEST(test_precision_f64);
    RUN_TEST(test_precision_f64_matrix_stat);
    RUN_TEST(test_precision_f64_trig_hypot_and_interp2d);
    RUN_TEST(test_compensated_statistics_f64);
    RUN_TEST(test_irregular_near_right_knot_f64);
#endif
    return UNITY_END();
}
