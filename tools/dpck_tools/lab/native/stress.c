/* SPDX-License-Identifier: Apache-2.0 */
/* Host-only transient probe. The PWM queue holds absolute, binary32 duty.
 * The current and voltage states are continuous across both event edges. */
#include "L2/ctrl/controller/dpc_2p2z_f32.h"
#include "L2/ctrl/controller/dpc_3p3z_f32.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>

typedef struct
{
    double f00, f01, f10, f11;
    double old_i, old_v, new_i, new_v;
} plant_t;

static int read_plant(plant_t *p)
{
    return scanf("%lf%lf%lf%lf%lf%lf%lf%lf", &p->f00, &p->f01, &p->f10, &p->f11,
                 &p->old_i, &p->old_v, &p->new_i, &p->new_v) == 8;
}

static double sample_adc(double v, double full, double codes, double noise, uint32_t *state, int *clips)
{
    if (codes == 0) return v;
    /* Fixed-width arithmetic gives every corner the same reproducible noise. */
    *state = UINT32_C(1664525) * *state + UINT32_C(1013904223);
    const double u = ((double)*state + 0.5) / 2147483648.0 - 1.0;
    const double raw = v * codes / full + noise * u;
    if (raw < 0.0 || raw > codes) ++*clips;
    return floor(fmin(codes, fmax(0.0, raw)) + 0.5) * full / codes;
}

/* Return time to enter and stay in band, requiring the last fifth in band. */
static double recovery(int last_bad, int length, double dt)
{
    if (last_bad == 0) return 0.0;
    return last_bad > length - length / 5 ? -1.0 : (last_bad + 1) * dt;
}

int buck_stress(void)
{
    int order, ticks, count, trace;
    unsigned long seed;
    double dt, ref, amps, bias, full, noise, band;
    if (scanf("%d%d%d%d%lu%lf%lf%lf%lf%lf%lf%lf", &order, &ticks, &count, &trace, &seed, &dt, &ref,
              &amps, &bias, &full, &noise, &band) != 12 || (order != 2 && order != 3) ||
        ticks < 10 || ticks > 25000 || count < 1 || count > 256 || !(dt > 0.0 && ref > 0.0 && full > ref &&
        bias > 0.0 && bias < 0.95 && band > 0.0 && noise >= 0.0)) return 10;

    dpc_2p2z_cfg_f32_t c2 = {0};
    dpc_3p3z_cfg_f32_t c3 = {0};
    c2.out_min = c3.out_min = -(float)bias;
    c2.out_max = c3.out_max = 0.95f - (float)bias;
    float *b = order == 2 ? c2.b : c3.b;
    float *a = order == 2 ? c2.a : c3.a;
    for (int j = 0; j <= order; ++j) if (scanf("%f", &b[j]) != 1) return 11;
    for (int j = 0; j < order; ++j) if (scanf("%f", &a[j]) != 1) return 11;
    for (int row = 0; row < count; ++row)
    {
        plant_t model[2];
        int lag, bits;
        double fraction;
        if (scanf("%d%lf%d", &lag, &fraction, &bits) != 3 || lag < 0 || lag > 4 ||
            !(fraction >= 0 && fraction < 1) || bits < 0 || bits > 20 ||
            !read_plant(&model[0]) || !read_plant(&model[1])) return 12;
        dpc_2p2z_f32_t t2;
        dpc_3p3z_f32_t t3;
        dpc_status_t status = order == 2 ? dpc_2p2z_init_f32(&t2, &c2) : dpc_3p3z_init_f32(&t3, &c3);
        if (status != DPC_OK) return 13;
        const double codes = (double)((UINT32_C(1) << bits) - 1u);
        uint32_t rng = (uint32_t)seed;
        double i = amps, v = ref, low = ref, high = ref, peak_i = amps;
        double sq = 0, tail_lo = HUGE_VAL, tail_hi = -HUGE_VAL;
        int outside[3] = {0}, stop = 0, clipped = 0, saturated = 0;
        float pending[6];
        for (int k = 0; k < 6; ++k) pending[k] = (float)bias;
        for (int n = 0; n < 3 * ticks; ++n)
        {
            const int phase = n / ticks;
            const plant_t *p = &model[phase == 1];
            const double measured = sample_adc(v, full, codes, noise, &rng, &saturated);
            const float error = (float)(ref - measured);
            const float du = order == 2 ? dpc_2p2z_run_f32(&t2, error) : dpc_3p3z_run_f32(&t3, error);
            if (du <= c2.out_min || du >= c2.out_max) ++clipped;
            const float command = (float)bias + du;
            pending[n % 6] = command;
            const double old = pending[(n + 5 - lag) % 6];
            const double next = pending[(n + 6 - lag) % 6];
            const double i1 = p->f00 * i + p->f01 * v + p->old_i * old + p->new_i * next;
            const double v1 = p->f10 * i + p->f11 * v + p->old_v * old + p->new_v * next;
            if (!isfinite(i1) || !isfinite(v1) || !isfinite(command)) return 14;
            sq += (measured - v) * (measured - v);
            if (trace)
            {
                printf("@%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n", n, phase, v, measured, v1, i1,
                       (double)command, fraction * old + (1.0 - fraction) * next);
            }
            i = i1;
            v = v1;
            if (fabs(v - ref) > band) outside[phase] = n % ticks + 1;
            if (n == ticks)
            {
                low = high = v;
            }
            else if (n > ticks)
            {
                low = fmin(low, v);
                high = fmax(high, v);
            }
            peak_i = fmax(peak_i, fabs(i));
            if (n >= 3 * ticks - ticks / 5)
            {
                tail_lo = fmin(tail_lo, v);
                tail_hi = fmax(tail_hi, v);
            }
            if (v <= 0.0 || v >= 2.0 * ref)
            {
                if (n < ticks) low = high = v;
                stop = n + 1;
                break;
            }
        }
        printf("%d,%d,%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n",
               row, stop, clipped, saturated, low, high, peak_i,
               stop ? -1.0 : recovery(outside[0], ticks, dt),
               stop ? -1.0 : recovery(outside[1], ticks, dt),
               stop ? -1.0 : recovery(outside[2], ticks, dt),
               1000.0 * sqrt(sq / (stop ? stop : 3 * ticks)), stop ? -1.0 : 1000.0 * (tail_hi - tail_lo));
    }
    return 0;
}
