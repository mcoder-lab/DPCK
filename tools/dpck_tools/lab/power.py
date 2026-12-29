# SPDX-License-Identifier: Apache-2.0
"""Closed-loop Boost, bidirectional and half-bridge LLC virtual experiments."""

import argparse
import csv
from itertools import product
import json
import math
from pathlib import Path
from tempfile import TemporaryDirectory

from .runner import _run, build_probe

DEFAULTS = {
    "boost": dict(vin=24, ref=48, load=12, l_uh=330, c_uf=470, dcr=.06, kp=.6, ki=120),
    "bidir": dict(vin=400, ref=10, lv=48, l_uh=400, dcr=.06, kp=1.5, ki=1200),
    "llc": dict(vin=400, ref=48, load=6, l_uh=40, cr_nf=63, dcr=.1, turns=4, lm_uh=160,
                tau_ms=.4, kp=2500, ki=600000),
}


def defaults(kind):
    return dict(**DEFAULTS[kind], sag_pct=5, tol_pct=5 if kind == "llc" else 10,
                limit_pct=15, **({} if kind == "bidir" else dict(load_pct=25)))


def validate(kind, p):
    if set(p) != set(defaults(kind)):
        raise ValueError(f"Unknown or missing parameters for {kind}")
    if not all(math.isfinite(x) and 0 <= x <= 1e6 for x in p.values()):
        raise ValueError("Require finite values between 0 and 1e6")
    if min(p["kp"], p["ki"], p["ref"], p["vin"]) <= 0 or p["sag_pct"] >= 100 or p["limit_pct"] <= 0:
        raise ValueError("Require positive gains, reference, input and limit with sag < 100%")
    if p["tol_pct"] > 30 or p["dcr"] > 2 or p.get("load_pct", 0) > 200:
        raise ValueError("Require tolerance ≤ 30%, DCR ≤ 2 Ω, load increase ≤ 200%")
    if not 5 <= p["l_uh"] <= 10000 or not 1 <= p.get("load", 1) <= 100:
        raise ValueError("Require 5–10000 µH and 1–100 Ω")
    if kind == "boost":
        if not (10 <= p["vin"] <= 40 and p["vin"] < p["ref"] < 65 and
                50 <= p["l_uh"] and 50 <= p["c_uf"] <= 10000):
            raise ValueError("Boost requires 10–40 V input, Vin < ref < 65 V and L, C ≥ 50 µH, 50 µF")
        if p["vin"]**2 <= 4*p["dcr"]*p["ref"]**2/p["load"]:
            raise ValueError("No real Boost equilibrium")
    elif kind == "bidir":
        if not (300 <= p["vin"] < 460 and 36 <= p["lv"] < 62 and p["lv"]*p["ref"] <= 1200
                and p["ref"] <= 30 and p["l_uh"] >= 50):
            raise ValueError("Check HV/LV, L ≥ 50 µH and command ≤ 30 A / 1200 W")
    elif not (340 <= p["vin"] <= 430 and 20 <= p["ref"] < 60 and 1 <= p["turns"] <= 30 and
              1 <= p["cr_nf"] <= 2000 and 10 <= p["lm_uh"] <= 10000 and .05 <= p["tau_ms"] <= 10):
        raise ValueError("Check LLC bus (340–430 V), output (20–60 V), tank, ratio or envelope time")


def _batch(exe, kind, p, grid, trace=False):
    lines = [f"{list(DEFAULTS).index(kind)} {len(grid)} {int(trace)}"]
    for kp, ki, l, side in grid:
        values = (p["vin"], p["ref"], p.get("load", p.get("lv")), p["l_uh"]*l*1e-6,
                  (p["c_uf"]*1e-6 if kind == "boost" else p.get("cr_nf", 1)*1e-9)*side,
                  p["dcr"]*(side if kind == "bidir" else 1), p["sag_pct"]/100, p.get("load_pct", 0)/100,
                  p.get("turns", 1), p.get("lm_uh", 1)*1e-6, p.get("tau_ms", 1)*.001, kp, ki)
        lines.append(" ".join(map(str, values)))
    return _run([exe], "\n".join(lines)+"\n").splitlines()


def run(kind, p, *, tune=True, generator=None, exe=None):
    validate(kind, p)
    if exe is None:
        with TemporaryDirectory(prefix="dpck-power-") as work:
            return run(kind, p, tune=tune, exe=build_probe(work, generator, power=True))
    window = 2500 if kind == "boost" else 1000
    dt = 50/window
    def levels(value):
        return sorted({1-value, 1., 1+value})
    factors = levels(.3 if tune else 0)
    gains = [(p["kp"]*a, p["ki"]*b) for a, b in product(factors, repeat=2)
             if p["kp"]*a <= 1e6 and p["ki"]*b <= 1e6]
    parts = levels(p["tol_pct"]/100)
    other = [1.] if kind == "bidir" and not p["dcr"] else parts
    grid = [(kp, ki, l, c) for (kp, ki), l, c in product(gains, parts, other)]
    records = []
    raw = _batch(exe, kind, p, grid)
    for (kp, ki, l, c), line in zip(grid, raw, strict=True):
        stop, faults, clips, peak, amps, avg, tail, *bad = line.split(",")
        stop, faults, clips = map(int, (stop, faults, clips))
        peak, amps, avg, tail = map(float, (peak, amps, avg, tail))
        if not all(math.isfinite(x) and x >= 0 for x in (peak, amps, avg, tail)) or len(bad) != 3:
            raise ValueError("Invalid host metrics")
        times = [(int(n)+1)*dt if int(n) else 0. for n in bad]
        failure = ("fault" if faults else "cutoff" if stop else "limit" if clips else
                   "unsettled" if tail > 1 else "peak" if peak > p["limit_pct"] else "")
        records.append(dict(kp=kp, ki=ki, l_factor=l, secondary_factor=c, peak_pct=peak, peak_a=amps,
                            mean_abs_pct=avg, tail_pct=tail, recovery_ms=-1. if stop or tail > 1 else max(times[1:]),
                            clips=clips, faults=faults, stop=stop, failure=failure))
    designs = []
    for kp, ki in gains:
        rows = [r for r in records if r["kp"] == kp and r["ki"] == ki]
        failed = sum(bool(r["failure"]) for r in rows)
        worst = {k: max(r[k] for r in rows) for k in ("peak_pct", "mean_abs_pct", "recovery_ms", "peak_a")}
        if any(r["recovery_ms"] < 0 for r in rows):
            worst["recovery_ms"] = -1.
        score = None if failed else ((worst["peak_pct"] + worst["mean_abs_pct"])/p["limit_pct"]
                                     + worst["recovery_ms"]/50)
        designs.append(dict(kp=kp, ki=ki, failed=failed, score=score, **worst))
    feasible = [d for d in designs if not d["failed"]]
    report = dict(schema=1, topology=kind, settings=p, tune=tune, fs_hz=round(1000/dt), window_ms=50,
                  designs=designs, winner=None, cases=records, traces={})
    if feasible:
        best = report["winner"] = min(feasible, key=lambda x: x["score"])
        group = [k for k, g in enumerate(grid) if g[:2] == (best["kp"], best["ki"])]
        nominal = next(k for k in group if grid[k][2:] == (1, 1))
        worst = max(group, key=lambda k: records[k]["peak_pct"])
        for name, k in (("nominal", nominal), ("peak", worst)):
            out = _batch(exe, kind, p, [grid[k]], True)
            if out[-1] != raw[k] or len(out) != 3*window+1:
                raise ValueError("Trace replay mismatch")
            points = []
            for n, line in enumerate(out[:-1]):
                idx, phase, *vals = line.split(",")
                values = list(map(float, vals))
                if idx != f"@{n}" or int(phase) != n//window or not all(map(math.isfinite, values)):
                    raise ValueError("Invalid power trace")
                points.append(dict(time_ms=dt*(n+1), phase=int(phase), vin_v=values[0], target=values[1],
                                   reference=values[2], vout_v=values[3], current_a=values[4], command=values[5]))
            report["traces"][name] = points
            report[name+"_case"] = k
    return report


def header(report):
    """The optimized loop only. Keep protection and the other loops application-specific."""
    kind = report["topology"]
    d = report["winner"]
    loop, lo, hi = {"boost": ("outer", 0, 20), "bidir": ("i_pi", -350, 350),
                    "llc": ("voltage", 0, 60000)}[kind]
    guard = "DPCK_LAB_" + kind.upper() + "_PI_H"
    values = (d["kp"], d["ki"], 1/report["fs_hz"], lo, hi)
    fields = ", ".join(f"{x:.16e}f" for x in values)
    return (f"/* SPDX-License-Identifier: Apache-2.0 */\n"
            f"/* Host model only. Review {kind} {loop}, sample time and limits before integration. */\n"
            f"#ifndef {guard}\n#define {guard}\n"
            '#include "L2/ctrl/controller/dpc_pi_f32.h"\n'
            f"static const dpc_pi_cfg_f32_t dpck_lab_{kind}_{loop} = {{ {fields} }};\n#endif\n")


def save(report, path):
    path = Path(path)
    path.mkdir(parents=True, exist_ok=False)
    if report["winner"]:
        (path/"power_pi.h").write_text(header(report), encoding="utf-8")
    doc = dict(report)
    for name, rows in dict(cases=doc.pop("cases"), **doc.pop("traces")).items():
        with (path / f"{name}.csv").open("w", encoding="utf-8", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=rows[0])
            writer.writeheader()
            writer.writerows(rows)
    (path/"report.json").write_text(json.dumps(doc, allow_nan=False, indent=2)+"\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    choices = parser.add_subparsers(dest="kind", required=True)
    for name in DEFAULTS:
        desc = {"boost": "Boost voltage loop, ref in V", "bidir": "Current reversal, ref in A and lv in V",
                "llc": "Half-bridge LLC, ref in V and turns = Np/Ns"}[name]
        group = choices.add_parser(name, description=desc + ". Load and dcr in ohms, vin in V.")
        group.add_argument("--out", type=Path, required=True)
        group.add_argument("--generator")
        group.add_argument("--check", action="store_true", help="Use only the supplied PI gains")
        for key, value in defaults(name).items():
            group.add_argument("--"+key.replace("_", "-"), type=float, default=value, help=f"default {value}")
    args = parser.parse_args()
    try:
        p = {k: getattr(args, k) for k in defaults(args.kind)}
        report = run(args.kind, p, tune=not args.check, generator=args.generator)
        save(report, args.out)
    except (ValueError, RuntimeError, OSError) as exc:
        parser.error(str(exc))
    print(args.kind, len(report["cases"]), "cases", report["winner"] or "No feasible PI")
    return 0 if report["winner"] else 2


if __name__ == "__main__":
    raise SystemExit(main())
