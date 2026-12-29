# SPDX-License-Identifier: Apache-2.0
"""Replay 8535d43 and verify robust tuning against an independent closed-loop polynomial."""

import argparse
import csv
import itertools
import json
from pathlib import Path
import sys
import tempfile

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from dpck_tools.lab.study import Buck, analyze, save  # noqa: E402


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def reference_radius(case, controller):
    # Independent of the lab's scaling/squaring and state-space implementation.
    v, r = case["vin_v"], case["load_ohm"]
    di, dv = 1e-5 / (47e-6 * case["l_factor"]), 1e-5 / (100e-6 * case["c_factor"])
    a = np.array([[-.15*di, -di], [dv, -dv/r]])
    b = np.array([v*di, 0.])
    if case["method"] == "Euler":
        f, g = np.eye(2) + a, b
    else:
        eig, vec = np.linalg.eig(a)
        f = np.real_if_close((vec * np.exp(eig)) @ np.linalg.inv(vec))
        g = np.linalg.solve(a, (f - np.eye(2)) @ b)
    den = [1., -np.trace(f), np.linalg.det(f)]
    num = [g[1], f[1, 0]*g[0] - f[0, 0]*g[1], 0.]
    loop_den = np.convolve(den, [1., *controller["a"]])
    char = np.polyadd(np.r_[loop_den, np.zeros(case["delay_samples"])], np.convolve(num, controller["b"]))
    return max(abs(np.roots(char)))


def check_grid(records, cfg, delays):
    fields = ("method", "delay_samples", "vin_v", "load_ohm", "l_factor", "c_factor")
    expected = set(itertools.product(("Euler", "ZOH"), delays, (40, 48, 56), (1.5, 2., 3.),
                                     (.8, 1., 1.2), (.8, 1., 1.2)))
    for r in records:
        key = tuple(r[f] for f in fields)
        require(key in expected, f"Unexpected/duplicate grid point {key}")
        expected.remove(key)
        require(abs(r["max_pole_modulus"] - reference_radius(r, cfg)) < 1e-8, f"Pole mismatch {key}")
        require(("stop_sample" in r) == (r["delay_samples"] != 0), f"Wrong step delay {key}")
    require(not expected, f"Missing {len(expected)} grid points")


def replay(result):
    summary, rows, _ = result
    require((summary["pole_cases"], summary["c_steps"]) == (1458, 972), "Reference matrix incomplete")
    require(len(summary["designs"]) == 3 and summary["winner"] is None, "Invalid reference mode")
    for design, outside in zip(summary["designs"], ([34, 39, 44, 3, 7, 12], [34, 39, 44, 3, 7, 12],
                                                     [0, 0, 1, 0, 0, 0])):
        part = [r for r in rows if r["design"] == design["id"]]
        check_grid(part, design["controller"], (0, 1, 2))
        counts = [sum(r["max_pole_modulus"] > 1 for r in part if r["method"] == m and r["delay_samples"] == d)
                  for m in ("Euler", "ZOH") for d in (0, 1, 2)]
        require(counts == outside, f"Changed reference pole counts {counts}")
    measured = [r for r in rows if r["delay_samples"]]
    require(sum(r["stop_sample"] > 0 for r in measured) == 199, "Unexpected growth cutoff count")
    require(not any(r["clipped_samples"] for r in measured), "Unexpected clipping")
    slow = [r for r in measured if r["settle_2pct_ms"] < 0 and r["max_pole_modulus"] < 1]
    require(len(slow) == 2 and {r["design"] for r in slow} == {1, 2}, "Lost slow-convergence counterexample")
    for r in slow:
        require((r["vin_v"], r["load_ohm"], r["l_factor"], r["c_factor"], r["method"], r["delay_samples"])
                == (48, 2, 1.2, 1., "Euler", 1) and 6 < r["tail_max_error_mv"] < 7, "Wrong slow corner")
    require(sum(r["settle_2pct_ms"] >= 0 for r in measured) == 765, "Changed reference settling count")
    nominal = next(r for r in measured if r["design"] == 1 and r["method"] == "Euler"
                   and r["delay_samples"] == 1 and r["l_factor"] == r["c_factor"] == 1
                   and r["load_ohm"] == 2 and r["vin_v"] == 48)
    require(abs(nominal["overshoot_pct"] - 33.70) < .1 and abs(nominal["settle_2pct_ms"] - 80.60) < .2,
            "Nominal 2P2Z response drift")


def tune(result):
    summary, rows, trace = result
    require(summary["winner"] and len(summary["designs"]) == 96, "Missing default search or winner")
    item = summary["designs"][summary["winner"] - 1]
    require(abs(item["actual_fc"] - 500) < .1 and abs(item["actual_pm"] - 70) < .05, "Default tuning drift")
    part = [r for r in rows if r["design"] == item["id"]]
    check_grid(part, item["controller"], (1, 2))
    for r in part:
        require(r["max_pole_modulus"] < .99 and 0 < r["settle_2pct_ms"] <= 1.1
                and 0 <= r["overshoot_pct"] < 5.5 and not (r["stop_sample"] or r["clipped_samples"])
                and 0 <= r["tail_max_error_mv"] <= 2, f"Invalid recommendation {r}")
    require(len(trace) == 10000 and abs(trace[-1]["vout_v"] - 12.1) < .002, "Invalid C trace")
    require(all(0 <= sample[k] <= .95 for sample in trace for k in ("duty", "corner_duty")), "Trace out of range")
    peak = 1000 * (max(s["corner_vout_v"] for s in trace) - 12.1)
    require(abs(peak - item["worst_overshoot"]) < 1e-5, "Worst case trace mismatch")
    delta = summary["nominal_delta"]
    require(delta["controller"]["out_min"] == -delta["bias"] and
            abs(delta["controller"]["out_max"] + delta["bias"] - .95) < 1e-7, "Wrong nominal duty limits")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator")
    args = parser.parse_args()
    for mode, verify in (("reference", replay), ("tune", tune)):
        result = analyze(Buck(), mode, generator=args.generator)
        verify(result)
        with tempfile.TemporaryDirectory() as tmp:
            dst = Path(tmp) / mode
            save(result, dst)
            summary = json.loads((dst / "report.json").read_text(encoding="utf-8"))
            with (dst / "cases.csv").open(encoding="utf-8") as f:
                require(sum(1 for _ in csv.DictReader(f)) == summary["pole_cases"], "Wrong CSV row count")
            for name in ("step.csv", "buck_lab.h"):
                require((dst / name).is_file() == (mode == "tune"), f"Unexpected export state: {name}")
        print(f"Buck {mode}: {summary['pole_cases']} poles, {summary['c_steps']} step tests passed")


if __name__ == "__main__":
    main()
