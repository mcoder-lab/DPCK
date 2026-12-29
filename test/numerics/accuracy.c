/* SPDX-License-Identifier: Apache-2.0 */
/** @file accuracy.c
 *  @brief 主机数值回归：解析线段、网格边界、混合幅值滑窗及长时计量。每项输出一行 JSON。
 */
#include "dpc_test_fp.h"
#include "L0/core/dpc_finite.h"
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#if defined(DPC_PROBE_f64)
#if DPC_CFG_MOD_RMS
#include "L2/pe/measure/dpc_rms_f64.h"
#endif
#if DPC_CFG_MOD_HPF1
#include "L1/dsp/dpc_hpf1_f64.h"
#endif
#include "L1/dsp/dpc_mavg_f64.h"
#include "L1/math/dpc_interp1d_f64.h"
#include "L1/math/dpc_interp2d_f64.h"
#if DPC_CFG_MOD_STAT
#include "L1/math/dpc_stat_f64.h"
#endif
#if DPC_CFG_MOD_ENERGY
#include "L2/pe/measure/dpc_energy_f64.h"
#endif
#define API(name) name##_f64
#define INSTANCE(name) name##_f64_t
#define PRECISION "f64"
#define NEXT_REAL nextafter
#define EPSILON DBL_EPSILON
typedef dpc_f64_t real_t;
#else
#if DPC_CFG_MOD_RMS
#include "L2/pe/measure/dpc_rms_f32.h"
#endif
#if DPC_CFG_MOD_HPF1
#include "L1/dsp/dpc_hpf1_f32.h"
#endif
#include "L1/dsp/dpc_mavg_f32.h"
#include "L1/math/dpc_interp1d_f32.h"
#include "L1/math/dpc_interp2d_f32.h"
#if DPC_CFG_MOD_STAT
#include "L1/math/dpc_stat_f32.h"
#endif
#if DPC_CFG_MOD_ENERGY
#include "L2/pe/measure/dpc_energy_f32.h"
#endif
#define API(name) name##_f32
#define INSTANCE(name) name##_f32_t
#define PRECISION "f32"
#define NEXT_REAL nextafterf
#define EPSILON FLT_EPSILON
typedef dpc_f32_t real_t;
#endif

typedef struct
{
    unsigned count;
    unsigned failures;
    double peak;
} result_t;

static void observe(result_t *result, real_t actual, real_t expected, double tolerance)
{
    ++result->count;
    if (API(dpc_isfinite)(actual) == 0u)
    {
        ++result->failures;
        return;
    }
    const double error = fabs((double)actual - (double)expected);
    if (error > result->peak)
    {
        result->peak = error;
    }
    if (error > tolerance)
    {
        ++result->failures;
    }
}

static int report(const char *name, const result_t *result)
{
    printf("{\"precision\":\"%s\",\"case\":\"%s\",\"samples\":%u,\"failures\":%u,\"max_abs_error\":%.17g}\n",
           PRECISION, name, result->count, result->failures, result->peak);
    return (result->count == 0u) || (result->failures != 0u);
}

static int check_knot(void)
{
    const real_t xs[] = {-1, 0, 3};
    const real_t ys[] = {1048576, 0, -3};
    real_t inverse[2];
    INSTANCE(dpc_interp1d_irregular) table;
    if (API(dpc_interp1d_irregular_init)(&table, xs, ys, inverse, 3u) != DPC_OK)
    {
        return 1;
    }
    result_t result = {0};
    /* 二进制可精确表示的查询点，左段解析值为 -2^20 x。 */
    for (unsigned i = 1u; i <= 65536u; ++i)
    {
        const real_t x = -(real_t)i * EPSILON / 65536;
        observe(&result, API(dpc_interp1d_irregular_run)(&table, x), -1048576 * x, 0.0);
    }
    return report("irregular_knot", &result);
}

/* 用实际存储的间距构造解析直线，避免把十进制输入量化误差计入插值误差。 */
static int check_decimal_intervals(void)
{
    result_t accuracy = {0};
    result_t monotonicity = {0};
    uint32_t seed = 123u;
    for (unsigned i = 0u; i < 128u; ++i)
    {
        const real_t width = (real_t)(5u * i + 1u) / 100;
        const real_t xs[] = {0, width, 3 * width};
        const double tolerance = 2.0 * (double)EPSILON * (double)width;
        for (int sign = -1; sign <= 1; sign += 2)
        {
            const real_t direction = (real_t)sign;
            const real_t ys[] = {-direction * width, direction * width, 0};
            real_t inverse[2];
            INSTANCE(dpc_interp1d_irregular) table;
            if (API(dpc_interp1d_irregular_init)(&table, xs, ys, inverse, 3u) != DPC_OK)
            {
                return 1;
            }
            for (unsigned j = 0u; j < 4096u; ++j)
            {
                seed = UINT32_C(1664525) * seed + UINT32_C(1013904223);
                const real_t x = width * ((real_t)(seed >> 8u) / 16777216);
                const real_t actual = API(dpc_interp1d_irregular_run)(&table, x);
                observe(&accuracy, actual, direction * (2 * x - width), tolerance);
            }
            /* 在切换点左右各扫描八个相邻浮点数，记录逆向步长及违反次数。 */
            real_t x = width / 2;
            for (unsigned j = 0u; j < 8u; ++j)
            {
                x = NEXT_REAL(x, 0);
            }
            real_t previous = API(dpc_interp1d_irregular_run)(&table, x);
            observe(&accuracy, previous, direction * (2 * x - width), tolerance);
            for (unsigned j = 0u; j < 16u; ++j)
            {
                x = NEXT_REAL(x, width);
                const real_t actual = API(dpc_interp1d_irregular_run)(&table, x);
                observe(&accuracy, actual, direction * (2 * x - width), tolerance);
                const real_t reversal = direction * (previous - actual);
                observe(&monotonicity, (reversal > 0) ? reversal : 0, 0, 0.0);
                previous = actual;
            }
        }
    }
    const int failed = report("decimal_intervals", &accuracy);
    return failed | report("midpoint_reversals", &monotonicity);
}

/* 每段采样点及参考值均为整数除以 1024，可精确表示。 */
static int check_segments(void)
{
    real_t xs[257] = {-512};
    real_t ys[257] = {0};
    real_t inverse[256];
    INSTANCE(dpc_interp1d_irregular) table;
    for (unsigned j = 1u; j <= 256u; ++j)
    {
        xs[j] = xs[j - 1u] + (real_t)(1u + (j % 7u));
        ys[j] = (real_t)((int)(j % 13u) - 6);
    }
    if (API(dpc_interp1d_irregular_init)(&table, xs, ys, inverse, 257u) != DPC_OK)
    {
        return 1;
    }
    result_t accuracy = {0};
    result_t parity = {0};
    uint32_t segment = UINT32_MAX;
    for (unsigned k = 0u; k < 256u; ++k)
    {
        const unsigned j = (k * 73u) % 256u;
        for (unsigned i = 0u; i < 1024u; ++i)
        {
            const real_t x = xs[j] + (xs[j + 1u] - xs[j]) * (real_t)i / 1024;
            const real_t expected = (ys[j] * (real_t)(1024u - i) + ys[j + 1u] * (real_t)i) / 1024;
            const real_t plain = API(dpc_interp1d_irregular_run)(&table, x);
            const real_t cached = API(dpc_interp1d_irregular_cached)(&table, x, &segment);
            observe(&accuracy, cached, expected, 8.0 * (double)EPSILON);
            observe(&parity, cached, plain, 0.0);
        }
    }
    const int failed = report("irregular_segments", &accuracy);
    return failed | report("cached_parity", &parity);
}

/* 奇数段表，段宽交替为 2、4。用解析直线检查节点及其两侧最近的浮点数。 */
static int check_knot_walk(void)
{
    const real_t origins[] = {(real_t)0.5, -1048576, 1048576};
    real_t xs[256];
    real_t ys[256];
    real_t inverse[255];
    INSTANCE(dpc_interp1d_irregular) table;
    result_t result = {0};
    for (unsigned k = 0u; k < 3u; ++k)
    {
        const real_t origin = origins[k];
        for (int sign = -1; sign <= 1; sign += 2)
        {
            const real_t slope = (real_t)sign;
            /* 第 128 个下标对应直线零点。 */
            for (unsigned j = 0u; j < 256u; ++j)
            {
                const real_t offset = (real_t)(6u * (j / 2u) + 2u * (j % 2u)) - 384;
                xs[j] = origin + offset;
                ys[j] = slope * offset;
            }
            if (API(dpc_interp1d_irregular_init)(&table, xs, ys, inverse, 256u) != DPC_OK)
            {
                return 1;
            }
            uint32_t segment = UINT32_MAX;
            for (unsigned direction = 0u; direction < 2u; ++direction)
            {
                for (unsigned i = 1u; i < 255u; ++i)
                {
                    const unsigned j = (direction == 0u) ? i : 255u - i;
                    const real_t points[] = {NEXT_REAL(xs[j], xs[j - 1u]), xs[j], NEXT_REAL(xs[j], xs[j + 1u])};
                    for (unsigned p = 0u; p < 3u; ++p)
                    {
                        const real_t x = points[(direction == 0u) ? p : 2u - p];
                        const real_t expected = slope * (x - origin);
                        const real_t cached = API(dpc_interp1d_irregular_cached)(&table, x, &segment);
                        observe(&result, cached, expected, 0.0);
                        observe(&result, API(dpc_interp1d_irregular_run)(&table, x), expected, 0.0);
                        if (segment != ((x < xs[j]) ? j - 1u : j))
                        {
                            return 1;
                        }
                    }
                }
            }
        }
    }
    return report("knot_walk", &result);
}

static int check_grid(void)
{
    static real_t values[64u * 64u];
    result_t result = {0};
    for (uint16_t ny = 2u; ny <= 64u; ++ny)
    {
        for (uint16_t nx = 2u; nx <= 64u; ++nx)
        {
            for (unsigned i = 0u; i < (unsigned)nx * ny; ++i)
            {
                values[i] = ((i & 1u) != 0u) ? (real_t)(i + 1u) * EPSILON : (real_t)1000000;
            }
            INSTANCE(dpc_interp2d) table;
            if (API(dpc_interp2d_init)(&table, values, nx, ny, 0, 1, 0, 1) != DPC_OK)
            {
                return 1;
            }
            for (unsigned y = 0u; y <= ny; ++y)
            {
                for (unsigned x = 0u; x <= nx; ++x)
                {
                    const unsigned row = (y < ny) ? y : (unsigned)ny - 1u;
                    const unsigned col = (x < nx) ? x : (unsigned)nx - 1u;
                    const real_t actual = API(dpc_interp2d_run)(&table, (real_t)x, (real_t)y);
                    observe(&result, actual, values[row * nx + col], 0.0);
                }
            }
        }
    }
    return report("grid_nodes_and_clamps", &result);
}

static int check_window(void)
{
    result_t result = {0};
    for (uint16_t n = 1u; n <= DPC_MAVG_MAX_TAPS; ++n)
    {
        INSTANCE(dpc_mavg) filter;
        if (API(dpc_mavg_init)(&filter, n) != DPC_OK)
        {
            return 1;
        }
        /* Q20 整数窗口和可由 binary64 精确表示，覆盖正负脉冲移出和启动阶段。 */
        int64_t history[DPC_MAVG_MAX_TAPS] = {0};
        int64_t sum = 0;
        for (unsigned i = 0u; i < 16384u; ++i)
        {
            int64_t sample = (int64_t)((i * 7919u) % 1048576u) - 524288;
            if (i % 199u == 0u)
            {
                sample = ((i & 1u) != 0u) ? INT64_C(1048576000000) : -INT64_C(1048576000000);
            }
            sum += sample - history[i % n];
            history[i % n] = sample;
            const unsigned filled = (i < n) ? i + 1u : n;
            const real_t expected = (real_t)((double)sum / (1048576.0 * (double)filled));
            real_t actual = 0;
            if (API(dpc_mavg_run)(&filter, (real_t)sample / 1048576, &actual) != DPC_OK)
            {
                return 1;
            }
            observe(&result, actual, expected, (double)EPSILON * fabs((double)expected));
        }
    }
    return report("moving_average", &result);
}

#if DPC_CFG_MOD_STAT
static int check_ripple(void)
{
    result_t result = {0};
    INSTANCE(dpc_stat_compensated) state;
    if (API(dpc_stat_compensated_init)(&state) != DPC_OK)
    {
        return 1;
    }
    /* 800000 附近的一个 ULP。每四点一个高值，总体方差为 3/16 × step²。 */
    const real_t step = 524288 * EPSILON;
    const real_t expected = 3 * step * step / 16;
    for (unsigned i = 0u; i < 1000000u; ++i)
    {
        const real_t sample = (i % 4u == 0u) ? (800000 + step) : 800000;
        if (API(dpc_stat_compensated_update)(&state, sample) != DPC_OK)
        {
            return 1;
        }
        if (i % 4u == 3u)
        {
            real_t variance = 0;
            if (API(dpc_stat_variance)(&state.stats, &variance) != DPC_OK)
            {
                return 1;
            }
            observe(&result, variance, expected, 4.0 * (double)EPSILON * (double)expected);
        }
    }
    return report("dc_ripple", &result);
}
#endif

#if DPC_CFG_MOD_ENERGY
/* 输出原始主值与补偿，由主机端有理数参考独立拆分误差。 */
typedef dpc_status_t (*energy_update_t)(INSTANCE(dpc_energy_split) *, real_t);

static int measure_energy_budget(const char *name, energy_update_t update)
{
    INSTANCE(dpc_energy_split) meter;
    const real_t ts = (real_t)1 / 1000;
    if (API(dpc_energy_split_init)(&meter, ts) != DPC_OK)
    {
        return 1;
    }
    const unsigned rounds = 1000000u;
    for (unsigned i = 0u; i < rounds; ++i)
    {
        if ((update(&meter, 1000) != DPC_OK) ||
            (update(&meter, -999) != DPC_OK))
        {
            return 1;
        }
    }
    if ((meter.forward.saturated != 0u) || (meter.reverse.saturated != 0u))
    {
        return 1;
    }
    printf("{\"precision\":\"%s\",\"case\":\"%s\",\"rounds\":%u,\"ts\":%.17g,"
           "\"forward\":%.17g,\"forward_comp\":%.17g,\"reverse\":%.17g,\"reverse_comp\":%.17g,"
           "\"net\":%.17g}\n",
           PRECISION, name, rounds, (double)ts, (double)meter.forward.joule, (double)meter.forward.compensation,
           (double)meter.reverse.joule, (double)meter.reverse.compensation, (double)API(dpc_energy_split_net)(&meter));
    return 0;
}

static int check_split(void)
{
    result_t result = {0};
    for (int sign = -1; sign <= 1; sign += 2)
    {
        INSTANCE(dpc_energy_split) meter;
        if (API(dpc_energy_split_init)(&meter, (real_t)1 / 16) != DPC_OK)
        {
            return 1;
        }
        const real_t residual = (real_t)sign * 2048 * EPSILON;
        for (unsigned i = 1u; i <= 1000000u; ++i)
        {
            if ((API(dpc_energy_split_run)(&meter, 4096) != DPC_OK) ||
                (API(dpc_energy_split_run)(&meter, -4096) != DPC_OK) ||
                (API(dpc_energy_split_run)(&meter, residual) != DPC_OK) ||
                (meter.forward.saturated != 0u) || (meter.reverse.saturated != 0u))
            {
                return 1;
            }
            /* 每侧整拍电能为 256 J，微量累积用整数轮数乘二的幂独立计算。 */
            const real_t base = (real_t)i * 256;
            const real_t net = (real_t)i * residual / 16;
            observe(&result, meter.forward.joule, (sign > 0) ? base + net : base, 0.0);
            observe(&result, meter.reverse.joule, (sign < 0) ? base - net : base, 0.0);
            observe(&result, API(dpc_energy_split_net)(&meter), net, 0.0);
        }
    }
    return report("energy_split", &result);
}

static int check_reversal(void)
{
    result_t result = {0};
    for (int sign = -1; sign <= 1; sign += 2)
    {
        INSTANCE(dpc_energy) meter;
        const real_t pulse = (real_t)sign * 524288;
        const real_t residual = (real_t)sign * 65536 * EPSILON;
        if (API(dpc_energy_init)(&meter, (real_t)1 / 16) != DPC_OK)
        {
            return 1;
        }
        /* 正负脉冲精确抵消，净能量为可精确表示的二进制分数。 */
        for (unsigned i = 1u; i <= 1000000u; ++i)
        {
            if ((API(dpc_energy_run)(&meter, pulse) != DPC_OK) ||
                (API(dpc_energy_run)(&meter, residual) != DPC_OK) ||
                (API(dpc_energy_run)(&meter, -pulse) != DPC_OK) || (meter.saturated != 0u))
            {
                return 1;
            }
            observe(&result, meter.joule, (real_t)i * residual / 16, 0.0);
        }
    }
    return report("energy_reversal", &result);
}
#endif

#if DPC_CFG_MOD_RMS
static int check_ac_block(void)
{
    result_t result = {0};
    real_t samples[DPC_RMS_MAX_WINDOW];
    const real_t step = 524288 * EPSILON;
    uint32_t seed = 17u;
    for (uint16_t n = 1u; n <= DPC_RMS_MAX_WINDOW; ++n)
    {
        for (unsigned k = 0u; k < 1024u; ++k)
        {
            const real_t bias = (k % 2u == 0u) ? (real_t)800000 : (real_t)-800000;
            uint32_t sum = 0u;
            uint32_t squares = 0u;
            for (unsigned i = 0u; i < n; ++i)
            {
                seed = UINT32_C(1664525) * seed + UINT32_C(1013904223);
                const uint32_t offset = seed >> ((k % 4u < 2u) ? 31u : 27u);
                samples[i] = bias + (real_t)offset * step;
                sum += offset;
                squares += offset * offset;
            }
            /* 以偏移格数计算整数方差分子，消除直流分量和浮点抵消。 */
            const uint32_t numerator = (uint32_t)n * squares - sum * sum;
            const real_t expected = (real_t)(sqrt((double)numerator) * (double)step / (double)n);
            real_t actual = 0;
            if (API(dpc_rms_ac_block)(samples, n, &actual) != DPC_OK)
            {
                return 1;
            }
            observe(&result, actual, expected, 4.0 * (double)EPSILON * (double)expected);
        }
    }
    return report("ac_block", &result);
}

static int check_crest(void)
{
    result_t result = {0};
    for (uint16_t n = 1u; n <= DPC_RMS_MAX_WINDOW; ++n)
    {
        INSTANCE(dpc_rms_window) meter;
        if (API(dpc_rms_window_init)(&meter, n) != DPC_OK)
        {
            return 1;
        }
        for (unsigned i = 0u; i < 4096u + (unsigned)n - 1u; ++i)
        {
            const real_t magnitude = (real_t)(1u + ((i * 73u) % 255u));
            const real_t x = (i % 2u == 0u) ? magnitude : -magnitude;
            if (API(dpc_rms_window_push)(&meter, x) != DPC_OK)
            {
                return 1;
            }
            if (i + 1u < n)
            {
                continue;
            }
            /* 根据样本序号重新构造窗口，不读取被测环。整数平方和小于 2^22。 */
            unsigned sum = 0u;
            unsigned peak = 0u;
            for (unsigned j = 0u; j < n; ++j)
            {
                const unsigned v = 1u + (((i - j) * 73u) % 255u);
                sum += v * v;
                peak = (v > peak) ? v : peak;
            }
            const real_t reference = (real_t)((double)peak / sqrt((double)sum / (double)n));
            real_t actual = 0;
            if (API(dpc_rms_window_crest)(&meter, &actual) != DPC_OK)
            {
                return 1;
            }
            observe(&result, actual, reference, 3.0 * (double)EPSILON * (double)reference);
        }
    }
    return report("window_crest", &result);
}

static int check_rms_recovery(void)
{
    result_t result = {0};
    const real_t small = (real_t)1 / 1024;
    for (uint16_t n = 1u; n <= DPC_RMS_MAX_WINDOW; ++n)
    {
        INSTANCE(dpc_rms_window) meter;
        if (API(dpc_rms_window_init)(&meter, n) != DPC_OK)
        {
            return 1;
        }
        /* 不重置环。脉冲移出后，窗口内仅余等幅小信号，解析 RMS 为其幅值。 */
        for (unsigned i = 0u; i < 2048u; ++i)
        {
            const real_t pulse = (i % 2u == 0u) ? (real_t)1000000 : (real_t)-1000000;
            if (API(dpc_rms_window_push)(&meter, pulse) != DPC_OK)
            {
                return 1;
            }
            for (uint16_t j = 0u; j < n; ++j)
            {
                if (API(dpc_rms_window_push)(&meter, (j % 2u == 0u) ? small : -small) != DPC_OK)
                {
                    return 1;
                }
            }
            real_t actual = 0;
            if (API(dpc_rms_window_read)(&meter, &actual) != DPC_OK)
            {
                return 1;
            }
            observe(&result, actual, small, 2.0 * (double)EPSILON * (double)small);
        }
    }
    return report("rms_recovery", &result);
}
#endif

#if DPC_CFG_MOD_HPF1
/* 两种配置都取 alpha = 1/2，偏置处的相邻浮点数相差 1。 */
static int check_hpf_bias(void)
{
    result_t decay = {0};
    result_t ripple = {0};
    const real_t base = 1 / EPSILON;
    for (unsigned m = 0u; m < 2u; ++m)
    {
        INSTANCE(dpc_hpf1) hp;
        const uint16_t method = (uint16_t)((m == 0u) ? DPC_HPF1_BE : DPC_HPF1_TUSTIN);
        const real_t ts = (m == 0u) ? (real_t)1 : (real_t)2;
        if (API(dpc_hpf1_init)(&hp, ts, 1, method) != DPC_OK)
        {
            return 1;
        }
        for (int sign = -1; sign <= 1; sign += 2)
        {
            const real_t polarity = (real_t)sign;
            for (unsigned i = 0u; i < 1024u; ++i)
            {
                const real_t dc = polarity * (base + (real_t)(2u * i + 1u));
                for (int step = -1; step <= 1; step += 2)
                {
                    API(dpc_hpf1_reset)(&hp, dc - (real_t)step);
                    for (int n = 1; n <= 64; ++n)
                    {
                        const real_t expected = (real_t)ldexp((double)step, -n);
                        observe(&decay, API(dpc_hpf1_run)(&hp, dc), expected, 0.0);
                    }
                }
            }
            /* 一单位方波的周期稳态为 ±1/3，预热 64 拍后初值残差低于双精度舍入。 */
            API(dpc_hpf1_reset)(&hp, polarity * base);
            for (unsigned n = 0u; n < 64u + 131072u; ++n)
            {
                const real_t input = polarity * (base + (real_t)(n % 2u));
                const real_t actual = API(dpc_hpf1_run)(&hp, input);
                if (n >= 64u)
                {
                    const real_t expected = ((n % 2u == 0u) ? -polarity : polarity) / 3;
                    observe(&ripple, actual, expected, (double)EPSILON);
                }
            }
        }
    }
    const int failed = report("hpf_decay", &decay);
    return failed | report("hpf_ripple", &ripple);
}
#endif

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    int failed = check_knot();
    failed |= check_decimal_intervals();
    failed |= check_segments();
    failed |= check_knot_walk();
    failed |= check_grid();
    failed |= check_window();
#if DPC_CFG_MOD_HPF1
    failed |= check_hpf_bias();
#endif
#if DPC_CFG_MOD_RMS
    failed |= check_rms_recovery();
    failed |= check_crest();
    failed |= check_ac_block();
#endif
#if DPC_CFG_MOD_STAT
    failed |= check_ripple();
#endif
#if DPC_CFG_MOD_ENERGY
    failed |= check_reversal();
    failed |= check_split();
    failed |= measure_energy_budget("energy_budget", API(dpc_energy_split_run));
    failed |= measure_energy_budget("energy_precise", API(dpc_energy_split_precise));
#endif
    return failed;
}
