/* SPDX-License-Identifier: Apache-2.0 */
/* Host-only averaged converters. All feedback uses the library fast-step routines. */
#include "L3/app/power/dcdc/dpc_boost_f32.h"
#include "L3/app/power/energy/dpc_bidir_dcdc_f32.h"
#include "L3/app/power/dcdc/dpc_llc_f32.h"
#include <math.h>
#include <stdio.h>

enum { BOOST, BIDIR, LLC };
typedef struct
{
    int kind, ticks;
    double ts, vin, ref, load, inductance, capacitor, dcr, sag, extra, turns, lm, tau;
    float kp, ki;
} setup_t;

typedef struct
{
    double i, v;
} state_t;

static state_t slope(state_t s, double q, double vin, double r, const setup_t *p)
{
    state_t k = {(vin - q*s.v - p->dcr*s.i) / p->inductance, (q*s.i - s.v/r) / p->capacitor};
    return k;
}

static state_t advance(state_t s, double h, state_t k)
{
    state_t t = {s.i + h*k.i, s.v + h*k.v};
    return t;
}

/* Subdivide each held duty interval. q is the synchronous rectifier on fraction. */
static state_t boost_step(state_t s, double q, double vin, double r, const setup_t *p)
{
    const double h = p->ts / 4.0;
    for (int j = 0; j < 4; ++j)
    {
        const state_t a = slope(s, q, vin, r, p);
        const state_t b = slope(advance(s, h*0.5, a), q, vin, r, p);
        const state_t c = slope(advance(s, h*0.5, b), q, vin, r, p);
        const state_t d = slope(advance(s, h, c), q, vin, r, p);
        s.i += h*(a.i + 2.0*b.i + 2.0*c.i + d.i)/6.0;
        s.v += h*(a.v + 2.0*b.v + 2.0*c.v + d.v)/6.0;
    }
    return s;
}

/* Half bridge fundamental harmonic model. The tank is quasi-static.
 * tau is an explicit output-envelope approximation, not a switching simulation. */
static int llc_step(state_t *s, double hz, double vin, double r, const setup_t *p)
{
    const double pi = 3.141592653589793, w = 2*pi*hz;
    const double rac = 8.0*p->turns*p->turns*r/(pi*pi);
    const double xm = w*p->lm;
    const double re = rac*xm*xm/(rac*rac + xm*xm);
    const double im = rac*rac*xm/(rac*rac + xm*xm);
    const double x = w*p->inductance - 1.0/(w*p->capacitor) + im;
    const double z = hypot(re + p->dcr, x);
    const double target = 0.5*vin/p->turns*hypot(re, im)/z;
    s->i = 2.0*vin/(pi*z); /* estimated peak fundamental tank current */
    s->v += (target - s->v)*(-expm1(-p->ts/p->tau));
    return x > 0.0;
}

static int simulate(const setup_t *p, int trace)
{
    const float dt = (float)p->ts;
    dpc_boost_f32_t boost = {0};
    dpc_bidir_dcdc_f32_t bd = {0};
    dpc_llc_f32_t llc = {0};
    state_t s = {0.0, p->kind == BIDIR ? p->load : p->ref};
    if (p->kind == BOOST)
    {
        const dpc_boost_cfg_f32_t cfg = {
            dt, 3000, 10, 40, 65, 30, .02f, .85f, 1u,
            {p->kp, p->ki, dt, 0, 20}, {.04f, 120, dt, -.5f, .5f}};
        if (dpc_boost_init_f32(&boost, &cfg) != DPC_OK) return 2;
        const double power = p->ref*p->ref/p->load;
        const double disc = p->vin*p->vin - 4.0*p->dcr*power;
        if (disc <= 0.0) return 3;
        s.i = 2.0*power/(p->vin + sqrt(disc));
        boost.outer.integ = (float)s.i;
        boost.inner.integ = (float)(s.i*p->dcr/p->ref);
    }
    else if (p->kind == BIDIR)
    {
        const dpc_bidir_dcdc_cfg_f32_t cfg = {
            dt, 300, 460, 36, 62, 30, 30, 45, 1200, 1200, 2000, .02f, .95f,
            {p->kp, p->ki, dt, -350, 350}, {2, 400, dt, -35, 35}, {2, 400, dt, -35, 35}};
        if (dpc_bidir_dcdc_init_f32(&bd, &cfg) != DPC_OK) return 2;
    }
    else
    {
        const dpc_llc_cfg_f32_t cfg = {
            {p->kp, p->ki, dt, 0, 60000}, {dt, 150000, 90000, 150000, 3.0e7f},
            {.08f, .14f, 5u, 5u}, 400, 340, 430, 20, 60, 25, 88000};
        if (dpc_llc_init_f32(&llc, &cfg) != DPC_OK) return 2;
        llc.burst.gate = 1u;
    }
    double peak = 0, current = 0, integral = 0, residual = 0;
    int bad[3] = {0}, stop = 0, limited = 0;
    unsigned faults = 0;
    for (int n = 0; n < 3*p->ticks; ++n)
    {
        const int phase = n/p->ticks, event = phase == 1;
        const double vin = p->vin * (event ? 1 - p->sag : 1);
        const double r = p->load/(event ? 1 + p->extra : 1);
        const double target = p->kind == BIDIR && event ? -p->ref : p->ref;
        double command, track = target;
        if (p->kind == BOOST)
        {
            const dpc_boost_in_f32_t in = {(float)vin, (float)s.v, (float)s.i, (float)target, 1u, 1u, 1u};
            dpc_boost_out_f32_t out;
            dpc_boost_fast_step_f32(&boost, &in, &out);
            if (!out.pwm_enable) { faults = out.faults; stop = n+1; break; }
            command = out.duty;
            limited += out.duty <= .02f || out.duty >= .85f;
            s = boost_step(s, 1.0-command, vin, r, p);
        }
        else if (p->kind == BIDIR)
        {
            const dpc_bidir_dcdc_in_f32_t in = {(float)vin, (float)s.v, (float)s.i, (float)target,
                                                400, 48, DPC_BIDIR_MODE_CURRENT, 1u, 1u, 1u};
            dpc_bidir_dcdc_out_f32_t out;
            dpc_bidir_dcdc_fast_step_f32(&bd, &in, &out);
            if (!out.pwm_enable) { faults = out.faults; stop = n+1; break; }
            command = out.duty_high;
            limited += out.duty_high <= .02f || out.duty_high >= .95f;
            track = out.i_ref_active;
            const double drive = command*vin - s.v - p->dcr*s.i;
            s.i += drive * (p->dcr ? -expm1(-p->ts*p->dcr/p->inductance)/p->dcr : p->ts/p->inductance);
        }
        else
        {
            const dpc_llc_in_f32_t in = {(float)vin, (float)s.v, (float)s.i, (float)target,
                                         (float)fmin(1.0, p->load/(2*r)), 1u, 1u, 1u};
            dpc_llc_out_f32_t out;
            dpc_llc_fast_step_f32(&llc, &in, &out);
            if (!out.pwm_enable) { faults = out.faults; stop = n+1; break; }
            command = out.frequency;
            if (event || phase == 2) limited += command <= 90000 || command >= 150000;
            if (!llc_step(&s, command, vin, r, p)) { stop = n+1; break; }
        }
        if (!isfinite(s.i) || !isfinite(s.v) || !isfinite(command)) return 4;
        const double output = p->kind == BIDIR ? s.i : s.v;
        const double error = 100.0*fabs(output - track)/p->ref;
        const double goal_error = 100.0*fabs(output - target)/p->ref;
        if (goal_error > 1.0) bad[phase] = n % p->ticks + 1;
        if (n % p->ticks >= 9*p->ticks/10) residual = fmax(residual, goal_error);
        if (phase)
        {
            peak = fmax(peak, error);
            integral += error/(2*p->ticks);
        }
        current = fmax(current, fabs(s.i));
        if (trace) printf("@%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n", n, phase, vin, target, track,
                          s.v, s.i, command);
        if (s.v <= 0 || (p->kind == BOOST && s.i <= 0.0)) { stop = n+1; break; }
    }
    printf("%d,%u,%d,%.17g,%.17g,%.17g,%.17g,%d,%d,%d\n", stop, faults, limited, peak, current, integral,
           residual, bad[0], bad[1], bad[2]);
    return 0;
}

int main(void)
{
    setup_t p;
    int count, trace;
    if (scanf("%d%d%d", &p.kind, &count, &trace) != 3 || p.kind < BOOST || p.kind > LLC ||
        count < 1 || count > 256) return 1;
    p.ts = p.kind == BOOST ? 2e-5 : 5e-5;
    p.ticks = p.kind == BOOST ? 2500 : 1000;
    for (int k = 0; k < count; ++k)
    {
        if (scanf("%lf%lf%lf%lf%lf%lf%lf%lf%lf%lf%lf%f%f", &p.vin, &p.ref, &p.load, &p.inductance,
                  &p.capacitor, &p.dcr, &p.sag, &p.extra, &p.turns, &p.lm, &p.tau, &p.kp, &p.ki) != 13 ||
            !(p.inductance > 0 && p.ref > 0 && p.load > 0 && p.capacitor > 0 && p.tau > 0)) return 1;
        const int result = simulate(&p, trace);
        if (result) return result;
    }
    return 0;
}
