# SPDX-License-Identifier: Apache-2.0
"""Generate portable C golden vectors for native, QEMU and target PI tests."""

import argparse
from pathlib import Path
import random
import sys

from dpck_tools.ref.L2.ctrl.controller.pi import Config, samples

ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "test/golden/L2/ctrl/controller/dpc_pi_cases.h"


def cfloat(value):
    mantissa, separator, exponent = f"{value:.9g}".partition("e")
    if "." not in mantissa:
        mantissa += ".0"
    return mantissa + (separator + exponent if separator else "") + "f"


def generate():
    rng = random.Random(57077)
    cases = [
        (Config(0.5, 2.0, 0.125, -1.0, 1.0),
         [0.5, 0.5, 4.0, 4.0, 0.0, -0.5, -4.0, -4.0, -0.5, 0.0]),
        (Config(0.25, 1.0, 0.125, 0.25, 0.875),
         [0.125, 0.125, -0.5, 0.0, 0.25, 1.0, 4.0, 0.0]),
        (Config(0.25, 1.0, 0.125, -0.875, -0.25),
         [-0.125, -0.125, 0.5, 0.0, -0.25, -1.0, -4.0, 0.0]),
        (Config(0.0, 1.0, 0.125, -1.0, 1.0), [1.0] * 10 + [-1.0] * 20),
        (Config(0.375, 0.875, 0.0625, -0.75, 1.0),
         [rng.randint(-128, 127) / 64.0 for _ in range(64)]),
    ]
    lines = [
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/* 由 python -m dpck_tools.golden.pi 生成。 */",
        "#ifndef DPC_PI_CASES_H", "#define DPC_PI_CASES_H", "",
        '#include "L2/ctrl/controller/dpc_pi_f32.h"', "",
        "typedef struct", "{", "    dpc_f32_t err;", "    dpc_f32_t output;",
        "    dpc_f32_t integral;", "    uint32_t saturated;", "} dpc_test_pi_sample_t;", "",
        "typedef struct", "{", "    dpc_pi_cfg_f32_t config;",
        "    const dpc_test_pi_sample_t *samples;", "    uint32_t count;",
        "} dpc_test_pi_case_t;", "",
    ]
    for index, (config, errors) in enumerate(cases):
        lines.extend([f"static const dpc_test_pi_sample_t dpc_test_pi_samples_{index}[] = {{"])
        for error, (out, integral, sat) in zip(errors, samples(config, errors), strict=True):
            fields = [cfloat(error), cfloat(out), cfloat(integral), f"{sat}u"]
            lines.append("    {" + ", ".join(fields) + "},")
        lines.extend(["};", ""])
    lines.append("static const dpc_test_pi_case_t dpc_test_pi_cases[] = {")
    for index, (config, errors) in enumerate(cases):
        coeff = ", ".join(cfloat(value) for value in vars(config).values())
        lines.append(f"    {{{{{coeff}}}, dpc_test_pi_samples_{index}, {len(errors)}u}},")
    lines.extend(["};", "", "#endif", ""])
    return "\n".join(lines).encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    content = generate()
    if OUTPUT.is_file() and OUTPUT.read_bytes() == content:
        return
    if args.check:
        sys.exit("PI golden vectors require regeneration")
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_bytes(content)


if __name__ == "__main__":
    main()
