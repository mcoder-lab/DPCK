# SPDX-License-Identifier: Apache-2.0
"""Generate independent binary64 PR/notch recurrence and ATO tracking vectors."""

import argparse
import math
from pathlib import Path
import sys

from dpck_tools.golden.pi import cfloat

ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "test/golden/L2/ctrl/controller/dpc_m2_control_vectors.h"


def biquad(coeffs, samples, bounds=None):
    b0, b1, b2, a1, a2 = coeffs
    z1 = z2 = 0.0
    for sample in samples:
        output = b0 * sample + z1
        if bounds:
            output = max(bounds[0], min(bounds[1], output))
        z1, z2 = b1 * sample - a1 * output + z2, b2 * sample - a2 * output
        yield output


def generate():
    ts = 1e-4
    omega = math.tau * 50
    h = 2 / ts
    w2 = omega * omega
    bw = 20
    resonant = 3 * 2 * bw * h
    inv = 1 / (h*h + 2*bw*h + w2)
    a1 = 2*(w2-h*h)*inv
    a2 = (h*h-2*bw*h+w2)*inv
    b_pr = (.4 + resonant*inv, .4*a1, .4*a2-resonant*inv, a1, a2)

    z0, zp = .01, .15
    denom = 1/(h*h + 2*zp*omega*h + w2)
    b_notch = ((h*h+2*z0*omega*h+w2)*denom,
               2*(w2-h*h)*denom,
               (h*h-2*z0*omega*h+w2)*denom,
               2*(w2-h*h)*denom,
               (h*h-2*zp*omega*h+w2)*denom)
    samples = [2.5*math.sin(i*0.2) + .4*math.cos(i*0.7) for i in range(128)]
    pr = biquad(b_pr, samples, (-4,4))
    notch = biquad(b_notch, samples)

    lines = [
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/* 由 python -m dpck_tools.golden.m2_control 独立参考生成。 */",
        "#ifndef DPC_M2_CONTROL_VECTORS_H",
        "#define DPC_M2_CONTROL_VECTORS_H",
        '#include "L0/core/dpc_types.h"',
        "",
        "static const dpc_f32_t dpc_m2_control_vectors[][3] = {",
    ]
    lines.extend("    {" + ", ".join(cfloat(v) for v in row) + "},"
                 for row in zip(samples, pr, notch, strict=True))
    lines.extend(["};", "", "#endif", ""])
    return "\n".join(lines).encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    data = generate()
    from dpck_tools.ref.verify_header import headers_match

    if OUTPUT.is_file() and headers_match(OUTPUT.read_text(encoding="utf-8"), data.decode("utf-8")):
        return
    if args.check:
        sys.exit("M2 control golden vectors require regeneration")
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_bytes(data)


if __name__ == "__main__":
    main()
