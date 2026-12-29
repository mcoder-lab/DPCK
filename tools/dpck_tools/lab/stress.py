# SPDX-License-Identifier: Apache-2.0
"""Line and load transients, quantized feedback and delayed PWM in the Buck lab."""

from dataclasses import asdict, dataclass
from itertools import product
import math

import numpy as np

from .buck import zoh
from .runner import _run


@dataclass(frozen=True)
class Stress:
    load_pct: float = 25
    sag_pct: float = 10
    pwm_delay: float = 1.5
    adc_bits: int = 12
    adc_range: float = 0
    noise_lsb: float = .75
    seed: int = 2027
    l_pct: float = 20
    c_pct: float = 20
    dcr_pct: float = 15
    event_ms: float = 10
    limit_pct: float = 15
    band_pct: float = 1
    recovery_ms: float = 6

    def __post_init__(self):
        if not all(math.isfinite(x) and x >= 0 for x in asdict(self).values()):
            raise ValueError("Stress settings must be finite and nonnegative")
        if not (self.load_pct <= 300 and self.sag_pct < 100 and self.pwm_delay <= 4):
            raise ValueError("Require load increase ≤ 300%, sag < 100% and delay ≤ 4 samples")
        if not (type(self.adc_bits) is int and (self.adc_bits == 0 or 8 <= self.adc_bits <= 20)
                and type(self.seed) is int and self.seed < 2**32 and self.noise_lsb <= 64
                and self.adc_range <= 1e7):
            raise ValueError("ADC requires 0 or 8–20 bits, noise ≤ 64 LSB and a uint32 seed")
        if self.adc_bits == 0 and self.noise_lsb:
            raise ValueError("Ideal sampling requires noise_lsb=0")
        if max(self.l_pct, self.c_pct, self.dcr_pct) >= 100:
            raise ValueError("Component tolerances must be below 100%")
        if not (1 <= self.event_ms <= 50 and 0 < self.recovery_ms <= .8 * self.event_ms
                and 0 < self.band_pct <= self.limit_pct < 100):
            raise ValueError("Require 1–50 ms windows, recovery ≤ 80% of window and 0 < band ≤ limit < 100%")


@dataclass(frozen=True)
class Case:
    scenario: str
    l_uh: float
    c_uf: float
    dcr: float
    delay: float
    bits: int
    sag_v: float
    load_ohm: float


def _levels(value, pct):
    return sorted({value * (1 + sign * pct / 100) for sign in (-1, 0, 1)})


def cases(p, s):
    if s.adc_range and s.adc_range <= p.vout:
        raise ValueError("ADC full scale must exceed Vout")
    sag = p.vin * (1 - s.sag_pct / 100)
    load = p.load / (1 + s.load_pct / 100)
    nominal = (p.l_uh, p.c_uf, p.dcr)
    yield Case("load", *nominal, 0, 0, p.vin, load)
    yield Case("line", *nominal, 0, 0, sag, p.load)
    yield Case("adc", *nominal, 0, s.adc_bits, p.vin, p.load)
    yield Case("pwm", *nominal, s.pwm_delay, 0, p.vin, load)
    delays = sorted({*range(math.ceil(s.pwm_delay)), s.pwm_delay})
    for l, c, r, d in product(_levels(p.l_uh, s.l_pct), _levels(p.c_uf, s.c_pct),
                              _levels(p.dcr, s.dcr_pct), delays):
        yield Case("combined", l, c, r, d, s.adc_bits, sag, load)


def sensor(p, case, active, esr):
    r = case.load_ohm if active else p.load
    return np.array([esr, 1.]) * (r / (r + esr))


def matrices(p, case, active, esr=0., period=1.):
    """x[k+1] = F x[k] + Gold u[k-m-1] + Gnew u[k-m], delay m+fraction."""
    di = 1e6 / (p.fs * case.l_uh)
    dv = 1e6 / (p.fs * case.c_uf)
    r = case.load_ohm if active else p.load
    vin = case.sag_v if active else p.vin
    # State voltage is the ideal capacitor voltage. The output also sees ESR.
    ci, cv = sensor(p, case, active, esr)
    a = np.array([[-(case.dcr + ci)*di, -cv*di], [cv*dv, -cv*dv/r]]) * period
    b = np.array([vin * di * period, 0.])
    frac = case.delay % 1
    if not frac:
        f, g = zoh(a, b)
        return f, np.zeros(2), g
    f0, g0 = zoh(a * frac, b * frac)
    f1, g1 = zoh(a * (1 - frac), b * (1 - frac))
    return f1 @ f0, f1 @ g0, g1


def _radius(phase, lag, cfg, sense=(0., 1.)):
    """Include the duty FIFO in the linearization, before saturation or rounding."""
    f, old, new = phase
    n = len(cfg["a"])
    size = 2 + n + lag + 1
    m = np.zeros((size, size))
    m[:2, :2] = f
    state = np.eye(size)
    error = -sense[0]*state[0] - sense[1]*state[1]
    command = state[2] + cfg["b"][0] * error
    for j in range(n):
        m[2+j] = cfg["b"][1+j] * error - cfg["a"][j] * command
        if j+1 < n:
            m[2+j, 3+j] += 1
    m[2+n] = command
    m[3+n:] = state[2+n:-1]
    m[:2] += np.outer(old, state[-1]) + np.outer(new, command if lag == 0 else state[-2])
    rho = float(max(abs(np.linalg.eigvals(m))))
    if not math.isfinite(rho):
        raise ValueError("Non-finite PWM poles")
    return rho


class Experiment:
    def __init__(self, p, settings, robust=None):
        self.p, self.s = p, settings
        self.ticks = round(p.fs * settings.event_ms / 1000)
        self.full = settings.adc_range or p.vout * 1.5
        self.robust = robust
        self.esr = robust.esr_mohm * .001 if robust else 0.
        self.jitter = robust.jitter_pct * .01 if robust else 0.
        self.dead = robust.dead_ns * 1e-9 * p.fs if robust else 0.
        if self.dead > .1:
            raise ValueError("Dead time must not exceed 10% of a period")
        self.plan = []
        for case in cases(p, settings):
            phases = []
            values = [int(case.delay), case.delay % 1, case.bits]
            for active in (False, True):
                values.extend(sensor(p, case, active, self.esr))
                for shift in ((0, -1, 1) if self.jitter else (0,)):
                    f, old, new = matrices(p, case, active, self.esr, 1 + self.jitter*shift)
                    if not shift:
                        phases.append((f, old, new))
                    values.extend((*f.flat, *old, *new))
            if not np.all(np.isfinite(values)):
                raise ValueError("Invalid transient matrices")
            self.plan.append((case, phases, " ".join(map(str, values))))

    def _invoke(self, exe, cfg, plan, capture):
        p, s = self.p, self.s
        setup = [len(cfg["a"]), self.ticks, len(plan), int(capture), s.seed, 1000/p.fs, p.vout,
                 p.vout / p.load, p.vout * (1 + p.dcr / p.load) / p.vin,
                 self.full, s.noise_lsb, p.vout * s.band_pct / 100,
                 self.robust.pwm_bits if self.robust else 0, self.dead, self.jitter]
        lines = [" ".join(map(str, setup)), " ".join(map(str, [*cfg["b"], *cfg["a"]]))]
        lines.extend(row[2] for row in plan)
        return _run([exe, "--stress"], "\n".join(lines) + "\n").splitlines()

    def measure(self, exe, item):
        cfg = item["controller"]
        lines = self._invoke(exe, cfg, self.plan, False)
        rows = []
        for k, ((case, phases, _), line) in enumerate(zip(self.plan, lines, strict=True)):
            rho = max(_radius(m, int(case.delay), cfg, sensor(self.p, case, j, self.esr))
                      for j, m in enumerate(phases))
            row = self._metrics(k, line, rho)
            rows.append(dict(design=item["id"], case=k, **asdict(case), **row))
        return rows

    def _metrics(self, k, line, rho):
        index, stop, clip, sat, *rest = line.split(",")
        stop, clip, sat = map(int, (stop, clip, sat))
        lo, hi, amps, pre, attack, release, rms, ripple = map(float, rest)
        times = (pre, attack, release)
        if (int(index) != k or not all(math.isfinite(x) for x in (lo, hi, amps, *times, rms, ripple))
                or not all(0 <= n <= 3*self.ticks for n in (clip, sat, stop))
                or lo > hi or rms < 0 or amps < 0 or (not stop and ripple < 0)
                or (stop and (times != (-1., -1., -1.) or ripple != -1))
                or any(t != -1 and not 0 <= t <= self.s.event_ms + 1000/self.p.fs for t in times)):
            raise ValueError("Invalid stress measurement")
        peak = 100 * max(hi-self.p.vout, self.p.vout-lo) / self.p.vout
        failures = []
        if rho >= 1 - 1e-8:
            failures.append("poles")
        if stop:
            failures.append("cutoff")
        if sat:
            failures.append("adc")
        if clip:
            failures.append("duty")
        if peak > self.s.limit_pct:
            failures.append("peak")
        if pre < 0:
            failures.append("initial")
        if min(attack, release) < 0 or max(attack, release) > self.s.recovery_ms:
            failures.append("recovery")
        return dict(rho=rho, stop_sample=stop, duty_clips=clip, adc_clips=sat,
                    min_v=lo, max_v=hi, peak_pct=peak, peak_abs_a=amps, initial_ms=pre,
                    attack_ms=attack, release_ms=release, adc_rms_mv=rms, ripple_mv=ripple,
                    failure=" ".join(failures))

    def capture(self, exe, item, row):
        plan = [self.plan[row["case"]]]
        output = self._invoke(exe, item["controller"], plan, True)
        if not output or any(row[key] != value for key, value in self._metrics(0, output[-1], row["rho"]).items()):
            raise ValueError("Stress replay mismatch")
        if len(output) - 1 != (row["stop_sample"] or 3*self.ticks):
            raise ValueError("Incomplete stress trace")
        trace = []
        for n, line in enumerate(output[:-1]):
            idx, phase, before, adc, v, i, command, applied, offset, duty, cap = line.split(",")
            values = list(map(float, (before, adc, v, i, command, applied, offset, duty, cap)))
            if idx != f"@{n}" or int(phase) != n // self.ticks or not all(map(math.isfinite, values)):
                raise ValueError("Invalid stress trace")
            trace.append(dict(time_ms=1000*(n+1+values[6])/self.p.fs, phase=int(phase), sample_v=values[0],
                              adc_v=values[1], vout_v=values[2], il_a=values[3], command=values[4],
                              mean_duty=values[5]))
            if self.robust:
                trace[-1].update(offset_ticks=values[6], pwm_duty=values[7], capacitor_v=values[8],
                                 sample_ms=trace[-2]["time_ms"] if n else 0.)
        return trace


def assess(experiment, exe, item, data):
    rows = experiment.measure(exe, item)
    failures = sum(bool(r["failure"]) for r in rows)
    item["stress_failed"] = failures
    item["peak_pct"] = max(r["peak_pct"] for r in rows)
    times = [r[k] for r in rows for k in ("attack_ms", "release_ms")]
    item["recovery_ms"] = max(times) if min(times) >= 0 else -1
    if failures:
        item["reason"] = "Transient limits"
    data["rows"].extend(rows)


def review(experiment, exe, designs, winner, data):
    """Keep the original step winner for comparison. Never promote a rejected design."""
    tested = [d for d in designs if "stress_failed" in d]
    if not tested:
        return
    original = min(tested, key=lambda d: (d["worst_ms"], d["worst_overshoot"], len(d["controller"]["a"]), d["id"]))
    selected = winner or min(tested, key=lambda d: (d["stress_failed"], d["peak_pct"]))
    data.update(step_best=original["id"], inspected=selected["id"])
    rows = [r for r in data["rows"] if r["design"] == selected["id"]]
    for name in ("load", "line", "adc", "pwm", "combined"):
        group = [r for r in rows if r["scenario"] == name]
        row = max(group, key=lambda r: (bool(r["failure"]), r["peak_pct"]))
        data["shown"][name] = row
        data["traces"][name] = experiment.capture(exe, selected, row)
    # Worst observed excursion grouped by component level, not a population probability.
    combined = [r for r in rows if r["scenario"] == "combined"]
    for field in ("l_uh", "c_uf", "dcr", "delay"):
        for value in sorted({r[field] for r in combined}):
            group = [r for r in combined if r[field] == value]
            data["envelope"].append(dict(parameter=field, value=value, count=len(group),
                                         failed=sum(bool(r["failure"]) for r in group),
                                         peak_pct=max(r["peak_pct"] for r in group),
                                         max_rho=max(r["rho"] for r in group)))
