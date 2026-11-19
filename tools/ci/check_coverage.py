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
    for name in ("dpck", "dpck_pi_tests"):
        notes.extend((build / f"CMakeFiles/{name}.dir").rglob("*.gcno"))
    if not notes:
        sys.exit("no .gcno files; build with DPC_COVERAGE=ON and run CTest first")
    for note in sorted(notes):
        with tempfile.TemporaryDirectory(prefix="dpck-gcov-") as temporary:
            subprocess.run([args.gcov, "-b", "-c", "-p", str(note)], cwd=temporary,
                           check=True, stdout=subprocess.DEVNULL)
            for details in Path(temporary).glob("*.gcov"):
                merge(coverage, details, details.read_text(encoding="utf-8", errors="replace"))

    counts = collections.Counter(key[0] for key in coverage)
    hit = collections.Counter(key[0] for key, covered in coverage.items() if covered)
    if not counts["line"] or not counts["branch"]:
        sys.exit("gcov reported no DPCK statements or branches")
    rates = {kind: hit[kind] / counts[kind] for kind in ("line", "branch")}
    for kind in rates:
        print(f"{kind}: {hit[kind]}/{counts[kind]} ({rates[kind]:.2%})")
    if rates["line"] < 0.95 or rates["branch"] < 0.90:
        for key, covered in sorted(coverage.items()):
            if not covered:
                print(f"uncovered {key[0]}: {key[1].relative_to(ROOT)}:{key[2]}")
        sys.exit("DPCK coverage gate failed")


if __name__ == "__main__":
    main()
