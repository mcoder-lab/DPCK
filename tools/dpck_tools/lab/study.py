# SPDX-License-Identifier: Apache-2.0
"""Buck analysis and bounded grid tuning. No target code runs the search."""

from collections import Counter
import csv
from dataclasses import asdict
import json
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

from .buck import Buck, plants, radii, synthesize
from .runner import build_probe, steps
from .stress import Experiment, Stress, assess, review
from .robust import Spectrum, rank
from ..debug.protocol import FraPoint
from ..debug.synthesis import design_from_plant
from ..design import format_c_struct


def _reference():
    # Frozen C FRA samples from 8535d43 (100 kHz, forward Euler, post-update).
    # Re-synthesize rather than fitting these designs to the new nominal model.
    points = [FraPoint(2000, 39.68979263305664, -44.359554290771484),
              FraPoint(4000, 27.961702346801758, -158.92703247070312)]
    for kind, fc in (("type2", 2000), ("type3", 2000), ("type3", 4000)):
        cfg, _, _ = design_from_plant(points, kind, fc, 100000, 55)
        yield dict(kind=kind, fc=fc, pm=55, controller=cfg)


def _candidates(nominal, p, mode):
    if mode == "reference":
        yield from _reference()
        return
    if mode == "tune":
        frequencies = [p.fc * i / 8 for i in range(1, 9)]
        margins = sorted({p.pm, min(85., p.pm + 10), min(85., p.pm + 15), min(85., p.pm + 25)})
    else:
        frequencies, margins = [p.fc], [p.pm]
    for fc in frequencies:
        for pm in margins:
            if pm < p.pm:
                continue
            for kind in ("matched", "type2", "type3"):
                item = dict(kind=kind, fc=fc, pm=pm)
                try:
                    cfg, actual_fc, actual_pm = synthesize(nominal, p, kind, fc, pm)
                    item.update(controller=cfg, actual_fc=actual_fc, actual_pm=actual_pm)
                except ValueError as exc:
                    item["reason"] = str(exc)
                yield item


def _measure(exe, p, grid, item, reference):
    cfg = item["controller"]
    rows, cases = [], []
    for delay in ((0, 1, 2) if reference else (1, 2)):
        for q, rho in zip(grid, radii(grid, cfg, delay)):
            rows.append(dict(design=item["id"], method=q.method, delay_samples=delay,
                             vin_v=q.vin, load_ohm=q.load, l_factor=q.l_factor, c_factor=q.c_factor,
                             max_pole_modulus=float(rho)))
            if delay:
                cases.append((q, delay))
    item["rho"] = max(row["max_pole_modulus"] for row in rows)
    item["unstable"] = sum(row["max_pole_modulus"] >= 1 for row in rows)
    if item["rho"] >= 1 - 1e-8 and not reference:
        item["reason"] = "Pole outside or near unit circle"
        return rows
    samples = steps(exe, p, cfg, cases)
    for row, sample in zip(rows[-len(samples):], samples):
        row.update(sample)
    bad = sum(r["settle_2pct_ms"] < 0 or r["clipped_samples"] > 0 for r in samples)
    peak = max(r["overshoot_pct"] for r in samples)
    slow = max(r["settle_2pct_ms"] for r in samples)
    item.update(step_count=len(samples), failed_steps=bad, worst_overshoot=peak, worst_ms=slow)
    if reference:
        item["reason"] = "Reference only"
    elif bad:
        item["reason"] = "Clipping, cutoff or unsettled"
    elif peak > p.overshoot:
        item["reason"] = "Overshoot limit"
    elif slow > p.settle_ms:
        item["reason"] = "Settling time limit"
    return rows


def analyze(p, mode="tune", *, generator=None, progress=None, cancel=None, stress=None, robust=None):
    if robust and stress is None:
        stress = Stress()
    if mode not in ("tune", "check", "reference"):
        raise ValueError("Unknown Buck mode")
    if mode == "reference" and (p != Buck() or stress is not None):
        raise ValueError("The archived Buck reference uses fixed default parameters")
    grid = list(plants(p))
    nominal = next(q for q in grid if q.method == "ZOH" and q.vin == p.vin
                   and q.load == p.load and q.l_factor == q.c_factor == 1)
    designs, rows, trace = [], [], []
    experiment = Experiment(p, stress, robust) if stress else None
    if robust:
        spectrum = Spectrum(experiment)
        analysis = dict(settings=asdict(robust), margins=[], bode=[], tradeoffs=[])
    if experiment:
        data = dict(settings=asdict(stress), window_ticks=experiment.ticks, adc_range_v=experiment.full,
                    cases_per_design=len(experiment.plan), rows=[], traces={}, shown={}, envelope=[])
    with TemporaryDirectory(prefix="dpck-buck-") as work:
        exe = build_probe(work, generator)
        for number, item in enumerate(_candidates(nominal, p, mode), 1):
            if cancel and cancel():
                raise InterruptedError("Cancelled")
            item["id"] = number
            if progress:
                progress(number, item["kind"], item["fc"])
            if "controller" in item:
                rows.extend(_measure(exe, p, grid, item, mode == "reference"))
            if experiment and "reason" not in item:
                assess(experiment, exe, item, data)
                if robust:
                    spectrum.screen(item, analysis)
            designs.append(item)
        valid = [item for item in designs if "reason" not in item]
        # In stress mode prioritize the worst transient excursion, then recovery.
        winner = min(valid, default=None, key=lambda x: (x.get("peak_pct", 0), x.get("recovery_ms", 0),
                                                         x["worst_ms"], x["worst_overshoot"],
                                                         len(x["controller"]["a"]), x["id"]))
        if robust:
            winner = rank(valid, p, stress, robust, analysis)
        if experiment:
            review(experiment, exe, designs, winner, data)
            if robust and data.get("inspected"):
                spectrum.plot(designs[data["inspected"]-1], analysis)
        if winner:
            steps(exe, p, winner["controller"], [(nominal, 1)], trace)
            corner = max((r for r in rows if r["design"] == winner["id"]), key=lambda r: r["overshoot_pct"])
            winner["peak_case"] = {k: corner[k] for k in ("method", "delay_samples", "vin_v", "load_ohm",
                                                          "l_factor", "c_factor")}
            q = next(q for q in grid if all(getattr(q, k) == corner[key] for k, key in (
                ("method", "method"), ("vin", "vin_v"), ("load", "load_ohm"),
                ("l_factor", "l_factor"), ("c_factor", "c_factor"))))
            worst = []
            steps(exe, p, winner["controller"], [(q, corner["delay_samples"])], worst)
            if len(trace) != round(.1 * p.fs) or len(worst) != len(trace):
                raise ValueError("Incomplete C trace")
            for point, other in zip(trace, worst):
                point.update({f"corner_{k}": other[k] for k in ("vout_v", "duty", "delta_a")})
    summary = dict(schema=1, mode=mode, parameters=asdict(p), winner=winner["id"] if winner else None,
                   nominal_delta=_nominal_config(p, winner) if winner else None,
                   accepted=len(valid), pole_cases=len(rows),
                   c_steps=sum("stop_sample" in r for r in rows),
                   rejected=dict(Counter(d["reason"] for d in designs if "reason" in d)), designs=designs)
    if experiment:
        summary.update(schema=2, stress=data)
    if robust:
        summary.update(schema=3, robust=analysis)
    return summary, rows, trace


def _nominal_config(p, item):
    """The step probe controls *incremental* duty around the equilibrium."""
    bias = np.float32(p.vout * (1 + p.dcr / p.load) / p.vin)
    cfg = dict(item["controller"], out_min=float(-bias), out_max=float(np.float32(.95) - bias))
    return dict(bias=float(bias), controller=cfg)


def header(config):
    bias, cfg = config["bias"], config["controller"]
    name = "2p2z" if len(cfg["a"]) == 2 else "3p3z"
    return ("/* SPDX-License-Identifier: Apache-2.0 */\n"
            "/* Offline nominal Buck. Use voltage error in V, add bias to the returned delta duty.\n"
            " * Recompute bias and limits if the operating point changes. No hardware validation. */\n"
            "#ifndef DPCK_BUCK_LAB_H\n#define DPCK_BUCK_LAB_H\n"
            f'#include "L2/ctrl/controller/dpc_{name}_f32.h"\n'
            f"static const float buck_duty_bias = {float(bias):.8e}f;\n"
            + format_c_struct("buck_delta_cfg", cfg) + "#endif\n")


def save(result, path):
    summary, rows, trace = result
    path = Path(path)
    # Refuse to overwrite a previous run or leave a stale winner on failure.
    path.mkdir(parents=True, exist_ok=False)
    outputs = {"cases": rows, "step": trace}
    if "stress" in summary:
        stress = dict(summary["stress"])
        outputs["stress"] = stress.pop("rows")
        outputs["tolerance"] = stress["envelope"]
        for name, samples in stress.pop("traces").items():
            outputs[f"stress-{name}"] = samples
        summary = dict(summary, stress=stress)
    if "robust" in summary:
        analysis = dict(summary["robust"])
        for name in ("bode", "margins", "tradeoffs"):
            outputs[name] = analysis.pop(name)
        summary = dict(summary, robust=analysis)
    for name, records in outputs.items():
        if records:
            with (path / f"{name}.csv").open("w", encoding="utf-8", newline="") as f:
                columns = dict.fromkeys(key for row in records for key in row)
                out = csv.DictWriter(f, fieldnames=list(columns))
                out.writeheader()
                out.writerows(records)
    if summary["winner"]:
        (path / "buck_lab.h").write_text(header(summary["nominal_delta"]), encoding="utf-8")
    (path / "report.json").write_text(json.dumps(summary, allow_nan=False, indent=2) + "\n", encoding="utf-8")
