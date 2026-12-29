# SPDX-License-Identifier: Apache-2.0
"""Offline plant sweep to quantized controller and estimated loop response."""

import math
import struct

from ..design import design_type2_2p2z, design_type3_3p3z, eval_discrete_frf
from .plotter import ordered_sweep
from .protocol import FraPoint


def _coefficient(value):
    if not math.isfinite(value) or abs(value) > 1e6:
        raise ValueError("Coefficient outside DPCK controller limits")
    return struct.unpack("<f", struct.pack("<f", value))[0]


def design_at_point(target, kind, fs, pm):
    """Synthesize at a known plant sample and round the actual coefficients."""
    fc = target.freq_hz
    boost = (pm - target.phase_deg - 90.0) % 360.0
    if kind == "type2":
        designer = design_type2_2p2z
    elif kind == "type3":
        designer = design_type3_3p3z
    else:
        raise ValueError("Expected type2 or type3")
    # Never silently substitute a different boost when the requested design is infeasible.
    try:
        cfg = designer(fc, boost, -target.mag_db, fs)
    except ValueError as exc:
        raise ValueError(f"Required boost {boost:.3f} deg. {exc}") from exc
    for key in ("a", "b"):
        cfg[key] = [_coefficient(x) for x in cfg[key]]
    if not any(cfg["b"]):
        raise ValueError("Controller numerator vanished after f32 quantization")

    cfg.pop("meta")
    return cfg, boost


def design_from_plant(points, kind, fc, fs, pm):
    """Return the f32 configuration, target diagnostics and sampled G(z)C(z)."""
    pts = ordered_sweep(points)
    if len(pts) < 2:
        raise ValueError("A plant sweep requires at least two distinct frequencies")
    if not (math.isfinite(fs) and 0.0 < fc < 0.49 * fs and pts[-1].freq_hz < fs / 2):
        raise ValueError("Require 0 < fc < 0.49 fs and every sweep frequency below Nyquist")
    if not pts[0].freq_hz <= fc <= pts[-1].freq_hz:
        raise ValueError("Target crossover is outside the plant sweep. Extend the sweep first")
    if not 0.0 < pm < 180.0:
        raise ValueError("Require a phase margin between 0 and 180 degrees")

    index = next(i for i, pt in enumerate(pts) if pt.freq_hz >= fc)
    target = pts[index]
    interpolated = target.freq_hz != fc
    if interpolated:
        left, right = pts[index - 1], pts[index]
        t = math.log(fc / left.freq_hz) / math.log(right.freq_hz / left.freq_hz)
        target = FraPoint(fc, left.mag_db + t * (right.mag_db - left.mag_db),
                          left.phase_deg + t * (right.phase_deg - left.phase_deg))
        pts.insert(index, target)

    cfg, boost = design_at_point(target, kind, fs, pm)
    loop = []
    for point in pts:
        mag, phase = eval_discrete_frf(cfg["b"], cfg["a"], point.freq_hz, fs)
        loop.append(FraPoint(point.freq_hz, point.mag_db + mag, point.phase_deg + phase))
    loop = ordered_sweep(loop)
    # Replace ideal design metadata with measurements of the coefficients actually emitted.
    diagnostics = {
        "fc_hz": fc, "requested_pm_deg": pm, "interpolated": interpolated,
        "plant_db": target.mag_db, "plant_deg": target.phase_deg, "boost_deg": boost,
        "loop_db": loop[index].mag_db, "phase_reserve_deg": 180.0 - ((-loop[index].phase_deg) % 360.0),
    }
    return cfg, diagnostics, loop
