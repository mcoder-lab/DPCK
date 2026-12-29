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
    except ImportError as exc:
        parser.error(f"{exc}. Install tools/requirements-lab.txt")
    parser.add_argument("--mode", choices=("tune", "check", "reference"), default="tune")
    parser.add_argument("--out", type=Path, required=True, help="New output directory")
    parser.add_argument("--generator", help="Host CMake generator")
    for field in fields(Buck):
        parser.add_argument("--" + field.name.replace("_", "-"), type=float, default=field.default,
                            help=f"default {field.default}")
    args = parser.parse_args()
    if args.out.exists():
        parser.error("Choose a new output directory")
    try:
        p = Buck(**{f.name: getattr(args, f.name) for f in fields(Buck)})
        result = analyze(p, args.mode, generator=args.generator)
        save(result, args.out)
    except (ValueError, RuntimeError, ArithmeticError, OSError, subprocess.SubprocessError) as exc:
        parser.error(str(exc))
    summary = result[0]
    print(f"{summary['pole_cases']} pole cases, {summary['c_steps']} C steps. Report: {args.out / 'report.json'}")
    if summary["winner"]:
        item = summary["designs"][summary["winner"] - 1]
        print(f"{item['kind']} at {item['actual_fc']:.2f} Hz, {item['actual_pm']:.2f} deg; "
              f"worst settling {item['worst_ms']:.3f} ms, overshoot {item['worst_overshoot']:.3f}%")
    elif args.mode != "reference":
        print("No feasible design:", summary["rejected"])
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
