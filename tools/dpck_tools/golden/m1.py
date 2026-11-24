# SPDX-License-Identifier: Apache-2.0
"""Generate M1 oracles with binary64 trigonometry and direct-form recurrences."""

import argparse
import math
from pathlib import Path
import random
import sys

from dpck_tools.golden.pi import cfloat

ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "test/golden/L1/dpc_m1_vectors.h"


def direct(samples, b, a, limits=None):
    previous_input = [0.0] * len(b)
    previous_output = [0.0] * len(a)
    for sample in samples:
        previous_input = [sample, *previous_input[:-1]]
        output = sum(c * x for c, x in zip(b, previous_input, strict=True))
        output -= sum(c * y for c, y in zip(a, previous_output, strict=True))
        if limits:
            output = max(limits[0], min(limits[1], output))
        previous_output = [output, *previous_output[:-1]]
        yield output


def array(name, width, rows):
    lines = [f"static const dpc_f32_t {name}[][{width}] = {{"]
    lines.extend("    {" + ", ".join(cfloat(v) for v in row) + "}," for row in rows)
    return lines + ["};", ""]


def foc_reference(rng):
    def line_voltages(alpha, beta):
        return [alpha, (-alpha + math.sqrt(3) * beta) / 2,
                (-alpha - math.sqrt(3) * beta) / 2]

    integrals = [0.0, 0.0]
    for index in range(32):
        theta = index * 0.19
        omega = rng.randrange(-900, 901)
        bus = [18.0, 32.0, 48.0][index % 3]
        phase = line_voltages(rng.randrange(-24, 25) / 8.0, rng.randrange(-24, 25) / 8.0)
        reference = [rng.randrange(-112, 113) / 8.0, rng.randrange(-112, 113) / 8.0]
        sa, ca = math.sin(theta), math.cos(theta)
        alpha = (2 * phase[0] - phase[1] - phase[2]) / 3
        beta = (phase[1] - phase[2]) / math.sqrt(3)
        current = [ca * alpha + sa * beta, ca * beta - sa * alpha]
        error = [target - measured for target, measured in zip(reference, current, strict=True)]
        trial = [old + 270 * 0.00005 * e for old, e in zip(integrals, error, strict=True)]
        base = []
        for axis, kp in enumerate((1.8, 2.25)):
            raw = kp * error[axis] + trial[axis]
            base.append(max(-48.0, min(48.0, raw)))
            if (raw - base[-1]) * error[axis] <= 0:
                integrals[axis] = trial[axis]
        voltage = [base[0] - omega * 0.0025 * current[1],
                   base[1] + omega * (0.002 * current[0] + 0.04)]
        radius = bus * (1 - 2 * (0.02 + 0.002)) / math.sqrt(3)
        magnitude = math.hypot(*voltage)
        saturation = magnitude > radius
        if saturation:
            scale = radius / magnitude
            for axis in range(2):
                if voltage[axis] * error[axis] > 0:
                    integrals[axis] = trial[axis] - 270 * 0.00005 * error[axis]
                voltage[axis] *= scale
        requested = line_voltages((ca * voltage[0] - sa * voltage[1]) / bus,
                                  (sa * voltage[0] + ca * voltage[1]) / bus)
        offset = 0.5 - (min(requested) + max(requested)) / 2
        duty = [max(0.02, min(0.98, v + offset + 0.002 * max(-1, min(1, i / 0.3))))
                for v, i in zip(requested, phase, strict=True)]
        yield (*phase, *reference, theta, float(omega), bus,
               *current, *voltage, *duty, float(saturation))


def generate():
    rng = random.Random(28377)
    samples = [1.0, 0.0, 0.0, -1.0] + [rng.randrange(-128, 128) / 64.0 for _ in range(60)]
    lpf = direct(samples, [0.25, 0.0], [-0.75])
    biquad = direct(samples, [0.125, 0.25, 0.125], [-0.5, 0.125])
    second = direct(samples, [0.4, 0.15, -0.05], [-0.4, 0.15], (-0.6, 0.65))
    third = direct(samples, [0.2, 0.1, -0.03, 0.025], [-0.45, 0.21, -0.08], (-0.45, 0.4))
    angles = [k * math.pi / 32 for k in range(-32, 64)]
    lines = [
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/* 由 python -m dpck_tools.golden.m1 生成。 */",
        "#ifndef DPC_M1_VECTORS_H", "#define DPC_M1_VECTORS_H",
        '#include "L0/core/dpc_types.h"', "",
    ]
    lines += array("dpc_m1_trig_vectors", 3, [(a, math.sin(a), math.cos(a)) for a in angles])
    lines += array("dpc_m1_filter_vectors", 5, zip(samples, lpf, biquad, second, third, strict=True))
    lines += array("dpc_m1_foc_vectors", 16, foc_reference(rng))
    return "\n".join(lines + ["#endif", ""]).encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    opts = parser.parse_args()
    data = generate()
    from dpck_tools.ref.verify_header import headers_match

    if OUTPUT.is_file() and headers_match(OUTPUT.read_text(encoding="utf-8"), data.decode("utf-8")):
        return
    if opts.check:
        sys.exit("M1 golden vectors require regeneration")
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_bytes(data)


if __name__ == "__main__":
    main()
