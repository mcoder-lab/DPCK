# SPDX-License-Identifier: Apache-2.0
"""Independent binary64 reference vectors for the M2 grid-synchronization slice."""

import argparse
import math
from pathlib import Path
import sys

from dpck_tools.golden.pi import cfloat

ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "test/golden/L2/ctrl/observer/dpc_m2_grid_vectors.h"


def array(name, width, rows):
    text = [f"static const dpc_f32_t {name}[][{width}] = {{"]
    text.extend("    {" + ", ".join(cfloat(value) for value in row) + "}," for row in rows)
    return text + ["};", ""]


def sogi_vectors():
    ts = 1.0e-4
    omega = math.tau * 50
    k = math.sqrt(2)
    h = omega * ts / 2
    g = k * h
    denominator = 1 + g + h * h
    aa = (1 - g - h * h) / denominator
    ab = -2 * h / denominator
    ba = 2 * h / denominator
    bb = (1 + g - h * h) / denominator
    au = g / denominator
    bu = g * h / denominator
    alpha = beta = previous = 0.0
    for index in range(96):
        value = math.cos(index * omega * ts + 0.2)
        summed = previous + value
        nxt_alpha = aa * alpha + ab * beta + au * summed
        nxt_beta = ba * alpha + bb * beta + bu * summed
        alpha, beta, previous = nxt_alpha, nxt_beta, value
        yield value, alpha, beta


def power_vectors():
    ts = 1.0e-4
    tau = 0.004
    coefficient = ts / (ts + tau)
    active = v2 = i2 = 0.0
    for index in range(96):
        voltage = ((index * 17) % 19 - 9) / 3
        current = ((index * 13) % 17 - 8) / 5
        active += coefficient * (voltage * current - active)
        v2 += coefficient * (voltage * voltage - v2)
        i2 += coefficient * (current * current - i2)
        yield voltage, current, active, v2, i2


def generate():
    lines = [
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/* 由 python -m dpck_tools.golden.m2_grid 的独立 binary64 参考生成。 */",
        "#ifndef DPC_M2_GRID_VECTORS_H",
        "#define DPC_M2_GRID_VECTORS_H",
        '#include "L0/core/dpc_types.h"',
        "",
    ]
    lines += array("dpc_m2_sogi_vectors", 3, sogi_vectors())
    lines += array("dpc_m2_power_vectors", 5, power_vectors())
    return "\n".join(lines + ["#endif", ""]).encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    options = parser.parse_args()
    data = generate()
    from dpck_tools.ref.verify_header import headers_match

    if OUTPUT.is_file() and headers_match(OUTPUT.read_text(encoding="utf-8"), data.decode("utf-8")):
        return
    if options.check:
        sys.exit("M2 grid golden vectors require regeneration")
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_bytes(data)


if __name__ == "__main__":
    main()
