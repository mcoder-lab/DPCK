# SPDX-License-Identifier: Apache-2.0
"""Averaged synchronous Buck. State is (inductor current, output voltage)."""

from dataclasses import dataclass, asdict
import itertools
import math

import numpy as np

from ..debug.protocol import FraPoint
from ..debug.synthesis import design_at_point
from ..debug.plotter import gain_crossings


@dataclass(frozen=True)
class Buck:
    vin: float = 48
    vout: float = 12
    load: float = 2
    l_uh: float = 47
    c_uf: float = 100
    dcr: float = 0.15
    fs: float = 100000
    step: float = 0.1
    fc: float = 4000
    pm: float = 55
    overshoot: float = 30
    settle_ms: float = 10

    def __post_init__(self):
        for name, value in asdict(self).items():
            if not math.isfinite(value) or value > 1e6 or value < 0:
                raise ValueError(f"Invalid {name}")
            if value < 1e-5 and name not in ("dcr", "overshoot"):
                raise ValueError(f"Require positive {name}")
        if not (10000 <= self.fs <= 500000 and 0.001 <= self.fc / self.fs <= 0.2):
            raise ValueError("Require 10–500 kHz sampling and fc between 0.1% and 20% of fs")
        if not (0 < self.pm < 90 and self.settle_ms <= 90 and self.step <= self.vout):
            raise ValueError("Require 0 < PM < 90, settling ≤ 90 ms and step ≤ Vout")
        if (self.vout + self.step) * (1 + self.dcr / (0.75 * self.load)) >= 0.95 * self.vin * 5 / 6:
            raise ValueError("Insufficient duty headroom at low input and maximum load")


@dataclass(frozen=True)
class Plant:
    method: str
    vin: float
    load: float
    l_factor: float
    c_factor: float
    f: np.ndarray
    g: np.ndarray

    def response(self, hz, fs, delay):
        z = np.exp(2j * np.pi * np.asarray(hz) / fs)
        f, g = self.f, self.g
        den = (z - f[0, 0]) * (z - f[1, 1]) - f[0, 1] * f[1, 0]
        return z ** (1 - delay) * (g[1] * (z - f[0, 0]) + f[1, 0] * g[0]) / den


def zoh(a, b):
    # exp([A B; 0 0] Ts) by scaling and squaring, including repeated poles.
    m = np.zeros((3, 3))
    m[:2, :2], m[:2, 2] = a, b
    n = max(0, math.ceil(math.log2(np.linalg.norm(a, np.inf))))
    m /= 2 ** n
    h = term = np.eye(3)
    for i in range(1, 24):
        term = term @ m / i
        h = h + term
    for _ in range(n):
        h = h @ h
    return h[:2, :2], h[:2, 2]


def plants(p):
    """Generate a matched Euler/ZOH pair for each of the 81 operating points."""
    for vin, r, l, c in itertools.product((p.vin * 5 / 6, p.vin, p.vin * 7 / 6),
                                         (0.75 * p.load, p.load, 1.5 * p.load),
                                         (0.8, 1., 1.2), (0.8, 1., 1.2)):
        di, dv = 1e6 / (p.fs * p.l_uh * l), 1e6 / (p.fs * p.c_uf * c)
        a = np.array([[-p.dcr * di, -di], [dv, -dv / r]])
        b = np.array([vin * di, 0.])
        # Keep the Euler comparator in its useful region. A divergent open
        # plant would make its comparison with ZOH meaningless.
        if max(abs(np.linalg.eigvals(np.eye(2) + a))) >= 1:
            raise ValueError("Euler plant unstable in grid. Increase fs or verify L, C, R and DCR")
        yield Plant("Euler", vin, r, l, c, np.eye(2) + a, b)
        f, g = zoh(a, b)
        yield Plant("ZOH", vin, r, l, c, f, g)


def radii(grid, cfg, delay):
    """Batched closed-loop pole radii, transposed direct form II as in DPCK."""
    a, b = np.array(cfg["a"]), np.array(cfg["b"])
    n = len(a)
    f = np.stack([p.f for p in grid])
    g = np.stack([p.g for p in grid])
    # State rows: plant, controller memory, optionally previous voltage.
    m = np.zeros((len(grid), 2 + n + int(delay == 2), 2 + n + int(delay == 2)))
    m[:, :2, :2] = f
    error = np.zeros_like(m[:, 0])
    if delay == 0:
        # Post-update feedback may have direct feedthrough. Solve the
        # algebraic loop exactly, never implicitly insert an extra delay.
        error[:, :2] = -f[:, 1]
        error[:, 2] = -g[:, 1]
        divisor = 1 + b[0] * g[:, 1]
        if np.any(np.abs(divisor) < 1e-10):
            raise ValueError("Singular zero-delay feedback")
        error /= divisor[:, None]
    elif delay == 1:
        error[:, 1] = -1
    elif delay == 2:
        error[:, -1] = -1
        m[:, -1, 1] = 1
    else:
        raise ValueError("Delay must be 0, 1 or 2")
    duty = b[0] * error
    duty[:, 2] += 1
    m[:, :2] += g[:, :, None] * duty[:, None, :]
    for i in range(n):
        m[:, 2+i] = b[i+1] * error - a[i] * duty
        if i + 1 < n:
            m[:, 2+i, 3+i] += 1
    rho = np.max(np.abs(np.linalg.eigvals(m)), axis=1)
    if not np.all(np.isfinite(rho)):
        raise ValueError("Non-finite closed-loop poles")
    return rho


def _matched(nominal, z, pm):
    """Place two zeros on nominal ZOH modes, then solve for gain and a real pole.

    L(z) = k * [g1*(z-F00)+F10*g0] / [(z-1)*(z-pole)] at delay one.
    Only nominal modes cancel. The state-space test retains both physical states.
    """
    f, g = nominal.f, nominal.g
    numerator = g[1] * (z - f[0, 0]) + f[1, 0] * g[0]
    angle = np.angle(numerator / (z - 1)) + math.pi - math.radians(pm)
    if not 0 < angle < math.pi:
        raise ValueError("Unavailable phase lead")
    pole = z.real - z.imag / math.tan(angle)
    if not 0 <= pole < 1:
        raise ValueError("Auxiliary pole outside [0,1)")
    gain = abs((z - 1) * (z - pole) / numerator)
    a1 = float(np.float32(-1 - pole))
    b = np.array([1, -np.trace(f), np.linalg.det(f)]) * gain
    if not (0 < gain and np.max(np.abs(b)) <= 1e6 and -2 < a1 <= -1):
        raise ValueError("Invalid binary32 coefficients")
    return dict(type="dpc_2p2z_cfg_f32_t", b=b.astype(np.float32).tolist(), a=[a1, -1 - a1],
                out_min=0., out_max=.95)


def synthesize(nominal, p, kind, fc, pm):
    """Nominal ZOH with pre-update sampling. Recheck the quantized crossing."""
    def plant_point(hz):
        h = nominal.response(hz, p.fs, 1)
        return FraPoint(hz, 20 * math.log10(abs(h)), float(np.angle(h, deg=True)))

    def loop(hz):
        z = np.exp(2j * np.pi * np.asarray(hz) / p.fs)
        return nominal.response(hz, p.fs, 1) * np.polyval(cfg["b"], z) / np.polyval([1, *cfg["a"]], z)

    if kind == "matched":
        cfg = _matched(nominal, np.exp(2j * np.pi * fc / p.fs), pm)
    else:
        cfg, _ = design_at_point(plant_point(fc), kind, p.fs, pm)
    freq = np.unique(np.r_[np.geomspace(p.fs * 1e-6, p.fs * 0.49999, 768), fc])
    h = loop(freq)
    points = [FraPoint(float(f), float(d), float(phi))
              for f, d, phi in zip(freq, 20 * np.log10(abs(h)), np.angle(h, deg=True))]
    crossings = gain_crossings(points)
    if len(crossings) != 1 or crossings[0]["direction"] != "falling":
        raise ValueError(f"Expected one falling crossing, found {len(crossings)} intersections")
    lo, hi = freq[0], freq[-1]
    for _ in range(40):
        mid = (lo + hi) / 2
        if abs(loop(mid)) >= 1:
            lo = mid
        else:
            hi = mid
    measured_pm = float(np.angle(-loop(mid), deg=True))
    if not (abs(mid - fc) <= fc * .001 and abs(measured_pm - pm) <= .05):
        raise ValueError("Quantized crossover misses target")
    return cfg, float(mid), measured_pm
