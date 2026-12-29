# SPDX-License-Identifier: Apache-2.0
"""Run the host accuracy probe and save a complete, compiler-tagged report."""

from fractions import Fraction
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import sys


COUNTS = {
    "irregular_knot": 65536,
    "irregular_segments": 256 * 1024,
    "cached_parity": 256 * 1024,
    "knot_walk": 3 * 2 * 2 * 254 * 3 * 2,
    "decimal_intervals": 128 * 2 * (4096 + 17),
    "midpoint_reversals": 128 * 2 * 16,
    "grid_nodes_and_clamps": sum(n + 1 for n in range(2, 65)) ** 2,
    "moving_average": 64 * 16384,
    "hpf_decay": 2 * 2 * 1024 * 2 * 64,
    "hpf_ripple": 2 * 2 * 131072,
    "rms_recovery": 64 * 2048,
    "window_crest": 64 * 4096,
    "ac_block": 64 * 1024,
    "dc_ripple": 250000,
    "energy_reversal": 2000000,
    "energy_split": 2 * 1000000 * 3,
    "energy_budget": 3,
    "energy_precise": 3,
}


def energy_budget(row):
    """Separate timebase, product, accumulation and readout errors using exact dyadic inputs."""
    rounds = 1_000_000
    if row["rounds"] != rounds or row["precision"] not in ("f32", "f64"):
        raise ValueError("unexpected energy budget configuration")
    fmt = "f" if row["precision"] == "f32" else "d"

    def rounded(value):
        # The binary32 products and net in this fixture fit exactly in binary64 before rounding.
        return Fraction(struct.unpack(fmt, struct.pack(fmt, float(value)))[0])

    def measured(name):
        value = row[name]
        if type(value) not in (float, int) or not math.isfinite(value) or rounded(value) != value:
            raise ValueError(f"invalid {name} in energy budget")
        return Fraction(value)

    period = Fraction(1, 1000)
    ts = measured("ts")
    if ts != rounded(period):
        raise ValueError("unexpected energy sampling period")
    forward = measured("forward") - measured("forward_comp")
    reverse = measured("reverse") - measured("reverse_comp")
    net = measured("net")
    # The precise path targets the full product. Residual merging can still round.
    precise = row["case"] == "energy_precise"
    expected_forward = rounds * (1000 * ts if precise else rounded(1000 * ts))
    expected_reverse = rounds * (999 * ts if precise else rounded(999 * ts))
    tolerance = Fraction(0)
    if precise:
        tolerance = Fraction(1, 1000 if row["precision"] == "f32" else 10**12)
    expected_net = expected_forward - expected_reverse
    errors = [forward - expected_forward, reverse - expected_reverse, net - rounded(expected_net)]
    components = {
        "period": rounds * (ts - period),
        "product": expected_net - rounds * ts,
        "accumulation": (forward - reverse) - expected_net,
        "readout": net - (forward - reverse),
        "total": net - rounds * period,
    }
    return {"samples": len(errors), "max_abs_error": float(max(map(abs, errors))),
            "failures": sum(abs(error) > tolerance for error in errors),
            "errors_j": {key: float(value) for key, value in components.items()}}


def validate(rows, precision, omitted=()):
    optional = {"hpf_decay", "hpf_ripple", "dc_ripple", "energy_reversal", "energy_split", "energy_budget", "energy_precise",
                "rms_recovery", "window_crest", "ac_block"}
    if not set(omitted) <= optional:
        raise ValueError("cannot omit required numerical case")
    expected = set(COUNTS).difference(omitted)
    if len(rows) != len(expected) or {row["case"] for row in rows} != expected:
        raise ValueError("missing, duplicate or unexpected numerical case")
    for row in rows:
        name = row["case"]
        if name in ("energy_budget", "energy_precise"):
            for field, value in energy_budget(row).items():
                if row.get(field) != value:
                    raise ValueError(f"inconsistent energy budget: {field}")
        peak = row["max_abs_error"]
        if row["precision"] != precision or row["samples"] != COUNTS[name]:
            raise ValueError(f"{name}: wrong precision or incomplete sample count")
        if not math.isfinite(peak) or peak < 0 or not 0 <= row["failures"] <= COUNTS[name]:
            raise ValueError(f"{name}: invalid numerical results")


def run_probe(binary, precision, compiler, output, *omitted):
    path = Path(output)
    report = {"compiler": compiler, "precision": precision, "passed": False, "cases": []}
    try:
        proc = subprocess.run([binary], stdout=subprocess.PIPE, text=True, check=False)
        rows = [json.loads(line) for line in proc.stdout.splitlines()]
        for row in rows:
            if row["case"] in ("energy_budget", "energy_precise"):
                row.update(energy_budget(row))
        validate(rows, precision, omitted)
        report["cases"] = rows
        report["passed"] = proc.returncode == 0 and not any(row["failures"] for row in rows)
        for row in rows:
            print(f"{precision} {row['case']}: samples={row['samples']} "
                  f"max_abs_error={row['max_abs_error']:.9g} failures={row['failures']}")
    finally:
        # Replace any prior success even when the executable crashes or its output is incomplete.
        path.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        print(f"Report: {path}")
    return 0 if report["passed"] else 1


def summary(directory):
    lines = []
    budget = []
    compiler = None
    for precision in ("f32", "f64"):
        path = Path(directory) / f"numerics-{precision}.json"
        report = json.loads(path.read_text(encoding="utf-8"))
        rows = report["cases"]
        validate(rows, precision)
        if report["precision"] != precision or not report["passed"] or any(row["failures"] for row in rows):
            raise ValueError(f"{path}: failed precision checks")
        if not lines:
            compiler = report["compiler"]
            lines.extend([f"### DPCK numerical checks ({compiler})", "",
                          "| Precision | Case | Samples | Max absolute error | Failures |",
                          "|---|---|---:|---:|---:|"])
        elif report["compiler"] != compiler:
            raise ValueError("precision reports use different compilers")
        for row in rows:
            if row["case"] in ("energy_budget", "energy_precise"):
                parts = row["errors_j"]
                budget.append(f"| {precision} | {row['case']} | " + " | ".join(
                    f"{parts[key]:.9g}" for key in ("period", "product", "accumulation", "readout", "total")) + " |")
            lines.append(f"| {precision} | `{row['case']}` | {row['samples']:,} | "
                         f"{row['max_abs_error']:.9g} | {row['failures']} |")
    lines.extend(["", "### Signed net energy error (J), 1,000,000 pairs at 1 ms", "",
                  "| Precision | Case | Period | Product | Accumulation | Readout | Total |",
                  "|---|---|---:|---:|---:|---:|---:|", *budget])
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--summary":
        text = summary(sys.argv[2])
        print(text)
        if os.environ.get("GITHUB_STEP_SUMMARY"):
            with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as stream:
                stream.write(text)
    else:
        sys.exit(run_probe(*sys.argv[1:]))
