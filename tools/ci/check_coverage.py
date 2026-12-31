# SPDX-License-Identifier: Apache-2.0
"""Gate native f32 source-line and decision-branch coverage with GCC gcov."""

import argparse
import collections
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
OWN_DIRS = {"include", "src", "port"}


def merge(coverage, path, text):
    for line in text.splitlines():
        source = re.match(r"\s*-\s*:\s*0:Source:(.+)", line)
        if source:
            path = Path(source[1]).resolve()
            if not path.is_relative_to(ROOT):
                return
            relative = path.relative_to(ROOT)
            if relative.parts[0] not in OWN_DIRS or "_f64" in path.stem:
                return
        record = re.match(r"\s*([-\d*#=]+):\s*(\d+):", line)
        if record and record[1] != "-" and int(record[2]) > 0:
            current = int(record[2])
            hit = record[1].rstrip("*").isdigit() and int(record[1].rstrip("*")) > 0
            key = ("line", path, current)
            coverage[key] = coverage.get(key, False) or hit
        branch = re.match(r"branch\s+(\d+)\s+(taken\s+(\d+)|never executed)", line)
        if branch and "(throw)" not in line:
            key = ("branch", path, current, int(branch[1]))
            coverage[key] = coverage.get(key, False) or int(branch[3] or "0") > 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--gcov", default="gcov")
    parser.add_argument("--b4-details", action="store_true")
    parser.add_argument("--b5-details", action="store_true")
    parser.add_argument("--b6-details", action="store_true")
    parser.add_argument("--b7-details", action="store_true")
    args = parser.parse_args()
    build = args.build.resolve()
    coverage = {}
    notes = []
    for name in (
        "dpck", "dpck_l0_tests", "dpck_b2_tests", "dpck_b3_tests", "dpck_b4_tests", "dpck_b5_tests",
        "dpck_b6_tests", "dpck_b7_tests", "dpck_app_common_tests", "dpck_power_ext_tests",
        "dpck_energy_vienna_tests", "dpck_motor_ext_tests", "dpck_opt_suite_tests",
        "dpck_nonideal_sil_tests", "dpck_pi_tests", "dpck_m1_tests", "dpck_m1_sil",
        "dpck_m2_grid_tests", "dpck_m2_control_tests", "dpck_m2_pfc_tests",
        "dpck_m2_hall_tests", "dpck_m2_smo_tests", "dpck_m2_f64_tests",
        "dpck_m3_dab_tests", "dpck_m3_full_tests", "dpck_v21_psu_diag_tests",
    ):
        notes.extend(note for note in (build / f"CMakeFiles/{name}.dir").rglob("*.gcno")
                     if "_f64" not in note.name)
    if not notes:
        sys.exit("no .gcno files; build with DPC_COVERAGE=ON and run CTest first")
    for note in sorted(notes):
        with tempfile.TemporaryDirectory(prefix="dpck-gcov-") as temporary:
            subprocess.run([args.gcov, "-b", "-c", "-p", str(note)], cwd=temporary,
                           check=True, stdout=subprocess.DEVNULL)
            for details in Path(temporary).glob("*.gcov"):
                merge(coverage, details, details.read_text(encoding="utf-8", errors="replace"))

    groups = {
        "L0-L2": {key: covered for key, covered in coverage.items()
                  if "L3" not in key[1].relative_to(ROOT).parts},
        "L3": {key: covered for key, covered in coverage.items()
               if "L3" in key[1].relative_to(ROOT).parts},
    }
    if not groups["L0-L2"]:
        sys.exit("gcov reported no DPCK statements or branches")
    failed = False
    for group, entries in groups.items():
        if not entries:
            continue
        counts = collections.Counter(key[0] for key in entries)
        hit = collections.Counter(key[0] for key, covered in entries.items() if covered)
        if not counts["line"] or not counts["branch"]:
            sys.exit(f"gcov did not report both lines and branches for {group}")
        rates = {kind: hit[kind] / counts[kind] for kind in ("line", "branch")}
        for kind, rate in rates.items():
            print(f"{group} {kind}: {hit[kind]}/{counts[kind]} ({rate:.2%})")
        # D8 为 L0-L2 规定 95/90%，L3 规定 85% 行覆盖。
        group_failed = (rates["line"] < 0.95 or rates["branch"] < 0.90
                        if group == "L0-L2" else rates["line"] < 0.85)
        if group_failed:
            failed = True
            for key, covered in sorted(entries.items()):
                if not covered:
                    print(f"uncovered {key[0]}: {key[1].relative_to(ROOT)}:{key[2]}")
    if args.b4_details:
        b4_stems = (
            "dpc_pi", "dpc_pid", "dpc_2p2z", "dpc_3p3z", "dpc_pr",
            "dpc_notch", "dpc_ramp", "dpc_softstart", "dpc_sinegen",
            "dpc_scurve", "dpc_gainsched", "dpc_ff", "dpc_adrc",
            "dpc_repetitive", "dpc_deadbeat", "dpc_smc",
        )
        b4_totals = collections.Counter()
        b4_hits = collections.Counter()
        for stem in b4_stems:
            selected = {key: covered for key, covered in coverage.items()
                        if key[1].stem == stem + "_f32" and
                        key[1].relative_to(ROOT).parts[1:3] == ("L2", "ctrl")}
            if not selected:
                sys.exit(f"missing B4 module coverage: {stem}")
            counts = collections.Counter(key[0] for key in selected)
            hits = collections.Counter(key[0] for key, covered in selected.items() if covered)
            for kind in ("line", "branch"):
                if counts[kind] == 0:
                    sys.exit(f"no {kind} coverage for B4 module: {stem}")
                b4_totals[kind] += counts[kind]
                b4_hits[kind] += hits[kind]
                print(f"B4 {stem} {kind}: {hits[kind]}/{counts[kind]} "
                      f"({hits[kind]/counts[kind]:.2%})")
        for kind in ("line", "branch"):
            rate = b4_hits[kind] / b4_totals[kind]
            print(f"B4 touched {kind}: {b4_hits[kind]}/{b4_totals[kind]} ({rate:.2%})")
    if args.b5_details:
        b5_modules = ("adc_cal", "rms", "power", "zcd", "ntc", "energy", "thd",
                      "thresh", "fault", "i2t", "derate", "plausibility")
        b5_counts = collections.Counter()
        b5_hits = collections.Counter()
        for module in b5_modules:
            expected_stem = "dpc_fault" if module == "fault" else f"dpc_{module}_f32"
            selected = {key: covered for key, covered in coverage.items()
                        if key[1].stem == expected_stem and
                        key[1].relative_to(ROOT).parts[1:3] == ("L2", "pe")}
            if not selected:
                sys.exit(f"no B5 coverage: {module}")
            counts = collections.Counter(key[0] for key in selected)
            hits = collections.Counter(key[0] for key, covered in selected.items() if covered)
            for kind in ("line", "branch"):
                if not counts[kind]:
                    sys.exit(f"B5 {module} lacks {kind} coverage")
                b5_counts[kind] += counts[kind]
                b5_hits[kind] += hits[kind]
                print(f"B5 dpc_{module} {kind}: {hits[kind]}/{counts[kind]} "
                      f"({hits[kind]/counts[kind]:.2%})")
        for kind in ("line", "branch"):
            rate = b5_hits[kind] / b5_counts[kind]
            print(f"B5 touched {kind}: {b5_hits[kind]}/{b5_counts[kind]} ({rate:.2%})")
    if args.b6_details:
        stems = ("srf_pll", "sogi_pll", "ato", "smo", "flux", "fra", "sogi",
                 "dsogi_pll", "freqmeas", "dob", "ddsrf_pll", "sogi_fll",
                 "ekf", "luenberger", "relay_tune")
        b6_counts = collections.Counter()
        b6_hits = collections.Counter()
        for stem in stems:
            selected = {key: covered for key, covered in coverage.items()
                        if key[1].stem == "dpc_" + stem + "_f32" and
                        key[1].relative_to(ROOT).parts[1:3] == ("L2", "ctrl")}
            if not selected:
                sys.exit("missing B6 coverage: " + stem)
            counts = collections.Counter(key[0] for key in selected)
            hits = collections.Counter(key[0] for key, covered in selected.items() if covered)
            for kind in ("line", "branch"):
                if counts[kind] == 0:
                    sys.exit("B6 lacks " + kind + " coverage: " + stem)
                b6_counts[kind] += counts[kind]
                b6_hits[kind] += hits[kind]
                print(f"B6 dpc_{stem} {kind}: {hits[kind]}/{counts[kind]} "
                      f"({hits[kind]/counts[kind]:.2%})")
                minimum = 0.95 if kind == "line" else 0.90
                if hits[kind] / counts[kind] < minimum:
                    failed = True
                    print(f"B6 per-module gate FAILED: dpc_{stem} {kind} < {minimum:.0%}")
                    for key, was_hit in sorted(selected.items()):
                        if key[0] == kind and not was_hit:
                            print(f"uncovered {kind}: {key[1].relative_to(ROOT)}:{key[2]}")
        for kind in ("line", "branch"):
            print(f"B6 touched {kind}: {b6_hits[kind]}/{b6_counts[kind]} "
                  f"({b6_hits[kind]/b6_counts[kind]:.2%})")
    if args.b7_details:
        stems = ("svpwm", "deadtime_comp", "phase_shift", "phase_shift_eps",
                 "pfm", "interleave", "burst", "spwm", "minpulse", "dpwm",
                 "thi", "overmod", "dither")
        b7_counts = collections.Counter()
        b7_hits = collections.Counter()
        for stem in stems:
            selected = {key: covered for key, covered in coverage.items()
                        if key[1].stem == "dpc_" + stem + "_f32" and
                        key[1].relative_to(ROOT).parts[1:4] == ("L2", "pe", "modulation")}
            if not selected:
                sys.exit("missing B7 coverage: " + stem)
            counts = collections.Counter(key[0] for key in selected)
            hits = collections.Counter(key[0] for key, covered in selected.items() if covered)
            for kind in ("line", "branch"):
                if counts[kind] == 0:
                    sys.exit("B7 lacks " + kind + " coverage: " + stem)
                b7_counts[kind] += counts[kind]
                b7_hits[kind] += hits[kind]
                print(f"B7 dpc_{stem} {kind}: {hits[kind]}/{counts[kind]} "
                      f"({hits[kind]/counts[kind]:.2%})")
                minimum = 0.95 if kind == "line" else 0.90
                if hits[kind] / counts[kind] < minimum:
                    failed = True
                    print(f"B7 per-module gate FAILED: dpc_{stem} {kind} < {minimum:.0%}")
                    for key, was_hit in sorted(selected.items()):
                        if key[0] == kind and not was_hit:
                            print(f"uncovered {kind}: {key[1].relative_to(ROOT)}:{key[2]}")
        for kind in ("line", "branch"):
            print(f"B7 touched {kind}: {b7_hits[kind]}/{b7_counts[kind]} "
                  f"({b7_hits[kind]/b7_counts[kind]:.2%})")
    if failed:
        sys.exit("DPCK coverage gate failed")


if __name__ == "__main__":
    main()
