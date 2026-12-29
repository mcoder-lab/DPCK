/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_b5_pe.c
 *  @brief B5 测量与软件保护独立黄金向量、边界和异常路径。
 */
#include "L2/pe/measure/dpc_adc_cal_f32.h"
#include "L2/pe/measure/dpc_rms_f32.h"
#include "L2/pe/measure/dpc_power_f32.h"
#include "L2/pe/measure/dpc_zcd_f32.h"
#include "L2/pe/measure/dpc_ntc_f32.h"
#include "L2/pe/measure/dpc_energy_f32.h"
#include "L2/pe/measure/dpc_thd_f32.h"
#include "L2/pe/protect/dpc_thresh_f32.h"
#include "L2/pe/protect/dpc_fault.h"
#include "L2/pe/protect/dpc_i2t_f32.h"
#include "L2/pe/protect/dpc_derate_f32.h"
#include "L2/pe/protect/dpc_plausibility_f32.h"
#if DPC_CFG_ENABLE_F64
#include "L2/pe/measure/dpc_adc_cal_f64.h"
#include "L2/pe/measure/dpc_rms_f64.h"
#include "L2/pe/measure/dpc_power_f64.h"
#include "L2/pe/measure/dpc_zcd_f64.h"
#include "L2/pe/measure/dpc_ntc_f64.h"
#include "L2/pe/measure/dpc_energy_f64.h"
#include "L2/pe/measure/dpc_thd_f64.h"
#include "L2/pe/protect/dpc_thresh_f64.h"
#include "L2/pe/protect/dpc_i2t_f64.h"
#include "L2/pe/protect/dpc_derate_f64.h"
#include "L2/pe/protect/dpc_plausibility_f64.h"
#endif
#include "dpc_b5_vectors.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpc_test_fp.h"
#include "unity.h"
#include <stddef.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_adc_boot_and_legacy_calibration(void)
{
    dpc_adc_boot_f32_t boot;
    dpc_adc_cal_f32_t cal;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_init_f32(&boot, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_adc_boot_commit_f32(&boot, &cal, 0.25f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adc_boot_push_f32(&boot, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, boot.count);
    const dpc_f32_t raw[4] = {100.0f, 101.0f, 99.0f, 100.0f};
    for (uint16_t i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_push_f32(&boot, raw[i]));
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_adc_boot_push_f32(&boot, 100.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_commit_f32(&boot, &cal, 0.25f));
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, 100.0f, cal.zero);
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, 1.0f, dpc_adc_cal_run_f32(&cal, 104.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adc_boot_init_f32(&boot, 2u));
    TEST_ASSERT_EQUAL_UINT16(0u, boot.count);
}

static void test_ac_block(void)
{
    const dpc_f32_t ripple[] = {800000.0625f, 800000.0f, 800000.0f, 800000.0f};
    const dpc_f32_t limits[] = {-1000000.0f, 1000000.0f};
    const dpc_f32_t tiny[] = {-1.0e-25f, 1.0e-25f};
    const dpc_f32_t invalid[] = {0.0f, DPC_TEST_NAN_F32, DPC_TEST_INF_F32, -1000001.0f};
    dpc_f32_t value = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_rms_ac_block_f32(NULL, 2u, &value));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, value);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_rms_ac_block_f32(ripple, 4u, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_ac_block_f32(ripple, 0u, &value));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_ac_block_f32(ripple, 65u, &value));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_ac_block_f32(invalid, 2u, &value));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_ac_block_f32(&invalid[2], 1u, &value));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_ac_block_f32(&invalid[3], 1u, &value));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_ac_block_f32(limits, 2u, &value));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1000000.0f, value);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_ac_block_f32(tiny, 2u, &value));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-31f, 1.0e-25f, value);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_ac_block_f32(ripple, 4u, &value));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-8f, 0.027063294f, value);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_ac_block_f32(ripple, 1u, &value));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, value);
}

static void test_window_crest(void)
{
    dpc_rms_window_f32_t m;
    dpc_f32_t factor = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_crest_f32(NULL, &factor));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, factor);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_init_f32(&m, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_rms_window_crest_f32(&m, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_crest_f32(&m, &factor));
    for (unsigned i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&m, 0.0f));
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_window_crest_f32(&m, &factor));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, factor);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&m, -1000000.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_crest_f32(&m, &factor));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 2.0f, factor);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_window_push_f32(&m, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_window_push_f32(&m, DPC_TEST_INF_F32));
    TEST_ASSERT_EQUAL_UINT16(1u, m.index);
    for (unsigned i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&m, 0.0009765625f));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_crest_f32(&m, &factor));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, factor);
    dpc_rms_window_reset_f32(&m);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_crest_f32(&m, &factor));
    m.window = DPC_RMS_MAX_WINDOW + 1u;
    m.count = m.window;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_crest_f32(&m, &factor));
}

static void test_rms_exponential_window_cycle_gold(void)
{
    dpc_rms_f32_t exponential;
    dpc_rms_window_f32_t window;
    dpc_rms_cycle_f32_t cycle;
    dpc_f32_t value = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_init_f32(&exponential, 0.1f, 0.1f));
    dpc_rms_update_f32(&exponential, 2.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 1.41421356f, dpc_rms_value_f32(&exponential));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_init_f32(&window, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_read_f32(&window, &value));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_cycle_init_f32(&cycle));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_cycle_read_f32(&cycle, &value));
    for (uint16_t i = 0u; i < 8u; ++i)
    {
        const dpc_f32_t sample = dpc_b5_samples_f32[i];
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&window, sample));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_cycle_push_f32(&cycle, sample,
                              ((i == 3u) || (i == 7u)) ? 1u : 0u));
        if (i >= 3u)
        {
            TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_read_f32(&window, &value));
            TEST_ASSERT_FLOAT_WITHIN(0.0003f, dpc_b5_rms_window_f32[i-3u], value);
        }
        if ((i == 3u) || (i == 7u))
        {
            const uint16_t index = (uint16_t)((i == 3u) ? 0u : 1u);
            TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_cycle_read_f32(&cycle, &value));
            TEST_ASSERT_FLOAT_WITHIN(0.0003f, dpc_b5_rms_cycle_f32[index], value);
        }
    }
    dpc_rms_window_reset_f32(&window);
    TEST_ASSERT_EQUAL_UINT16(0u, window.count);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&window, 1000000.0f));
    for (unsigned j = 0u; j < 4u; ++j)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&window, (dpc_f32_t)(j + 1u)));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_read_f32(&window, &value));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 2.7386128f, value);
    window.index = window.window;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_push_f32(&window, 0.0f));
    window.window = DPC_RMS_MAX_WINDOW + 1u;
    window.count = window.window;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_read_f32(&window, &value));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_init_f32(&window, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_read_f32(&window, &value));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_cycle_push_f32(&cycle, 1.0f, 1u));
}

static void test_power_single_and_abc(void)
{
    dpc_power_f32_t single;
    dpc_power_abc_f32_t three;
    dpc_power_out_f32_t one_out;
    dpc_power_abc_out_f32_t abc_out;
    const dpc_f32_t va[3] = {1.0f, -0.5f, -0.5f};
    const dpc_f32_t ia[3] = {1.0f, -0.5f, -0.5f};
    const dpc_f32_t iq[3] = {0.0f, -0.8660254f, 0.8660254f};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_power_init_f32(&single, 0.1f, 0.1f));
    dpc_power_update_f32(&single, 2.0f, 3.0f);
    dpc_power_read_f32(&single, &one_out);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 3.0f, one_out.active);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 1.0f, one_out.power_factor);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_power_abc_init_f32(&three, 0.1f, 0.1f));
    dpc_power_abc_update_f32(&three, va, ia);
    dpc_power_abc_read_f32(&three, &abc_out);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.75f, abc_out.active);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.75f, abc_out.apparent);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 1.0f, abc_out.power_factor);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.0f, abc_out.reactive);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_power_abc_init_f32(&three, 0.1f, 0.1f));
    dpc_power_abc_update_f32(&three, va, iq);
    dpc_power_abc_read_f32(&three, &abc_out);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.0f, abc_out.active);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.75f, abc_out.reactive);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.0f, abc_out.power_factor);
}

static void test_ntc_and_derate_gold(void)
{
    const dpc_ntc_cfg_f32_t cfg = {{0.1f, 0.3f, 0.5f, 0.7f, 0.9f},
                                   {120.0f, 80.0f, 40.0f, 0.0f, -40.0f}};
    dpc_ntc_f32_t ntc;
    dpc_derate_f32_t derate;
    dpc_f32_t temperature = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ntc_init_f32(&ntc, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_derate_init_f32(&derate, 50.0f, 100.0f, 0.2f));
    for (uint16_t i = 0u; i < 6u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ntc_run_f32(&ntc, dpc_b5_ratio_f32[i], &temperature));
        TEST_ASSERT_FLOAT_WITHIN(0.0002f, dpc_b5_ntc_c_f32[i], temperature);
    }
    for (uint16_t i = 0u; i < 7u; ++i)
    {
        TEST_ASSERT_FLOAT_WITHIN(0.0002f, dpc_b5_derate_f32[i],
                                 dpc_derate_run_f32(&derate, dpc_b5_temps_f32[i]));
    }
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_derate_run_f32(&derate, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_run_f32(&ntc, 0.0f, &temperature));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_run_f32(&ntc, 1.0f, &temperature));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_run_f32(&ntc, DPC_TEST_NAN_F32, &temperature));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, temperature);
}

static void test_energy_product(void)
{
    dpc_energy_split_f32_t m;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_energy_split_precise_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_init_f32(&m, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_energy_split_precise_f32(&m, -1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_init_f32(&m, 0.001f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_precise_f32(&m, 1000.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_precise_f32(&m, -999.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_precise_f32(&m, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_precise_f32(&m, DPC_TEST_INF_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_precise_f32(&m, -1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_precise_f32(&m, -0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.001f, dpc_energy_split_net_f32(&m));
    /* 单拍主值恰好为 1 J，但存储周期乘以 1000 略大于 1 J。 */
    m.forward.joule = 1.0e9f;
    m.forward.compensation = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_precise_f32(&m, 1000.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, m.forward.saturated);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_precise_f32(&m, -1000000.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, m.reverse.saturated);
    dpc_energy_split_reset_f32(&m);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_precise_f32(&m, -123.5f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_precise_f32(&m, 123.5f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_energy_split_net_f32(&m));
}

static void test_energy_split(void)
{
    dpc_energy_split_f32_t m;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_energy_split_init_f32(NULL, 0.01f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_energy_split_init_f32(&m, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_init_f32(&m, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_energy_split_run_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_energy_split_run_f32(&m, -1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_init_f32(&m, 0.0625f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_run_f32(&m, 57600.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_run_f32(&m, -14400.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_run_f32(&m, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_run_f32(&m, DPC_TEST_INF_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_run_f32(&m, -1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_run_f32(&m, 1000001.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, dpc_energy_wh_f32(&m.forward));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.25f, dpc_energy_wh_f32(&m.reverse));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 2700.0f, dpc_energy_split_net_f32(&m));
    dpc_energy_split_reset_f32(&m);
    /* 16000 × 62500 J 恰好到上限，再加 1 J 才触发正向锁存。 */
    for (unsigned i = 0u; i < 16000u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_run_f32(&m, 1000000.0f));
    }
    TEST_ASSERT_EQUAL_UINT16(0u, m.forward.saturated);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_run_f32(&m, 16.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_run_f32(&m, -16.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_run_f32(&m, -0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_run_f32(&m, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, m.forward.saturated);
    TEST_ASSERT_EQUAL_UINT16(0u, m.reverse.saturated);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0e9f, m.forward.joule);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, m.reverse.joule);
    dpc_energy_split_reset_f32(&m);
    TEST_ASSERT_EQUAL_UINT16(0u, m.forward.saturated);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, dpc_energy_split_net_f32(&m));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_run_f32(&m, -16.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, -1.0f, dpc_energy_split_net_f32(&m));
}

static void test_energy_reversal_and_sub_ulp_limit(void)
{
    dpc_energy_f32_t energy;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_init_f32(&energy, 0.0625f));
    for (int sign = -1; sign <= 1; sign += 2)
    {
        const dpc_f32_t direction = (dpc_f32_t)sign;
        dpc_energy_reset_f32(&energy);
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f32(&energy, direction * 524288.0f));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f32(&energy, direction * 0.0078125f));
        TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f32(&energy, DPC_TEST_INF_F32));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f32(&energy, -direction * 524288.0f));
        TEST_ASSERT_FLOAT_WITHIN(0.0f, direction / 2048.0f, energy.joule);

        /* 1e9 J 处单精度间隔为 64 J。先回退 1 J，再回到边界，最后越界 1 J。 */
        dpc_energy_reset_f32(&energy);
        energy.joule = direction * 1.0e9f;
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f32(&energy, -direction * 16.0f));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f32(&energy, direction * 16.0f));
        TEST_ASSERT_EQUAL_UINT16(0u, energy.saturated);
        TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f32(&energy, direction * 16.0f));
        TEST_ASSERT_EQUAL_UINT16(1u, energy.saturated);
        TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, energy.compensation);
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f32(&energy, -direction * 1024.0f));
        TEST_ASSERT_FLOAT_WITHIN(0.0f, direction * (1.0e9f - 64.0f), energy.joule);
        TEST_ASSERT_EQUAL_UINT16(1u, energy.saturated);
    }
    dpc_energy_reset_f32(&energy);
    TEST_ASSERT_EQUAL_UINT16(0u, energy.saturated);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0625f, energy.ts);
}

static void test_energy_and_i2t_gold(void)
{
    dpc_energy_f32_t energy;
    dpc_i2t_f32_t thermal;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_init_f32(&energy, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_i2t_init_f32(&thermal, 1.0f, 0.1f, 1.0f, 0.9f));
    for (uint16_t i = 0u; i < 8u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f32(&energy, dpc_b5_power_f32[i]));
        TEST_ASSERT_FLOAT_WITHIN(0.0002f, dpc_b5_energy_j_f32[i], energy.joule);
        const uint16_t expected = (i >= 6u) ? 1u : 0u;
        TEST_ASSERT_EQUAL_UINT16(expected, dpc_i2t_run_f32(&thermal, dpc_b5_current_f32[i]));
        TEST_ASSERT_FLOAT_WITHIN(0.0002f, dpc_b5_i2t_heat_f32[i], thermal.heat);
    }
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 30.0f/3600.0f, dpc_energy_wh_f32(&energy));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f32(&energy, DPC_TEST_NAN_F32));
    dpc_energy_reset_f32(&energy);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, energy.joule);
    dpc_i2t_reset_f32(&thermal);
    TEST_ASSERT_EQUAL_UINT16(0u, thermal.tripped);
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_i2t_run_f32(&thermal, DPC_TEST_NAN_F32));
}

static void test_thd_synchronous_dft(void)
{
    dpc_thd_f32_t thd;
    dpc_f32_t ratio = -1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_init_f32(&thd, 64u, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_read_f32(&thd, &ratio));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_push_f32(&thd, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT16(0u, thd.count);
    for (uint16_t i = 0u; i < 64u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_push_f32(&thd, dpc_b5_thd_input_f32[i]));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_read_f32(&thd, &ratio));
    TEST_ASSERT_FLOAT_WITHIN(0.004f, dpc_b5_thd_expected_f32[0], ratio);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_push_f32(&thd, 0.0f));
    dpc_thd_reset_f32(&thd);
    TEST_ASSERT_EQUAL_UINT16(0u, thd.count);
    for (uint16_t i = 0u; i < 64u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_push_f32(&thd, 0.0f));
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC, dpc_thd_read_f32(&thd, &ratio));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, ratio);
}

static void test_threshold_and_plausibility_fault(void)
{
    dpc_thresh_f32_t old;
    dpc_thresh_window_f32_t guard;
    dpc_plausibility_f32_t redundant;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thresh_init_f32(&old, 2.0f, 1.0f, 2u));
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_thresh_run_f32(&old, 3.0f));
    TEST_ASSERT_EQUAL_UINT32(1u, dpc_thresh_run_f32(&old, 3.0f));
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_thresh_run_f32(&old, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thresh_window_init_f32(&guard,
                          -1.0f, -0.5f, 0.5f, 1.0f, 2u, 2u));
    const dpc_f32_t signal[9] = {-2.0f, -2.0f, -2.0f, 0.0f, 0.0f,
                                  2.0f, 2.0f, 0.0f, 0.0f};
    const uint16_t expected[9] = {0u, 1u, 1u, 1u, 0u, 0u, 2u, 2u, 0u};
    for (uint16_t i = 0u; i < 9u; ++i)
    {
        TEST_ASSERT_EQUAL_UINT16(expected[i], dpc_thresh_window_run_f32(&guard, signal[i]));
    }
    TEST_ASSERT_EQUAL_UINT16(DPC_THRESH_NUMERIC,
                             dpc_thresh_window_run_f32(&guard, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT16(DPC_THRESH_NUMERIC, dpc_thresh_window_run_f32(&guard, 0.0f));
    dpc_thresh_window_reset_f32(&guard);
    TEST_ASSERT_EQUAL_UINT16(DPC_THRESH_OK, guard.state);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_plausibility_init_f32(&redundant, 1.0f, 0.5f, 2u, 2u));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f32(&redundant, 0.0f, 2.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 0.0f, 2.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, DPC_TEST_NAN_F32, 0.0f));
}

static void test_fault_policy_and_zcd(void)
{
    dpc_fault_policy_t policy;
    dpc_zcd_f32_t zcd;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fault_policy_init(&policy,
                          DPC_FAULT_INPUT | DPC_FAULT_BUS, 2u));
    dpc_fault_policy_set(&policy, DPC_FAULT_INPUT);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_INPUT, dpc_fault_policy_primary(&policy));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_fault_policy_can_retry(&policy));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fault_policy_retry(&policy));
    TEST_ASSERT_EQUAL_UINT16(1u, policy.retries);
    dpc_fault_policy_set(&policy, DPC_FAULT_BUS | DPC_FAULT_INPUT);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_BUS, dpc_fault_policy_primary(&policy));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fault_policy_retry(&policy));
    dpc_fault_policy_set(&policy, DPC_FAULT_INPUT);
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_fault_policy_can_retry(&policy));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_fault_policy_retry(&policy));
    dpc_fault_policy_manual_reset(&policy);
    dpc_fault_policy_set(&policy, DPC_FAULT_OVERCURRENT | DPC_FAULT_BUS);
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, dpc_fault_policy_primary(&policy));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_fault_policy_can_retry(&policy));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_fault_policy_retry(&policy));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_zcd_init_f32(&zcd, 0.1f));
    TEST_ASSERT_EQUAL_UINT32(DPC_ZCD_NONE, dpc_zcd_run_f32(&zcd, -1.0f));
    TEST_ASSERT_EQUAL_UINT32(DPC_ZCD_RISING, dpc_zcd_run_f32(&zcd, 1.0f));
    TEST_ASSERT_EQUAL_UINT32(DPC_ZCD_FALLING, dpc_zcd_run_f32(&zcd, -1.0f));
}
static void test_b5_every_configuration_guard(void)
{
    const dpc_ntc_cfg_f32_t ntc_valid = {{0.1f, 0.3f, 0.5f, 0.7f, 0.9f},
                                         {120.0f, 80.0f, 40.0f, 0.0f, -40.0f}};
    dpc_ntc_cfg_f32_t cfg = ntc_valid;
    dpc_ntc_f32_t ntc;
    dpc_energy_f32_t energy;
    dpc_rms_window_f32_t window;
    dpc_rms_cycle_f32_t cycle;
    dpc_adc_boot_f32_t boot;
    dpc_power_abc_f32_t abc;
    dpc_i2t_f32_t thermal;
    dpc_derate_f32_t derate;
    dpc_plausibility_f32_t redundant;
    dpc_thd_f32_t thd;
    dpc_thresh_window_f32_t guard;
    dpc_fault_policy_t policy;
    dpc_f32_t out = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ntc_init_f32(NULL, &ntc_valid));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ntc_init_f32(&ntc, NULL));
    for (uint16_t i = 0u; i < DPC_NTC_POINTS; ++i)
    {
        cfg = ntc_valid;
        cfg.ratio[i] = DPC_TEST_NAN_F32;
        TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ntc_init_f32(&ntc, &cfg));
    }
    for (uint16_t i = 0u; i < DPC_NTC_POINTS; ++i)
    {
        cfg = ntc_valid;
        cfg.temp_c[i] = DPC_TEST_NAN_F32;
        TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ntc_init_f32(&ntc, &cfg));
    }
    cfg = ntc_valid;
    cfg.ratio[0] = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_init_f32(&ntc, &cfg));
    cfg = ntc_valid;
    cfg.ratio[0] = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_init_f32(&ntc, &cfg));
    cfg = ntc_valid;
    cfg.ratio[3] = 0.3f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_init_f32(&ntc, &cfg));
    cfg = ntc_valid;
    cfg.ratio[3] = 0.5000001f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_init_f32(&ntc, &cfg));
    cfg = ntc_valid;
    cfg.temp_c[1] = -101.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_init_f32(&ntc, &cfg));
    cfg = ntc_valid;
    cfg.temp_c[1] = 251.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_init_f32(&ntc, &cfg));
    cfg = ntc_valid;
    cfg.temp_c[2] = 80.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_init_f32(&ntc, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ntc_init_f32(&ntc, &ntc_valid));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ntc_run_f32(&ntc, 0.5f, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_ntc_run_f32(NULL, 0.5f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_run_f32(&ntc, DPC_TEST_NAN_F32, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_run_f32(&ntc, 0.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_ntc_run_f32(&ntc, 1.0f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ntc_run_f32(&ntc, 0.3f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ntc_run_f32(&ntc, 0.7f, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_energy_init_f32(NULL, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_energy_init_f32(&energy, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_init_f32(&energy, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_init_f32(&energy, 0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_init_f32(&energy, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f32(&energy, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f32(&energy, 1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f32(&energy, -1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_energy_run_f32(NULL, 1.0f));
    energy.ts = 0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_energy_run_f32(&energy, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_init_f32(&energy, 0.1f));
    energy.joule = 999999900.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f32(&energy, 1000000.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, energy.saturated);
    dpc_energy_reset_f32(&energy);
    energy.joule = -999999900.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f32(&energy, -1000000.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_rms_window_init_f32(NULL, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_window_init_f32(&window, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_window_init_f32(&window, 65u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_push_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_push_f32(&window, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_init_f32(&window, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_rms_window_read_f32(&window, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_window_read_f32(NULL, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_window_push_f32(&window, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_window_push_f32(&window, 1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_window_push_f32(&window, -1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&window, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&window, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&window, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&window, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f32(&window, 2.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_read_f32(&window, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_rms_cycle_init_f32(NULL));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_cycle_init_f32(&cycle));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_rms_cycle_read_f32(&cycle, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_cycle_read_f32(NULL, &out));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_cycle_push_f32(NULL, 1.0f, 0u));
    cycle.count = 4096u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_rms_cycle_push_f32(&cycle, 1.0f, 0u));
    cycle.count = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_cycle_push_f32(&cycle, DPC_TEST_NAN_F32, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_cycle_push_f32(&cycle, 1000001.0f, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_cycle_push_f32(&cycle, -1000001.0f, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_rms_cycle_push_f32(&cycle, 1.0f, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adc_boot_init_f32(NULL, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adc_boot_init_f32(&boot, 3u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adc_boot_init_f32(&boot, 4097u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_adc_boot_push_f32(&boot, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_init_f32(&boot, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_adc_boot_push_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adc_boot_push_f32(&boot, 1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adc_boot_push_f32(&boot, -1000001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adc_boot_push_f32(&boot, DPC_TEST_NAN_F32));
    dpc_adc_cal_f32_t cal;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adc_boot_commit_f32(&boot, NULL, 0.25f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_adc_boot_commit_f32(NULL, &cal, 0.25f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_adc_boot_commit_f32(&boot, &cal, 0.25f));
    for (uint16_t i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_push_f32(&boot, 100.0f));
    }
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_adc_boot_commit_f32(&boot, &cal, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_adc_boot_commit_f32(&boot, &cal, 0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_commit_f32(&boot, &cal, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_power_init_f32(NULL, 0.1f, 0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_power_abc_init_f32(NULL, 0.1f, 0.1f));
    TEST_ASSERT_TRUE(dpc_power_abc_init_f32(&abc, 0.0f, 0.1f) != DPC_OK);
    TEST_ASSERT_TRUE(dpc_power_abc_init_f32(&abc, 0.1f, 0.0f) != DPC_OK);
    TEST_ASSERT_TRUE(dpc_power_abc_init_f32(&abc, DPC_TEST_NAN_F32, 0.1f) != DPC_OK);
    TEST_ASSERT_TRUE(dpc_power_abc_init_f32(&abc, 0.1f, DPC_TEST_NAN_F32) != DPC_OK);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_i2t_init_f32(NULL, 1.0f, 0.1f, 1.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_i2t_init_f32(&thermal, DPC_TEST_NAN_F32, 0.1f, 1.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_i2t_init_f32(&thermal, 1.0f, DPC_TEST_NAN_F32, 1.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_i2t_init_f32(&thermal, 1.0f, 0.1f, DPC_TEST_NAN_F32, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_i2t_init_f32(&thermal, 1.0f, 0.1f, 1.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_i2t_init_f32(&thermal, 0.0f, 0.1f, 1.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_i2t_init_f32(&thermal, 1001.0f, 0.1f, 1.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_i2t_init_f32(&thermal, 1.0f, 0.0f, 1.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_i2t_init_f32(&thermal, 1.0f, 0.2f, 1.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_i2t_init_f32(&thermal, 1.0f, 0.1f, 0.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_i2t_init_f32(&thermal, 1.0f, 0.1f, 1000000128.0f, 0.9f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_i2t_init_f32(&thermal, 1.0f, 0.1f, 1.0f, -0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_i2t_init_f32(&thermal, 1.0f, 0.1f, 1.0f, 1.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_i2t_init_f32(&thermal, 1.0f, 0.1f, 1.0f, 0.9f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_i2t_run_f32(&thermal, 1001.0f));
    dpc_i2t_reset_f32(&thermal);
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_i2t_run_f32(&thermal, -1001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_derate_init_f32(NULL, 50.0f, 100.0f, 0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_derate_init_f32(&derate, DPC_TEST_NAN_F32, 100.0f, 0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_derate_init_f32(&derate, 50.0f, DPC_TEST_NAN_F32, 0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_derate_init_f32(&derate, 50.0f, 100.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_derate_init_f32(&derate, -101.0f, 100.0f, 0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_derate_init_f32(&derate, 201.0f, 220.0f, 0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_derate_init_f32(&derate, 50.0f, 251.0f, 0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_derate_init_f32(&derate, 50.0f, 50.0f, 0.2f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_derate_init_f32(&derate, 50.0f, 100.0f, -0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_derate_init_f32(&derate, 50.0f, 100.0f, 1.1f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_plausibility_init_f32(NULL, 1.0f, 0.5f, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_plausibility_init_f32(&redundant, DPC_TEST_NAN_F32, 0.5f, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_plausibility_init_f32(&redundant, 1.0f, DPC_TEST_NAN_F32, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_plausibility_init_f32(&redundant, -1.0f, 0.5f, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_plausibility_init_f32(&redundant, 1000001.0f, 0.5f, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_plausibility_init_f32(&redundant, 1.0f, -1.0f, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_plausibility_init_f32(&redundant, 1.0f, 2.0f, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_plausibility_init_f32(&redundant, 1.0f, 0.5f, 0u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_plausibility_init_f32(&redundant, 1.0f, 0.5f, 1000001u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_plausibility_init_f32(&redundant, 1.0f, 0.5f, 2u, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_plausibility_init_f32(&redundant, 1.0f, 0.5f, 2u, 1000001u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_thd_init_f32(NULL, 64u, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_init_f32(&thd, 31u, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_init_f32(&thd, 257u, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_init_f32(&thd, 64u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_init_f32(&thd, 64u, 9u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_init_f32(&thd, 32u, 16u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_thresh_window_init_f32(NULL,
                          -1.0f, -0.5f, 0.5f, 1.0f, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_thresh_window_init_f32(&guard,
                          DPC_TEST_NAN_F32, -0.5f, 0.5f, 1.0f,
                          2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_thresh_window_init_f32(&guard,
                          -1.0f, DPC_TEST_NAN_F32, 0.5f, 1.0f,
                          2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_thresh_window_init_f32(&guard,
                          -1.0f, -0.5f, DPC_TEST_NAN_F32, 1.0f,
                          2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_thresh_window_init_f32(&guard,
                          -1.0f, -0.5f, 0.5f, DPC_TEST_NAN_F32,
                          2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thresh_window_init_f32(&guard,
                          -0.5f, -0.5f, 0.5f, 1.0f,
                          2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thresh_window_init_f32(&guard,
                          -1.0f, 0.7f, 0.5f, 1.0f,
                          2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thresh_window_init_f32(&guard,
                          -1.0f, -0.5f, 1.0f, 1.0f,
                          2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thresh_window_init_f32(&guard,
                          -1.0f, -0.5f, 0.5f, 1.0f,
                          0u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thresh_window_init_f32(&guard,
                          -1.0f, -0.5f, 0.5f, 1.0f,
                          1000001u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thresh_window_init_f32(&guard,
                          -1.0f, -0.5f, 0.5f, 1.0f,
                          2u, 0u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thresh_window_init_f32(&guard,
                          -1.0f, -0.5f, 0.5f, 1.0f,
                          2u, 1000001u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_fault_policy_init(NULL, 0u, 1u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_fault_policy_init(&policy, 0u, 1001u));
}


static void test_b5_fault_priority_all_paths(void)
{
    const uint32_t ranked[] = {
        DPC_FAULT_OVERCURRENT, DPC_FAULT_OVERVOLTAGE, DPC_FAULT_NUMERIC,
        DPC_FAULT_BUS, DPC_FAULT_ENCODER, DPC_FAULT_ESTIMATOR,
        DPC_FAULT_INPUT, UINT32_C(0x80)
    };
    dpc_fault_policy_t policy;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fault_policy_init(&policy, UINT32_C(0xffffffff), 1u));
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_fault_policy_primary(&policy));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_fault_policy_can_retry(&policy));
    for (uint16_t i = 0u; i < (uint16_t)(sizeof(ranked)/sizeof(ranked[0])); ++i)
    {
        dpc_fault_policy_manual_reset(&policy);
        dpc_fault_policy_set(&policy, ranked[i]);
        TEST_ASSERT_EQUAL_UINT32(ranked[i], dpc_fault_policy_primary(&policy));
        TEST_ASSERT_EQUAL_UINT16(1u, dpc_fault_policy_can_retry(&policy));
    }
    dpc_fault_policy_manual_reset(&policy);
    dpc_fault_policy_set(&policy, UINT32_C(0xff));
    TEST_ASSERT_EQUAL_UINT32(DPC_FAULT_OVERCURRENT, dpc_fault_policy_primary(&policy));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fault_policy_retry(&policy));
    dpc_fault_policy_set(&policy, DPC_FAULT_INPUT);
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_fault_policy_can_retry(&policy));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_fault_policy_retry(&policy));
    dpc_fault_policy_manual_reset(&policy);
    TEST_ASSERT_EQUAL_UINT16(0u, policy.retries);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_fault_policy_init(&policy, DPC_FAULT_INPUT, 0u));
    dpc_fault_policy_set(&policy, DPC_FAULT_INPUT);
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_fault_policy_can_retry(&policy));
    dpc_fault_policy_set(&policy, DPC_FAULT_OVERCURRENT);
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_fault_policy_can_retry(&policy));
}

static void test_b5_thd_fault_injection_and_recovery(void)
{
    dpc_thd_f32_t thd;
    dpc_f32_t ratio = 999.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_init_f32(&thd, 64u, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_thd_read_f32(&thd, NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_read_f32(NULL, &ratio));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, ratio);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_push_f32(NULL, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_push_f32(&thd, 1001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_push_f32(&thd, -1001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_thd_push_f32(&thd, DPC_TEST_NAN_F32));
    thd.harmonic[0].count = 64u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_push_f32(&thd, 1.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, thd.count);
    dpc_thd_reset_f32(&thd);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_read_f32(&thd, &ratio));
    thd.window = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_push_f32(&thd, 1.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_read_f32(&thd, &ratio));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_init_f32(&thd, 64u, 4u));
    for (uint16_t i = 0u; i < 64u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_push_f32(&thd, dpc_b5_thd_input_f32[i]));
    }
    thd.harmonic[1].count = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_thd_read_f32(&thd, &ratio));
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, ratio);
    dpc_thd_reset_f32(&thd);
    for (uint16_t i = 0u; i < 64u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_push_f32(&thd, dpc_b5_thd_input_f32[i]));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_read_f32(&thd, &ratio));
    TEST_ASSERT_FLOAT_WITHIN(0.004f, 0.25f, ratio);
}

static void test_b5_abc_zero_and_sensor_recovery_paths(void)
{
    dpc_power_f32_t single;
    dpc_power_abc_f32_t abc;
    dpc_power_out_f32_t s;
    dpc_power_abc_out_f32_t out;
    dpc_plausibility_f32_t redundant;
    const dpc_f32_t zero[3] = {0.0f, 0.0f, 0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_power_init_f32(&single, 0.1f, 0.1f));
    dpc_power_read_f32(&single, &s);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, s.power_factor);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_power_abc_init_f32(&abc, 0.1f, 0.1f));
    dpc_power_abc_update_f32(&abc, zero, zero);
    dpc_power_abc_read_f32(&abc, &out);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, out.apparent);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, out.power_factor);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_plausibility_init_f32(&redundant, 1.0f, 0.5f, 3u, 3u));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f32(&redundant, 2.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f32(&redundant, 2.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f32(&redundant, 2.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 2.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 2.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 0.0f, DPC_TEST_NAN_F32));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, -2.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f32(&redundant, 0.0f, 0.0f));
}
#if DPC_CFG_ENABLE_F64
static void test_energy_split_f64(void)
{
    dpc_energy_split_f64_t m;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_init_f64(&m, 0.001));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_precise_f64(&m, -1000.0));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_precise_f64(&m, 999.0));
    TEST_ASSERT_DOUBLE_WITHIN(0.0, -0.001, dpc_energy_split_net_f64(&m));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_init_f64(&m, 0.0625));
    m.reverse.joule = 1.0e9;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_split_run_f64(&m, -1.0e-9));
    TEST_ASSERT_EQUAL_UINT16(1u, m.reverse.saturated);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_split_run_f64(&m, 16.0));
    TEST_ASSERT_EQUAL_UINT16(0u, m.forward.saturated);
    TEST_ASSERT_DOUBLE_WITHIN(0.0, -999999999.0, dpc_energy_split_net_f64(&m));
    dpc_energy_split_reset_f64(&m);
    TEST_ASSERT_EQUAL_UINT16(0u, m.reverse.saturated);
    TEST_ASSERT_DOUBLE_WITHIN(0.0, 0.0, dpc_energy_split_net_f64(&m));
}

static void test_energy_reversal_f64(void)
{
    dpc_energy_f64_t energy;
    const dpc_f64_t small = 1.0 / 68719476736.0;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_init_f64(&energy, 0.0625));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f64(&energy, 524288.0));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f64(&energy, small));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f64(&energy, -524288.0));
    TEST_ASSERT_DOUBLE_WITHIN(0.0, small / 16.0, energy.joule);
    energy.joule = 1.0e9;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_energy_run_f64(&energy, small));
    TEST_ASSERT_EQUAL_UINT16(1u, energy.saturated);
}

static void test_b5_double_precision_gold(void)
{
    const dpc_ntc_cfg_f64_t ntc_cfg = {{0.1, 0.3, 0.5, 0.7, 0.9},
                                       {120.0, 80.0, 40.0, 0.0, -40.0}};
    const dpc_f64_t raw[4] = {100.0, 101.0, 99.0, 100.0};
    dpc_ntc_f64_t ntc;
    dpc_derate_f64_t derate;
    dpc_energy_f64_t energy;
    dpc_i2t_f64_t i2t;
    dpc_rms_window_f64_t window;
    dpc_rms_cycle_f64_t cycle;
    dpc_adc_boot_f64_t boot;
    dpc_adc_cal_f64_t cal;
    dpc_thd_f64_t thd;
    dpc_plausibility_f64_t redundant;
    dpc_thresh_window_f64_t guard;
    dpc_power_abc_f64_t abc;
    dpc_power_abc_out_f64_t out;
    dpc_f64_t result = 0.0;
    const dpc_f64_t va[3] = {1.0, -0.5, -0.5};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ntc_init_f64(&ntc, &ntc_cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_derate_init_f64(&derate, 50.0, 100.0, 0.2));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_init_f64(&energy, 0.1));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_i2t_init_f64(&i2t, 1.0, 0.1, 1.0, 0.9));
    const dpc_f64_t tiny[] = {1.0e-200, -1.0e-200};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_ac_block_f64(tiny, 2u, &result));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-214, 1.0e-200, result);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_init_f64(&window, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_cycle_init_f64(&cycle));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_init_f64(&boot, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_init_f64(&thd, 64u, 4u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_plausibility_init_f64(&redundant, 1.0, 0.5, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thresh_window_init_f64(&guard,
                          -1.0, -0.5, 0.5, 1.0, 2u, 2u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_power_abc_init_f64(&abc, 0.1, 0.1));
    dpc_power_abc_update_f64(&abc, va, va);
    dpc_power_abc_read_f64(&abc, &out);
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, 0.75, out.active);
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, 1.0, out.power_factor);
    for (uint16_t i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_push_f64(&boot, raw[i]));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_adc_boot_commit_f64(&boot, &cal, 0.25));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-12, 1.0, dpc_adc_cal_run_f64(&cal, 104.0));
    for (uint16_t i = 0u; i < 6u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_ntc_run_f64(&ntc, dpc_b5_ratio_f64[i], &result));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, dpc_b5_ntc_c_f64[i], result);
    }
    for (uint16_t i = 0u; i < 7u; ++i)
    {
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, dpc_b5_derate_f64[i],
                                  dpc_derate_run_f64(&derate, dpc_b5_temps_f64[i]));
    }
    for (uint16_t i = 0u; i < 8u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_energy_run_f64(&energy, dpc_b5_power_f64[i]));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, dpc_b5_energy_j_f64[i], energy.joule);
        const uint16_t expected_trip = (i >= 6u) ? 1u : 0u;
        TEST_ASSERT_EQUAL_UINT16(expected_trip, dpc_i2t_run_f64(&i2t, dpc_b5_current_f64[i]));
        TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, dpc_b5_i2t_heat_f64[i], i2t.heat);
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_push_f64(&window, dpc_b5_samples_f64[i]));
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_cycle_push_f64(&cycle, dpc_b5_samples_f64[i],
                              ((i == 3u) || (i == 7u)) ? 1u : 0u));
        if (i >= 3u)
        {
            TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_window_read_f64(&window, &result));
            TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, dpc_b5_rms_window_f64[i-3u], result);
        }
        if ((i == 3u) || (i == 7u))
        {
            const uint16_t index = (uint16_t)((i == 3u) ? 0u : 1u);
            TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_rms_cycle_read_f64(&cycle, &result));
            TEST_ASSERT_DOUBLE_WITHIN(1.0e-10, dpc_b5_rms_cycle_f64[index], result);
        }
    }
    TEST_ASSERT_EQUAL_UINT16(0u, dpc_plausibility_run_f64(&redundant, 0.0, 2.0));
    TEST_ASSERT_EQUAL_UINT16(1u, dpc_plausibility_run_f64(&redundant, 0.0, 2.0));
    TEST_ASSERT_EQUAL_UINT16(DPC_THRESH_OK, dpc_thresh_window_run_f64(&guard, -2.0));
    TEST_ASSERT_EQUAL_UINT16(DPC_THRESH_LOW, dpc_thresh_window_run_f64(&guard, -2.0));
    for (uint16_t i = 0u; i < 64u; ++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_push_f64(&thd, dpc_b5_thd_input_f64[i]));
    }
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_thd_read_f64(&thd, &result));
    TEST_ASSERT_DOUBLE_WITHIN(1.0e-9, dpc_b5_thd_expected_f64[0], result);
}
#endif

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_adc_boot_and_legacy_calibration);
    RUN_TEST(test_ac_block);
    RUN_TEST(test_window_crest);
    RUN_TEST(test_rms_exponential_window_cycle_gold);
    RUN_TEST(test_power_single_and_abc);
    RUN_TEST(test_ntc_and_derate_gold);
    RUN_TEST(test_energy_and_i2t_gold);
    RUN_TEST(test_energy_product);
    RUN_TEST(test_energy_split);
    RUN_TEST(test_energy_reversal_and_sub_ulp_limit);
    RUN_TEST(test_thd_synchronous_dft);
    RUN_TEST(test_threshold_and_plausibility_fault);
    RUN_TEST(test_fault_policy_and_zcd);
    RUN_TEST(test_b5_every_configuration_guard);
    RUN_TEST(test_b5_fault_priority_all_paths);
    RUN_TEST(test_b5_thd_fault_injection_and_recovery);
    RUN_TEST(test_b5_abc_zero_and_sensor_recovery_paths);
#if DPC_CFG_ENABLE_F64
    RUN_TEST(test_b5_double_precision_gold);
    RUN_TEST(test_energy_split_f64);
    RUN_TEST(test_energy_reversal_f64);
#endif
    return UNITY_END();
}
