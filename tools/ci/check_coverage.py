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
    args = parser.parse_args()
    build = args.build.resolve()
    coverage = {}
    notes = []
    for name in (
        "dpck", "dpck_l0_tests", "dpck_b2_tests", "dpck_b3_tests", "dpck_pi_tests", "dpck_m1_tests", "dpck_m1_sil",
        "dpck_m2_grid_tests", "dpck_m2_control_tests", "dpck_m2_pfc_tests",
        "dpck_m2_hall_tests", "dpck_m2_smo_tests", "dpck_m2_f64_tests",
        "dpck_m3_dab_tests", "dpck_m3_full_tests",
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
    if failed:
        sys.exit("DPCK coverage gate failed")


if __name__ == "__main__":
    main()
