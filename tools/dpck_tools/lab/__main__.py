# SPDX-License-Identifier: Apache-2.0
"""Run from the repository with PYTHONPATH=tools."""

import argparse
from dataclasses import fields
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description="Offline Buck voltage loop, SI units except L (uH), C (uF), time (ms)")
    try:
        from .study import Buck, analyze, save
        from .stress import Stress
        from .robust import Robust
    except ImportError as exc:
        parser.error(f"{exc}. Install tools/requirements-lab.txt")
    parser.add_argument("--mode", choices=("tune", "check", "reference"), default="tune")
    parser.add_argument("--out", type=Path, required=True, help="New output directory")
    parser.add_argument("--generator", help="Host CMake generator")
    for field in fields(Buck):
        parser.add_argument("--" + field.name.replace("_", "-"), type=float, default=field.default,
                            help=f"default {field.default}")
    group = parser.add_argument_group("Transient screening (load and sag in %, delay in PWM samples)")
    group.add_argument("--stress", action="store_true", help="Screen step finalists against line/load, ADC, PWM and tolerances")
    for field in fields(Stress):
        group.add_argument("--" + field.name.replace("_", "-"), type=field.type, default=None,
                           help=f"default {field.default}")
    advanced = parser.add_argument_group("Nonideal screening, loop margins and objective weights")
    advanced.add_argument("--robust", action="store_true", help="Include --stress and rank feasible Pareto designs")
    for field in fields(Robust):
        advanced.add_argument("--" + field.name.replace("_", "-"), type=field.type, default=None,
                              help=f"default {field.default}")
    args = parser.parse_args()
    args.stress = args.stress or args.robust
    options = {f.name: getattr(args, f.name) for f in fields(Robust) if getattr(args, f.name) is not None}
    if options and not args.robust:
        parser.error("Robust settings require --robust")
    settings = {f.name: getattr(args, f.name) for f in fields(Stress) if getattr(args, f.name) is not None}
    if settings and not args.stress:
        parser.error("Transient settings require --stress")
    if args.out.exists():
        parser.error("Choose a new output directory")
    try:
        p = Buck(**{f.name: getattr(args, f.name) for f in fields(Buck)})
        result = analyze(p, args.mode, generator=args.generator, stress=Stress(**settings) if args.stress else None,
                         robust=Robust(**options) if args.robust else None)
        save(result, args.out)
    except (ValueError, RuntimeError, ArithmeticError, OSError, subprocess.SubprocessError) as exc:
        parser.error(str(exc))
    summary = result[0]
    print(f"{summary['pole_cases']} pole cases, {summary['c_steps']} C steps. Report: {args.out / 'report.json'}")
    if args.stress:
        print(f"{len(summary['stress']['rows'])} stress cases, {summary['accepted']} accepted designs")
    if summary["winner"]:
        item = summary["designs"][summary["winner"] - 1]
        print(f"{item['kind']} at {item['actual_fc']:.2f} Hz, {item['actual_pm']:.2f} deg; "
              f"worst settling {item['worst_ms']:.3f} ms, overshoot {item['worst_overshoot']:.3f}%")
        if args.stress:
            print(f"Worst transient {item['peak_pct']:.3f}% of Vout, recovery {item['recovery_ms']:.3f} ms")
        if args.robust:
            print(f"Worst margins: GM {item['gm_db']} dB, PM {item['pm_deg']:.2f} deg, "
                  f"delay {item['delay_ticks']:.3f} samples, Ms {item['ms']:.3f}")
    elif args.mode != "reference":
        print("No feasible design:", summary["rejected"])
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
