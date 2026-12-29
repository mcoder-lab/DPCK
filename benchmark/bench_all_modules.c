/* SPDX-License-Identifier: Apache-2.0 */
/** @file bench_all_modules.c
 *  @brief DPCK 跨平台核心热路径 CPU 周期与耗时基准测试（优化项 #9）。
 *  @details 测量 L1/L2/L3 与 Q15/Q31 定点核心模块的每拍耗时（ns/step）及 CPU 周期数，
 *           支持人类可读表格与 --json 结构化输出，供文档自动化生成性能预算表。
 */
#include "L1/dsp/dpc_biquad_f32.h"
#include "L1/dsp/dpc_lpf1_f32.h"
#if DPC_CFG_MOD_HPF1
#include "L1/dsp/dpc_hpf1_f32.h"
#endif
#include "L1/dsp/dpc_transform_f32.h"
#if DPC_CFG_MOD_INTERP1D
#include "L1/math/dpc_interp1d_f32.h"
#endif
#include "L1/math/dpc_qmath.h"
#include "L1/math/dpc_trig_f32.h"
#include "L2/ctrl/controller/dpc_2p2z_f32.h"
#include "L2/ctrl/controller/dpc_3p3z_f32.h"
#include "L2/ctrl/controller/dpc_notch_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/controller/dpc_pi_q31.h"
#include "L2/ctrl/controller/dpc_pid_f32.h"
#include "L2/ctrl/controller/dpc_pr_f32.h"
#include "L2/ctrl/observer/dpc_smo_f32.h"
#include "L2/ctrl/observer/dpc_sogi_pll_f32.h"
#include "L2/ctrl/observer/dpc_srf_pll_f32.h"
#if DPC_CFG_MOD_ENERGY
#include "L2/pe/measure/dpc_energy_f32.h"
#endif
#if DPC_CFG_MOD_RMS
#include "L2/pe/measure/dpc_rms_f32.h"
#endif
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/modulation/dpc_svpwm_q15.h"
#include "L3/app/motor/bldc/dpc_mc_bldc_f32.h"
#include "L3/app/motor/foc/dpc_mc_foc_f32.h"
#include "L3/app/power/dcac/dpc_grid_tie_f32.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "L3/app/power/pfc/dpc_vienna_pfc_f32.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static volatile dpc_f32_t g_sink_f32 = 0.0f;
static volatile int32_t   g_sink_i32 = 0;

typedef struct
{
    const char *layer;
    const char *module;
    const char *entry;
    uint32_t    iters;
    double      ns_per_step;
    double      cycles_per_step;
} bench_result_t;

static double now_ns(void)
{
    return ((double)clock() * 1.0e9) / (double)CLOCKS_PER_SEC;
}

static uint64_t read_cycles(void)
{
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__)
#if defined(_MSC_VER)
    return __rdtsc();
#else
    uint32_t lo = 0u;
    uint32_t hi = 0u;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
#endif
#elif defined(__ARM_ARCH_7A__)
    uint32_t c = 0u;
    __asm__ __volatile__("mrc p15, 0, %0, c9, c13, 0" : "=r"(c));
    return (uint64_t)c;
#else
    return 0u;
#endif
}

#define RUN_BENCH(RES_ARR, IDX, LAYER, MOD, ENTRY, ITERS, BODY)                         \
    do                                                                                  \
    {                                                                                   \
        const uint32_t _n  = (ITERS);                                                   \
        const double   _t0 = now_ns();                                                  \
        const uint64_t _c0 = read_cycles();                                             \
        for (uint32_t _i = 0u; _i < _n; ++_i)                                           \
        {                                                                               \
            BODY                                                                        \
        }                                                                               \
        const uint64_t _c1 = read_cycles();                                             \
        const double   _t1 = now_ns();                                                  \
        (RES_ARR)[(IDX)].layer           = (LAYER);                                     \
        (RES_ARR)[(IDX)].module          = (MOD);                                       \
        (RES_ARR)[(IDX)].entry           = (ENTRY);                                     \
        (RES_ARR)[(IDX)].iters           = _n;                                          \
        (RES_ARR)[(IDX)].ns_per_step     = (_t1 > _t0) ? ((_t1 - _t0) / (double)_n) : 0.0; \
        (RES_ARR)[(IDX)].cycles_per_step = (_c1 > _c0) ? ((double)(_c1 - _c0) / (double)_n) : 0.0; \
        ++(IDX);                                                                        \
    } while (0)

int main(int argc, char **argv)
{
    const int json_mode = (argc > 1) && (strcmp(argv[1], "--json") == 0);
    bench_result_t results[48];
    int            count = 0;

    /* Prepare instances. */
    dpc_sincos_f32_t sc = {0.0f, 1.0f};
    dpc_sincos_q15_t sc_q15;
    dpc_abc_f32_t    abc = {1.0f, -0.5f, -0.5f};
    dpc_ab_f32_t     ab  = {0.3f, 0.2f};
    dpc_dq_f32_t     dq  = {0.0f, 0.0f};
    dpc_ab_q15_t     ab_q = {10000, -5000};
    dpc_dq_q15_t     dq_q;

    dpc_lpf1_f32_t lpf;
    (void)dpc_lpf1_init_f32(&lpf, 5.0e-5f, 1.0e-3f);

    const dpc_biquad_cfg_f32_t bq_cfg = {0.067455f, 0.134911f, 0.067455f, -1.14298f, 0.41280f};
    dpc_biquad_f32_t           bq;
    (void)dpc_biquad_init_f32(&bq, &bq_cfg);

    const dpc_pi_cfg_f32_t pi_cfg = {0.5f, 200.0f, 5.0e-5f, -1.0f, 1.0f};
    dpc_pi_f32_t           pi;
    (void)dpc_pi_init_f32(&pi, &pi_cfg);

    const dpc_pi_cfg_q31_t qpi_cfg = {dpc_f32_to_q31(0.5f), dpc_f32_to_q31(0.01f), 0u, 0u, -DPC_Q31_MAX, DPC_Q31_MAX};
    dpc_pi_q31_t           qpi;
    (void)dpc_pi_init_q31(&qpi, &qpi_cfg);

    const dpc_pid_cfg_f32_t pid_cfg = {1.0f, 500.0f, 0.0005f, 1.0f, 5.0e-5f, 5.0e-4f, -10.0f, 10.0f};
    dpc_pid_f32_t           pid;
    (void)dpc_pid_init_f32(&pid, &pid_cfg);

    const dpc_2p2z_cfg_f32_t c2_cfg = {{0.5f, 0.2f, 0.05f}, {-0.8f, 0.15f}, -1.0f, 1.0f};
    dpc_2p2z_f32_t           c2;
    (void)dpc_2p2z_init_f32(&c2, &c2_cfg);

    const dpc_3p3z_cfg_f32_t c3_cfg = {{0.5f, 0.2f, 0.05f, 0.01f}, {-0.8f, 0.15f, -0.02f}, -1.0f, 1.0f};
    dpc_3p3z_f32_t           c3;
    (void)dpc_3p3z_init_f32(&c3, &c3_cfg);

    const dpc_pr_cfg_f32_t pr_cfg = {5.0e-5f, 1.0f, 50.0f, 314.159f, 5.0f, -20.0f, 20.0f};
    dpc_pr_f32_t           pr;
    (void)dpc_pr_init_f32(&pr, &pr_cfg);

    const dpc_notch_cfg_f32_t notch_cfg = {5.0e-5f, 100.0f, 0.05f, 0.3f};
    dpc_notch_f32_t           notch;
    (void)dpc_notch_init_f32(&notch, &notch_cfg);

    const dpc_srf_pll_cfg_f32_t srf_cfg = {1.0e-4f, 120.0f, 3600.0f, 314.159f, 250.0f, 380.0f};
    dpc_srf_pll_f32_t           srf;
    (void)dpc_srf_pll_init_f32(&srf, &srf_cfg);

    const dpc_sogi_pll_cfg_f32_t sogi_cfg = {srf_cfg, 1.414f, 311.0f};
    dpc_sogi_pll_f32_t           sogi;
    (void)dpc_sogi_pll_init_f32(&sogi, &sogi_cfg);

    const dpc_smo_cfg_f32_t smo_cfg = {
        {5.0e-5f, 120.0f, 3600.0f, 300.0f, 10.0f, 1000.0f},
        0.5f, 0.002f, 6.0f, 0.5f, 0.0005f, 0.2f, 0.5f, 0.15f, 20u,
    };
    dpc_smo_f32_t           smo;
    (void)dpc_smo_init_f32(&smo, &smo_cfg);

    const dpc_buck_cfg_f32_t buck_cfg = {
        DPC_BUCK_CURRENT_MODE, 2.0e-5f, 4000.0f, 20.0f, 60.0f, 24.0f, 25.0f,
        {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, 0.0f, 0.9f},
        {1.0f, 450.0f, 2.0e-5f, -2.0f, 16.0f},
        {0.08f, 320.0f, 2.0e-5f, 0.0f, 0.92f},
    };
    dpc_buck_f32_t buck;
    (void)dpc_buck_init_f32(&buck, &buck_cfg);
    const dpc_buck_in_f32_t buck_in = {48.0f, 11.9f, 4.0f, 12.0f, 1u, 1u};
    dpc_buck_out_f32_t      buck_out;

    const dpc_mc_foc_cfg_f32_t foc_cfg = {
        {{2.5f, 500.0f, 5.0e-5f, -24.0f, 24.0f}, {2.5f, 500.0f, 5.0e-5f, -24.0f, 24.0f},
         0.002f, 0.002f, 0.04f, 0.02f, 0.01f, 0.15f},
        {0.18f, 12.0f, 5.0e-4f, -12.0f, 12.0f},
        {4096u, 0u, 4u, 1}, 0.003f, 300.0f, 25.0f, 20.0f, 70.0f,
    };
    dpc_mc_foc_f32_t foc;
    (void)dpc_mc_foc_init_f32(&foc, &foc_cfg);
    const dpc_mc_foc_in_f32_t foc_in = {{1.0f, -0.5f, -0.5f}, 48.0f, 1024u, 1u, 1u};
    dpc_mc_foc_out_f32_t      foc_out;

    const dpc_grid_tie_cfg_f32_t gt_cfg = {
        srf_cfg, {4.0f, 1200.0f, 1.0e-4f, -350.0f, 350.0f}, {4.0f, 1200.0f, 1.0e-4f, -350.0f, 350.0f},
        1.0e-4f, 311.0f, 120.0f, 360.0f, 550.0f, 850.0f, 50.0f, 30.0f, 4000.0f, 4.0e-3f, 0.0f, 0.05f, 0.02f, 0.08f, 20u,
    };
    dpc_grid_tie_f32_t gt;
    (void)dpc_grid_tie_init_f32(&gt, &gt_cfg);
    const dpc_grid_tie_in_f32_t gt_in = {{311.0f, -155.5f, -155.5f}, {10.0f, -5.0f, -5.0f}, {0.0f, 0.0f, 0.0f},
                                         700.0f, 10.0f, 0.0f, 1u, 1u, 1u, 1u};
    dpc_grid_tie_out_f32_t      gt_out;

    const dpc_vienna_pfc_cfg_f32_t vpfc_cfg = {
        srf_cfg, {0.08f, 6.0f, 1.0e-4f, 0.0f, 30.0f}, {0.002f, 0.05f, 1.0e-4f, -0.15f, 0.15f},
        {5.0f, 1500.0f, 1.0e-4f, -350.0f, 350.0f}, {5.0f, 1500.0f, 1.0e-4f, -350.0f, 350.0f},
        1.0e-4f, 311.0f, 240.0f, 370.0f, 550.0f, 900.0f, 500.0f, 80.0f, 0.20f, 30.0f, 5.0f, 45.0f, 500.0f, 4.0e-3f,
        0.02f, 0.10f, 20u,
    };
    dpc_vienna_pfc_f32_t vpfc;
    (void)dpc_vienna_pfc_init_f32(&vpfc, &vpfc_cfg);
    const dpc_vienna_pfc_in_f32_t vpfc_in = {{311.0f, -155.5f, -155.5f}, {10.0f, -5.0f, -5.0f}, 360.0f, 360.0f, 720.0f,
                                             0.0f, 1u, 1u, 1u, 1u};
    dpc_vienna_pfc_out_f32_t      vpfc_out;

    const dpc_mc_bldc_cfg_f32_t bldc_cfg = {
        {0.04f, 1.5f, 5.0e-5f, 0.0f, 12.0f}, {0.06f, 250.0f, 5.0e-5f, 0.0f, 0.92f}, 5.0e-5f, DPC_BLDC_MODE_HALL, 4u,
        0.15f, 200u, 0.20f, 20.0f, 100.0f, 200.0f, 0.2f, 5u, 2000u, 500.0f, 300.0f, 12.0f, 20.0f, 20.0f, 80.0f, 0.02f,
        0.92f, {0u},
    };
    dpc_mc_bldc_f32_t bldc;
    (void)dpc_mc_bldc_init_f32(&bldc, &bldc_cfg);
    const dpc_mc_bldc_in_f32_t bldc_in = {{24.0f, 12.0f, 0.0f}, 2.0f, 48.0f, 100.0f, 1u, 1u, 1u, 1u};
    dpc_mc_bldc_out_f32_t      bldc_out;

    /* Run benchmarks (iterations chosen for ~50-150 ms per benchmark for stable timing). */
    const uint32_t n_fast = 5000000u;
    const uint32_t n_med  = 2000000u;
    const uint32_t n_l3   = 1000000u;

#if DPC_CFG_MOD_HPF1
    dpc_hpf1_f32_t hp;
    if (dpc_hpf1_init_f32(&hp, 1.0f, 1.0f, DPC_HPF1_BE) != DPC_OK)
    {
        return 1;
    }
    dpc_hpf1_reset_f32(&hp, 400.0f);
    RUN_BENCH(results, count, "L1", "HPF ADC", "hpf_adc", n_fast, {
        g_sink_f32 = dpc_hpf1_run_f32(&hp, 400.0f + 0.125f * (dpc_f32_t)(_i & 1u));
    });
    dpc_hpf1_reset_f32(&hp, 8388608.0f);
    RUN_BENCH(results, count, "L1", "HPF DC ripple", "hpf_bias", n_fast, {
        g_sink_f32 = dpc_hpf1_run_f32(&hp, 8388608.0f + (dpc_f32_t)(_i & 1u));
    });
    dpc_hpf1_reset_f32(&hp, 0.0f);
    RUN_BENCH(results, count, "L1", "HPF reversal", "hpf_reversal", n_fast, {
        g_sink_f32 = dpc_hpf1_run_f32(&hp, ((_i & 1u) == 0u) ? -1.0f : 1.0f);
    });
#endif

#if DPC_CFG_MOD_INTERP1D
    dpc_f32_t xs[257] = {0};
    dpc_f32_t ys[257] = {0};
    dpc_f32_t inverse[256];
    dpc_interp1d_irregular_f32_t lut;
    for (unsigned j = 1u; j <= 256u; ++j)
    {
        xs[j] = xs[j - 1u] + (dpc_f32_t)(1u + (j % 7u));
        ys[j] = (dpc_f32_t)(j % 13u);
    }
    if (dpc_interp1d_irregular_init_f32(&lut, xs, ys, inverse, 257u) != DPC_OK)
    {
        return 1;
    }
    uint32_t segment = 0u;
    RUN_BENCH(results, count, "L1", "LUT scan", "irregular_scan", n_fast, {
        g_sink_f32 = dpc_interp1d_irregular_run_f32(&lut, (dpc_f32_t)(_i & 65535u) / 64.0f);
    });
    RUN_BENCH(results, count, "L1", "LUT scan cached", "irregular_scan_cached", n_fast, {
        g_sink_f32 = dpc_interp1d_irregular_cached_f32(&lut, (dpc_f32_t)(_i & 65535u) / 64.0f, &segment);
    });
    /* Traverse consecutive segments in both directions, sampling inside each interval. */
    RUN_BENCH(results, count, "L1", "LUT walk", "irregular_walk", n_fast, {
        const uint32_t phase = _i & 511u;
        const uint32_t j = (phase < 256u) ? phase : 511u - phase;
        g_sink_f32 = dpc_interp1d_irregular_run_f32(&lut, xs[j] + 0.5f);
    });
    RUN_BENCH(results, count, "L1", "LUT walk cached", "irregular_walk_cached", n_fast, {
        const uint32_t phase = _i & 511u;
        const uint32_t j = (phase < 256u) ? phase : 511u - phase;
        g_sink_f32 = dpc_interp1d_irregular_cached_f32(&lut, xs[j] + 0.5f, &segment);
    });
    RUN_BENCH(results, count, "L1", "LUT jump", "irregular_jump", n_fast, {
        g_sink_f32 = dpc_interp1d_irregular_run_f32(&lut, (dpc_f32_t)((_i * 7919u) & 65535u) / 64.0f);
    });
    RUN_BENCH(results, count, "L1", "LUT jump cached", "irregular_jump_cached", n_fast, {
        const dpc_f32_t query = (dpc_f32_t)((_i * 7919u) & 65535u) / 64.0f;
        g_sink_f32 = dpc_interp1d_irregular_cached_f32(&lut, query, &segment);
    });
#endif
#if DPC_CFG_MOD_ENERGY
    dpc_energy_f32_t energy;
    dpc_energy_split_f32_t split;
    if ((dpc_energy_init_f32(&energy, 0.001f) != DPC_OK) ||
        (dpc_energy_split_init_f32(&split, 0.001f) != DPC_OK))
    {
        return 1;
    }
    RUN_BENCH(results, count, "L2", "Signed steady", "energy_signed_steady", n_fast, {
        (void)dpc_energy_run_f32(&energy, 1024.0f);
    });
    RUN_BENCH(results, count, "L2", "Split steady", "energy_split_steady", n_fast, {
        (void)dpc_energy_split_run_f32(&split, 1024.0f);
    });
    dpc_energy_split_reset_f32(&split);
    RUN_BENCH(results, count, "L2", "Precise steady", "energy_precise_steady", n_fast, {
        (void)dpc_energy_split_precise_f32(&split, 1024.0f);
    });
    dpc_energy_reset_f32(&energy);
    dpc_energy_split_reset_f32(&split);
    RUN_BENCH(results, count, "L2", "Energy signed", "dpc_energy_run_f32", n_fast, {
        (void)dpc_energy_run_f32(&energy, ((_i & 1u) != 0u) ? 1024.0f : -768.0f);
    });
    RUN_BENCH(results, count, "L2", "Energy split", "dpc_energy_split_run_f32", n_fast, {
        (void)dpc_energy_split_run_f32(&split, ((_i & 1u) != 0u) ? 1024.0f : -768.0f);
    });
    dpc_energy_split_reset_f32(&split);
    RUN_BENCH(results, count, "L2", "Energy precise", "dpc_energy_split_precise_f32", n_fast, {
        (void)dpc_energy_split_precise_f32(&split, ((_i & 1u) != 0u) ? 1024.0f : -768.0f);
    });
#endif
#if DPC_CFG_MOD_RMS
    dpc_f32_t samples[64];
    for (unsigned i = 0u; i < 64u; ++i)
    {
        samples[i] = (i % 4u == 0u) ? 800000.0625f : 800000.0f;
    }
    RUN_BENCH(results, count, "L2", "AC RMS block 64", "dpc_rms_ac_block_f32", n_med, {
        dpc_f32_t result = 0.0f;
        (void)dpc_rms_ac_block_f32(samples, 64u, &result);
        g_sink_f32 = result;
    });
    dpc_rms_window_f32_t rms;
    if (dpc_rms_window_init_f32(&rms, 64u) != DPC_OK)
    {
        return 1;
    }
    RUN_BENCH(results, count, "L2", "RMS push 64", "dpc_rms_window_push_f32", n_fast, {
        (void)dpc_rms_window_push_f32(&rms, (dpc_f32_t)(_i & 255u));
    });
    RUN_BENCH(results, count, "L2", "RMS read 64", "dpc_rms_window_read_f32", n_fast, {
        dpc_f32_t result = 0.0f;
        (void)dpc_rms_window_read_f32(&rms, &result);
        g_sink_f32 = result;
    });
    RUN_BENCH(results, count, "L2", "Crest read 64", "dpc_rms_window_crest_f32", n_fast, {
        dpc_f32_t result = 0.0f;
        (void)dpc_rms_window_crest_f32(&rms, &result);
        g_sink_f32 = result;
    });
#endif
    RUN_BENCH(results, count, "L1", "Trig f32", "dpc_trig_sincos_f32", n_fast, {
        dpc_trig_sincos_f32((dpc_f32_t)(_i & 1023u) * 0.003f, &sc);
        g_sink_f32 = sc.sin + sc.cos;
    });
    RUN_BENCH(results, count, "L1", "Trig Q15", "dpc_trig_sincos_q15", n_fast, {
        dpc_trig_sincos_q15((uint16_t)(_i * 37u), &sc_q15);
        g_sink_i32 = (int32_t)sc_q15.sin + (int32_t)sc_q15.cos;
    });
    RUN_BENCH(results, count, "L1", "Clarke+Park f32", "dpc_clarke+park_f32", n_fast, {
        dpc_clarke_f32(&abc, &ab);
        dpc_park_f32(&ab, &sc, &dq);
        g_sink_f32 = dq.d + dq.q;
    });
    RUN_BENCH(results, count, "L1", "Clarke+Park Q15", "dpc_clarke+park_q15", n_fast, {
        dpc_clarke_q15(10000, -5000, &ab_q);
        dpc_park_q15(&ab_q, &sc_q15, &dq_q);
        g_sink_i32 = (int32_t)dq_q.d + (int32_t)dq_q.q;
    });
    RUN_BENCH(results, count, "L1", "LPF1 f32", "dpc_lpf1_run_f32", n_fast, {
        g_sink_f32 = dpc_lpf1_run_f32(&lpf, 1.0f);
    });
    RUN_BENCH(results, count, "L1", "Biquad f32", "dpc_biquad_run_f32", n_fast, {
        g_sink_f32 = dpc_biquad_run_f32(&bq, 1.0f);
    });

    RUN_BENCH(results, count, "L2", "PI f32", "dpc_pi_run_f32", n_fast, {
        g_sink_f32 = dpc_pi_run_f32(&pi, (_i & 1u) ? 0.1f : -0.1f);
    });
    RUN_BENCH(results, count, "L2", "PI Q31", "dpc_pi_run_q31", n_fast, {
        g_sink_i32 = dpc_pi_run_q31(&qpi, (_i & 1u) ? 100000L : -100000L);
    });
    RUN_BENCH(results, count, "L2", "2DOF PID f32", "dpc_pid_run_f32", n_med, {
        g_sink_f32 = dpc_pid_run_f32(&pid, 1.0f, 0.9f);
    });
    RUN_BENCH(results, count, "L2", "2P2Z f32", "dpc_2p2z_run_f32", n_fast, {
        g_sink_f32 = dpc_2p2z_run_f32(&c2, 0.1f);
    });
    RUN_BENCH(results, count, "L2", "3P3Z f32", "dpc_3p3z_run_f32", n_fast, {
        g_sink_f32 = dpc_3p3z_run_f32(&c3, 0.1f);
    });
    RUN_BENCH(results, count, "L2", "PR f32", "dpc_pr_run_f32", n_fast, {
        g_sink_f32 = dpc_pr_run_f32(&pr, 0.1f);
    });
    RUN_BENCH(results, count, "L2", "Notch f32", "dpc_notch_run_f32", n_fast, {
        g_sink_f32 = dpc_notch_run_f32(&notch, 1.0f);
    });
    RUN_BENCH(results, count, "L2", "SVPWM f32", "dpc_svpwm_run_f32", n_fast, {
        dpc_abc_f32_t d;
        dpc_svpwm_run_f32(&ab, 0.02f, &d);
        g_sink_f32 = d.a;
    });
    RUN_BENCH(results, count, "L2", "SVPWM Q15", "dpc_svpwm_step_q15", n_fast, {
        dpc_svpwm_out_q15_t dq_out;
        (void)dpc_svpwm_step_q15(&ab_q, &dq_out);
        g_sink_i32 = dq_out.da;
    });
    RUN_BENCH(results, count, "L2", "SRF-PLL f32", "dpc_srf_pll_run_f32", n_med, {
        g_sink_f32 = dpc_srf_pll_run_f32(&srf, &ab);
    });
    RUN_BENCH(results, count, "L2", "SOGI-PLL f32", "dpc_sogi_pll_run_f32", n_med, {
        g_sink_f32 = dpc_sogi_pll_run_f32(&sogi, 220.0f);
    });
    RUN_BENCH(results, count, "L2", "SMO f32", "dpc_smo_run_f32", n_med, {
        dpc_smo_run_f32(&smo, &ab, &ab);
        g_sink_f32 = smo.theta;
    });

    RUN_BENCH(results, count, "L3", "Buck f32", "dpc_buck_fast_step_f32", n_l3, {
        dpc_buck_fast_step_f32(&buck, &buck_in, &buck_out);
        g_sink_f32 = buck_out.duty;
    });
    RUN_BENCH(results, count, "L3", "PMSM FOC f32", "dpc_mc_foc_fast_step_f32", n_l3, {
        dpc_mc_foc_fast_step_f32(&foc, &foc_in, &foc_out);
        g_sink_f32 = foc_out.control.duty.a;
    });
    RUN_BENCH(results, count, "L3", "Grid-Tie 3Ph", "dpc_grid_tie_fast_step_f32", n_l3, {
        dpc_grid_tie_fast_step_f32(&gt, &gt_in, &gt_out);
        g_sink_f32 = gt_out.duty.a;
    });
    RUN_BENCH(results, count, "L3", "Vienna PFC 3L", "dpc_vienna_pfc_fast_step_f32", n_l3, {
        dpc_vienna_pfc_fast_step_f32(&vpfc, &vpfc_in, &vpfc_out);
        g_sink_f32 = vpfc_out.duty_sw.a;
    });
    RUN_BENCH(results, count, "L3", "BLDC 6-Step", "dpc_mc_bldc_fast_step_f32", n_l3, {
        dpc_mc_bldc_fast_step_f32(&bldc, &bldc_in, &bldc_out);
        g_sink_f32 = bldc_out.duty;
    });

    if (json_mode)
    {
        printf("[\n");
        for (int i = 0; i < count; ++i)
        {
            printf("  {\"layer\": \"%s\", \"module\": \"%s\", \"entry\": \"%s\", \"iters\": %lu, "
                   "\"ns_per_step\": %.2f, \"cycles_per_step\": %.1f}%s\n",
                   results[i].layer, results[i].module, results[i].entry, (unsigned long)results[i].iters,
                   results[i].ns_per_step, results[i].cycles_per_step, (i + 1 < count) ? "," : "");
        }
        printf("]\n");
    }
    else
    {
        printf("%-4s | %-18s | %-28s | %10s | %10s\n", "Lyr", "Module", "Entry", "ns/step", "cyc/step");
        printf("-----+--------------------+------------------------------+------------+-----------\n");
        for (int i = 0; i < count; ++i)
        {
            printf("%-4s | %-18s | %-28s | %10.2f | %10.1f\n", results[i].layer, results[i].module, results[i].entry,
                   results[i].ns_per_step, results[i].cycles_per_step);
        }
    }
    return 0;
}
