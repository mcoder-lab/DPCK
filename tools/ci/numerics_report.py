# SPDX-License-Identifier: Apache-2.0
"""Run the host accuracy probe and save a complete, compiler-tagged report."""

import json
import math
import os
from pathlib import Path
import subprocess
import sys


COUNTS = {
    "irregular_knot": 65536,
    "irregular_segments": 256 * 1024,
    "cached_parity": 256 * 1024,
    "decimal_intervals": 128 * 2 * (4096 + 17),
    "midpoint_reversals": 128 * 2 * 16,
    "grid_nodes_and_clamps": sum(n + 1 for n in range(2, 65)) ** 2,
    "moving_average": 64 * 16384,
    "rms_recovery": 64 * 2048,
    "window_crest": 64 * 4096,
    "ac_block": 64 * 1024,
    "dc_ripple": 250000,
    "energy_reversal": 2000000,
    "energy_split": 2 * 1000000 * 3,
}


def validate(rows, precision, omitted=()):
    optional = {"dc_ripple", "energy_reversal", "energy_split",
                "rms_recovery", "window_crest", "ac_block"}
    if not set(omitted) <= optional:
        raise ValueError("cannot omit required numerical case")
    expected = set(COUNTS).difference(omitted)
    if len(rows) != len(expected) or {row["case"] for row in rows} != expected:
        raise ValueError("missing, duplicate or unexpected numerical case")
    for row in rows:
        name = row["case"]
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
            lines.append(f"| {precision} | `{row['case']}` | {row['samples']:,} | "
                         f"{row['max_abs_error']:.9g} | {row['failures']} |")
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
