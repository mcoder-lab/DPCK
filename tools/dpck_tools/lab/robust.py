# SPDX-License-Identifier: Apache-2.0
"""Sampled-data loop margins and constrained multi-objective Buck selection."""

from dataclasses import dataclass, asdict
import math

import numpy as np

from .stress import sensor


@dataclass(frozen=True)
class Robust:
    esr_mohm: float = 15
    dead_ns: float = 50
    pwm_bits: int = 12
    jitter_pct: float = 2
    min_gm_db: float = 6
    min_pm_deg: float = 30
    min_delay: float = 1
    max_ms: float = 2.5
    peak_weight: float = 1
    time_weight: float = 1
    step_weight: float = 1
    margin_weight: float = 1

    def __post_init__(self):
        if not all(math.isfinite(x) and 0 <= x <= 1e6 for x in asdict(self).values()):
            raise ValueError("Robust options must be finite and in [0, 1e6]")
        if type(self.pwm_bits) is not int or (self.pwm_bits and not 4 <= self.pwm_bits <= 20):
            raise ValueError("PWM resolution must be 0 (ideal) or 4–20 bits")
        if self.jitter_pct > 25 or self.esr_mohm > 1000 or self.min_pm_deg > 180 or self.max_ms < 1:
            raise ValueError("Require jitter ≤ 25%, ESR ≤ 1000 mΩ, PM ≤ 180° and Ms ≥ 1")
        if not any(self.weights):
            raise ValueError("At least one objective must have positive weight")

    @property
    def weights(self):
        return self.peak_weight, self.time_weight, self.step_weight, self.margin_weight


def loop_terms(phase, sense, lag):
    """C (zI-F)^-1 (G_new + G_old/z) z^-lag, in ascending powers of z."""
    f, older, newer = phase
    def numerator(g):
        return sense @ (f @ g - np.trace(f)*g), sense @ g
    x, y = numerator(older)
    u, v = numerator(newer)
    return (x, y+u, v, np.linalg.det(f), -np.trace(f), 1+lag)


class Spectrum:
    """One linearization per combined corner and input/load state, at nominal timing."""

    def __init__(self, ex):
        self.fs = ex.p.fs
        self.opt = ex.robust
        self.corners = []
        terms = []
        for k, (case, phases, _) in enumerate(ex.plan):
            if case.scenario != "combined":
                continue
            for active, phase in enumerate(phases):
                sense = sensor(ex.p, case, active, ex.esr)
                terms.append(loop_terms(phase, sense, int(case.delay)))
                self.corners.append(dict(case=k, active=active, l_uh=case.l_uh, c_uf=case.c_uf,
                                         dcr=case.dcr, delay=case.delay))
        self.terms = np.array(terms)
        self.nominal = next(i for i, t in enumerate(self.corners) if not t["active"] and not t["delay"]
                            and (t["l_uh"], t["c_uf"], t["dcr"]) == (ex.p.l_uh, ex.p.c_uf, ex.p.dcr))
        self.grid = np.geomspace(1e-6, .5, 1537)
        self.plant = self.response(self.grid, np.arange(len(terms))[:, None])

    def response(self, freq, index):
        x, y, v, d, t, lag = self.terms.T[:, index]
        z = np.exp(2j*np.pi*freq)
        return (x + z*(y+v*z)) / ((d + z*(t+z)) * z**lag)

    @staticmethod
    def control(freq, cfg):
        z = np.exp(2j*np.pi*freq)
        return np.polyval(cfg["b"], z) / np.polyval([1., *cfg["a"]], z)

    def evaluate(self, cfg):
        loops = self.plant * self.control(self.grid, cfg)
        if not np.all(np.isfinite(loops)):
            raise ValueError("Invalid loop response")

        def loop(f, i):
            return self.response(f, i) * self.control(f, cfg)

        def roots(axis):
            values = axis(loops)
            i, j = np.nonzero((values[:, :-1] >= 0) != (values[:, 1:] >= 0))
            lo, hi = self.grid[j], self.grid[j+1]
            for _ in range(34):
                mid = .5*(lo+hi)
                left = (axis(loop(mid, i)) >= 0) == (values[i, j] >= 0)
                lo, hi = np.where(left, mid, lo), np.where(left, hi, mid)
            return i, mid, loop(mid, i)

        n = len(loops)
        i, fc, crossing = roots(lambda x: abs(x)-1)
        # A negative signed margin is rejected, even if another crossing looks good.
        pm = np.angle(-crossing, deg=True)
        phase, delay, critical = (np.full(n, np.inf) for _ in range(3))
        np.minimum.at(phase, i, pm)
        np.minimum.at(delay, i, pm/(360*fc))
        np.minimum.at(critical, i, np.where(pm == phase[i], fc*self.fs, np.inf))
        counts = np.bincount(i, minlength=n)
        # Include the Nyquist endpoint exactly, independent of exp(j*pi) roundoff.
        i, _, real = roots(np.imag)
        negative = np.maximum(0., -loops[:, -1].real)
        np.maximum.at(negative, i, -real.real)
        # Refine every sampled local maximum of |1/(1+L)|, including narrow LC peaks.
        dist = abs(1+loops)
        best = dist.min(axis=1)
        i, j = np.nonzero((dist[:, 1:-1] < dist[:, :-2]) & (dist[:, 1:-1] <= dist[:, 2:]))
        lo, hi = self.grid[j], self.grid[j+2]
        for _ in range(30):
            a, b = (2*lo+hi)/3, (lo+2*hi)/3
            left = abs(1+loop(a, i)) < abs(1+loop(b, i))
            lo, hi = np.where(left, lo, a), np.where(left, b, hi)
        np.minimum.at(best, i, abs(1+loop((lo+hi)*.5, i)))
        if np.any(best <= 0):
            raise ValueError("Singular closed-loop sensitivity")
        return [dict(row, crossings=int(counts[k]), fc_hz=float(critical[k]) if counts[k] else None,
                     pm_deg=float(phase[k]) if counts[k] else None,
                     delay_ticks=float(delay[k]) if counts[k] else None,
                     gm_db=-20*math.log10(negative[k]) if negative[k] > 0 else None,
                     ms=float(1/best[k])) for k, row in enumerate(self.corners)]

    def screen(self, item, data):
        rows = self.evaluate(item["controller"])
        data["margins"].extend(dict(design=item["id"], **r) for r in rows)
        gm = min((r["gm_db"] for r in rows if r["gm_db"] is not None), default=None)
        pm = min(r["pm_deg"] if r["crossings"] else -180. for r in rows)
        dm = min(r["delay_ticks"] if r["crossings"] else -1. for r in rows)
        ms = max(r["ms"] for r in rows)
        item.update(gm_db=gm, pm_deg=pm, delay_ticks=dm, ms=ms)
        q = self.opt
        failures = [key for key, fail in (("GM", gm is not None and gm < q.min_gm_db),
                                           ("PM", pm < q.min_pm_deg), ("delay", dm < q.min_delay),
                                           ("Ms", ms > q.max_ms)) if fail]
        if failures:
            item["margin_failures"] = failures
            item.setdefault("reason", "Loop margins")

    def plot(self, item, data):
        rows = [r for r in data["margins"] if r["design"] == item["id"]]
        indices = [self.nominal]
        for key in ("ms", "gm_db", "pm_deg", "delay_ticks"):
            available = [k for k, r in enumerate(rows) if r[key] is not None]
            if available:
                indices.append((max if key == "ms" else min)(available, key=lambda k: rows[k][key]))
        for k in dict.fromkeys(indices):
            y = self.plant[k] * self.control(self.grid, item["controller"])
            for f, mag, deg, ms in zip(self.grid*self.fs, 20*np.log10(np.maximum(abs(y), 1e-300)),
                                       np.rad2deg(np.unwrap(np.angle(y))), 1/abs(1+y)):
                data["bode"].append(dict(design=item["id"], case=rows[k]["case"], active=rows[k]["active"],
                                         hz=float(f), db=float(mag), phase_deg=float(deg), ms=float(ms)))

def rank(valid, p, stress, opt, data):
    """Minimize normalized loss. A dominated solution never breaks a tie in its favor."""
    if not valid:
        return None
    costs = []
    for item in valid:
        gm = 0 if item["gm_db"] is None else 6/max(.001, item["gm_db"])
        margin = (gm + 45/max(.001, item["pm_deg"]) + 1/max(.001, item["delay_ticks"])
                  + item["ms"]/2) / 4
        v = (item["peak_pct"]/stress.limit_pct,
             .5*(item["recovery_ms"]/stress.recovery_ms + item["worst_ms"]/p.settle_ms),
             item["worst_overshoot"]/max(1e-9, p.overshoot), margin)
        costs.append(v)
        item["score"] = float(np.average(v, weights=opt.weights))
    for item, x in zip(valid, costs):
        item["pareto"] = not any(all(a <= b for a, b in zip(y, x)) and y != x for y in costs)
        data["tradeoffs"].append({k: item[k] for k in ("id", "kind", "fc", "pm", "peak_pct", "recovery_ms",
                                                       "worst_ms", "worst_overshoot", "gm_db", "pm_deg",
                                                       "delay_ticks", "ms", "score", "pareto")})
    return min((d for d in valid if d["pareto"]), key=lambda d: (d["score"], d["id"]))
