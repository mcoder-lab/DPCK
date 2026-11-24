# SPDX-License-Identifier: Apache-2.0
"""B2 pure-Python mathematical references and immutable f32/f64 golden vectors."""

import argparse
import math
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[5]
OUTPUT = ROOT / "test/golden/L1/math/dpc_b2_vectors.h"

COEFF = (1.0, -2.0, 3.0, -0.5)
POLY_POINTS = (-3.0, -2.0, -1.0, 0.0, 0.25, 0.5, 1.0, 2.0, 3.0)
IRREGULAR_X = (0.0, 0.25, 1.5, 4.0)
IRREGULAR_Y = (1.0, 2.0, -3.0, 5.0)
IRREGULAR_QUERY = (-1.0, 0.0, 0.125, 0.25, 0.75, 1.5, 2.75, 4.0, 8.0)
SIN_POINTS = (-math.pi, -math.pi / 2, -1.1, -0.5, 0.0, 0.25, 1.1,
              math.pi / 2, math.pi, 4.0, 2.0 * math.pi - 0.01)
HYPOT_POINTS = ((0.0, 0.0), (3.0, 4.0), (1.0e20, -1.0e20),
                (1.0e-8, 2.0e-8), (-100.0, 400.0))
MATRIX = (1.0, 2.0, 3.0, 0.0, -1.0, 4.0, 2.0, 0.0, 1.0)
STAT_SAMPLES = (-3.0, 0.0, 5.0, 5.0, 1.0, -2.0, 4.0)


def f32(v):
    return struct.unpack("<f", struct.pack("<f", v))[0]


def cast(v, precision):
    return f32(v) if precision == "f32" else v


def literal(value, precision):
    return format(value, ".9e" if precision == "f32" else ".17e") + (
        "f" if precision == "f32" else "")


def interpolation(xs, ys, value):
    if value <= xs[0]:
        return ys[0]
    for index in range(len(xs) - 1):
        if value <= xs[index + 1]:
            fraction = (value - xs[index]) / (xs[index + 1] - xs[index])
            return ys[index] + fraction * (ys[index + 1] - ys[index])
    return ys[-1]


def pairs(name, cases, precision):
    lines = [
        f"static const dpc_b2_pair_{precision}_t dpc_b2_{name}_{precision}[] =",
        "{",
    ]
    for argument, expected in cases:
        lines.append("    {" + literal(argument, precision) + ", " +
                     literal(expected, precision) + "},")
    lines.append("};")
    return "\n".join(lines)


def triples(name, cases, precision):
    lines = [
        f"static const dpc_b2_triple_{precision}_t dpc_b2_{name}_{precision}[] =",
        "{",
    ]
    for a, b, c in cases:
        lines.append("    {" + ", ".join(literal(v, precision) for v in (a, b, c)) + "},")
    lines.append("};")
    return "\n".join(lines)


def matrix_squared(precision):
    values = [cast(item, precision) for item in MATRIX]
    return [cast(sum(values[row * 3 + k] * values[k * 3 + col]
                     for k in range(3)), precision)
            for row in range(3) for col in range(3)]


def block(precision):
    xs = [cast(x, precision) for x in IRREGULAR_X]
    ys = [cast(y, precision) for y in IRREGULAR_Y]
    sin = [(cast(x, precision), cast(math.sin(cast(x, precision)), precision))
           for x in SIN_POINTS]
    poly = [(cast(x, precision), cast(sum(coeff * cast(x, precision) ** index
                                         for index, coeff in enumerate(COEFF)), precision))
            for x in POLY_POINTS]
    interp = [(cast(x, precision), cast(interpolation(xs, ys, cast(x, precision)), precision))
              for x in IRREGULAR_QUERY]
    hypo = [(cast(x, precision), cast(y, precision),
             cast(math.hypot(cast(x, precision), cast(y, precision)), precision))
            for x, y in HYPOT_POINTS]
    result = [
        f"typedef struct {{ dpc_{precision}_t x; dpc_{precision}_t expected; }} dpc_b2_pair_{precision}_t;",
        f"typedef struct {{ dpc_{precision}_t x; dpc_{precision}_t y; "
        f"dpc_{precision}_t expected; }} dpc_b2_triple_{precision}_t;",
        pairs("sin", sin, precision),
        pairs("poly", poly, precision),
        pairs("irregular", interp, precision),
        triples("hypot", hypo, precision),
    ]
    square = matrix_squared(precision)
    result.append(f"static const dpc_{precision}_t dpc_b2_mat3_squared_{precision}[9] =")
    result.append("{")
    result.extend("    " + literal(item, precision) + "," for item in square)
    result.append("};")
    mean = sum(STAT_SAMPLES) / len(STAT_SAMPLES)
    variance = sum((x - mean) ** 2 for x in STAT_SAMPLES) / len(STAT_SAMPLES)
    result.append(f"#define DPC_B2_STAT_MEAN_{precision.upper()} {literal(mean, precision)}")
    result.append(f"#define DPC_B2_STAT_VAR_{precision.upper()} {literal(variance, precision)}")
    return "\n\n".join(result)


def render():
    return "\n".join((
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/* 自动生成：tools/dpck_tools/ref/L1/math/b2.py；禁止手工更改。 */",
        "#ifndef DPC_B2_VECTORS_H",
        "#define DPC_B2_VECTORS_H",
        '#include "L0/core/dpc_types.h"',
        "",
        block("f32"),
        "",
        "#if DPC_CFG_ENABLE_F64",
        block("f64"),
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
            sys.exit("B2 math golden vectors are absent or stale")
        print("B2 math golden vectors match Python reference")
    else:
        OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        OUTPUT.write_text(expected, encoding="utf-8", newline="\n")
        print(f"Generated {OUTPUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
