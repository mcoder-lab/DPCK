# SPDX-License-Identifier: Apache-2.0
"""Check the host Buck sweep and loop report against the discrete plant equations."""

import argparse
import cmath
import json
import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from dpck_tools.debug import FraFrame, decode_frames  # noqa: E402


def plant(z):
    """Forward Euler, duty held for one step, output recorded *after* that step."""
    dt, inductance, capacitance = 1e-5, 47e-6, 100e-6
    di, dv = dt / inductance, dt / capacitance
    return 48.0 * di * dv * z / ((z - 1 + 0.15 * di) * (z - 1 + dv / 2.0) + di * dv)


def polynomial(coefficients, z):
    value = 0j
    for coefficient in coefficients:
        value = value * z + coefficient
    return value


def check(frame_path, report_path):
    frames = [f for f in decode_frames(frame_path.read_bytes()) if isinstance(f, FraFrame)]
    if len(frames) != 1 or len(frames[0].points) != 32:
        raise ValueError("Expected one 32-point Buck plant sweep")
    points = frames[0].points
    if (points[0].freq_hz != 200 or points[-1].freq_hz != 6250
            or any(a.freq_hz >= b.freq_hz for a, b in zip(points, points[1:]))):
        raise ValueError("Unexpected frequency range or order")
    fs = 100000
    peak_db = peak_deg = 0.0
    for point in points:
        ref = plant(cmath.exp(2j * math.pi * point.freq_hz / fs))
        db = abs(point.mag_db - 20 * math.log10(abs(ref)))
        deg = abs(point.phase_deg - math.degrees(cmath.phase(ref)))
        if not (db <= 0.005 and deg <= 0.01):
            raise ValueError(f"Plant mismatch at {point.freq_hz} Hz: {db} dB, {deg} deg")
        peak_db, peak_deg = max(peak_db, db), max(peak_deg, deg)
    print(f"Buck plant: 32 samples, peak errors {peak_db:.6g} dB, {peak_deg:.6g} deg")

    report = json.loads(report_path.read_text(encoding="utf-8"))
    if report["response"] != "predicted" or report["fs_hz"] != fs:
        raise ValueError("Expected a predicted 100 kHz loop")
    cfg = report["controller"]
    # Evaluate positive powers of z directly. Both polynomials have equal order.
    def loop(frequency):
        z = cmath.exp(2j * math.pi * frequency / fs)
        return plant(z) * polynomial(cfg["b"], z) / polynomial([1, *cfg["a"]], z)

    # Independent 1 Hz search with bisection, not interpolation of the measured sweep.
    roots = []
    above = abs(loop(200)) >= 1
    for hz in range(201, 6251):
        if (abs(loop(hz)) >= 1) == above:
            continue
        lo, hi = hz - 1, hz
        for _ in range(24):
            mid = (lo + hi) / 2
            if (abs(loop(mid)) >= 1) == above:
                lo = mid
            else:
                hi = mid
        fc = (lo + hi) / 2
        pm = math.degrees(cmath.phase(-loop(fc)))
        roots.append((fc, pm, "falling" if above else "rising"))
        above = not above
    if not roots or len(roots) != len(report["crossings"]):
        raise ValueError(f"Unexpected crossing count. Dense reference: {roots}")
    for row, (fc, pm, direction) in zip(report["crossings"], roots):
        if not (row["direction"] == direction and abs(row["fc_hz"] - fc) <= 5
                and abs(row["phase_margin_deg"] - pm) <= 0.5
                and abs(row["pm_plus_one_sample_deg"] - (pm - 360 * fc / fs)) <= 0.5):
            raise ValueError(f"Mismatch at {fc:.3f} Hz, {pm:.3f} deg: {row}")
        print(f"Reference {direction}: {fc:.3f} Hz, {pm:.3f} deg")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frame", type=Path)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    check(args.frame, args.report)
