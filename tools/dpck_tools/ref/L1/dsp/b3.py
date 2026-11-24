# SPDX-License-Identifier: Apache-2.0
"""B3 DSP independent Python reference and binary32/binary64 golden vectors."""

import argparse
import math
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[5]
OUTPUT = ROOT / "test/golden/L1/dsp/dpc_b3_vectors.h"

SAMPLES = (1.0, 1.0, 0.0, -1.0, 0.5, -0.25, 1.0, 0.0, -0.5, 0.75, 0.25, 0.0)
B0 = 0.25
B1 = 0.5
B2 = 0.25
A1 = -0.5
A2 = 0.25
DFT_WINDOW = 8
DFT_BIN = 1


def binary32(v):
    return struct.unpack("<f", struct.pack("<f", v))[0]


def cast(v, precision):
    return binary32(v) if precision == "f32" else v


def literal(v, precision):
    return format(v, ".9e" if precision == "f32" else ".17e") + (
        "f" if precision == "f32" else "")


def reference(precision):
    lpf = 0.0
    hpf = 0.0
    prev = 0.0
    integ = 0.0
    diff = 0.0
    recent = []
    vx1 = vx2 = vy1 = vy2 = 0.0
    result = {name: [] for name in
              ("lpf", "hpf", "mavg", "integrator", "diff", "fir", "median", "biquad")}
    for raw in SAMPLES:
        x = cast(raw, precision)
        lpf = cast(lpf + 0.5 * (x - lpf), precision)
        hpf = cast(0.5 * (hpf + x - prev), precision)
        integ = cast(integ + 0.25 * x, precision)
        diff = cast(diff + 0.5 * ((x - prev) * 4.0 - diff), precision)
        recent.append(x)
        if len(recent) > 3:
            recent.pop(0)
        mavg = cast(sum(recent) / len(recent), precision)
        fir = cast(sum(value * tap for value, tap in
                       zip(reversed(recent), (0.25, 0.5, 0.25))), precision)
        median = sorted(recent)[(len(recent) - 1) // 2]
        biquad = cast(B0*x + B1*vx1 + B2*vx2 - A1*vy1 - A2*vy2, precision)
        vx2, vx1 = vx1, x
        vy2, vy1 = vy1, biquad
        prev = x
        for name, value in (("lpf", lpf), ("hpf", hpf), ("mavg", mavg),
                            ("integrator", integ), ("diff", diff), ("fir", fir),
                            ("median", median), ("biquad", biquad)):
            result[name].append(cast(value, precision))
    return result


def dft(precision):
    omega = 2.0 * math.pi * DFT_BIN / DFT_WINDOW
    samples = [cast(math.cos(omega*i), precision) for i in range(DFT_WINDOW)]
    real = sum(value * math.cos(omega * (DFT_WINDOW-1-i))
               for i, value in enumerate(samples))
    imag = -sum(value * math.sin(omega * (DFT_WINDOW-1-i))
                for i, value in enumerate(samples))
    return samples, cast(real, precision), cast(imag, precision)


def kalman(precision):
    mean = 0.0
    variance = 1.0
    values = []
    for z in (2.0, 2.0, 2.0, -1.0):
        predicted = variance + 0.1
        gain = predicted / (predicted + 1.0)
        mean = mean + gain * (z - mean)
        variance = (1.0 - gain) * predicted
        values.append(cast(mean, precision))
    return values


def render_block(precision):
    data = reference(precision)
    samples, re, im = dft(precision)
    out = []
    out.append(f"static const dpc_{precision}_t dpc_b3_inputs_{precision}[] = {{")
    out.append("    " + ", ".join(literal(value, precision) for value in SAMPLES) + ",")
    out.append("};")
    for name, values in data.items():
        out.append(f"static const dpc_{precision}_t dpc_b3_{name}_{precision}[] = {{")
        out.append("    " + ", ".join(literal(value, precision) for value in values) + ",")
        out.append("};")
    out.append(f"static const dpc_{precision}_t dpc_b3_dft_inputs_{precision}[] = {{")
    out.append("    " + ", ".join(literal(value, precision) for value in samples) + ",")
    out.append("};")
    out.append(f"#define DPC_B3_DFT_REAL_{precision.upper()} {literal(re, precision)}")
    out.append(f"#define DPC_B3_DFT_IMAG_{precision.upper()} {literal(im, precision)}")
    out.append(f"static const dpc_{precision}_t dpc_b3_kalman_{precision}[] = {{")
    out.append("    " + ", ".join(literal(value, precision) for value in kalman(precision)) + ",")
    out.append("};")
    return "\n".join(out)


def render():
    return "\n".join((
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/* 自动生成：tools/dpck_tools/ref/L1/dsp/b3.py；禁止手工更改。 */",
        "#ifndef DPC_B3_VECTORS_H",
        "#define DPC_B3_VECTORS_H",
        '#include "L0/core/dpc_types.h"',
        "",
        render_block("f32"),
        "",
        "#if DPC_CFG_ENABLE_F64",
        render_block("f64"),
        "#endif",
        "#endif",
        "",
    ))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    expected = render()
    if args.check:
        sys.path.insert(0, str(ROOT / "tools"))
        from dpck_tools.ref.verify_header import headers_match

        if not OUTPUT.is_file() or not headers_match(OUTPUT.read_text(encoding="utf-8"), expected):
            sys.exit("B3 DSP golden vectors missing or stale")
        print("B3 DSP golden vectors match independent Python reference")
    else:
        OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        OUTPUT.write_text(expected, encoding="utf-8", newline="\n")
        print(f"Generated {OUTPUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
