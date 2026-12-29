# SPDX-License-Identifier: Apache-2.0
"""Check f32-only/f64 exports and optionally compile/link them outside the source tree."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
EXPORTER = ROOT / "tools/export/dpc_export.py"
CONFIGS = (("host_test_defconfig", False), ("host_all_defconfig", True))


def run(*args):
    subprocess.run([str(arg) for arg in args], cwd=ROOT, check=True)


def verify_export(name, f64, root, compiler):
    dest = root / name
    run(sys.executable, EXPORTER, "-c", ROOT / "configs" / name, "-o", dest)
    include = dest / "include"
    headers = list(include.rglob("*_f64.h"))
    sources = (dest / "dpc_sources.txt").read_text(encoding="utf-8").splitlines()
    f64_sources = [entry for entry in sources if entry.endswith("_f64.c")]
    if bool(headers) != f64 or bool(f64_sources) != f64:
        raise AssertionError(f"{name}: f64 headers/sources do not match ENABLE_F64")
    for source in sources:
        if not (dest / source).is_file():
            raise AssertionError(f"{name}: missing source {source}")
    if not (include / "L0/core/dpc_autoconf.h").is_file():
        raise AssertionError(f"{name}: missing generated config header")
    if compiler:
        consumer = root / f"{name}_consumer.c"
        suffix = "f64" if f64 else "f32"
        literals = "1.0, 0.5, 0.001, -1.0, 1.0" if f64 else "1.0f, 0.5f, 0.001f, -1.0f, 1.0f"
        consumer.write_text(
            f'#include "L2/ctrl/controller/dpc_pi_{suffix}.h"\n'
            f'int main(void) {{\n'
            f'  dpc_pi_{suffix}_t pi;\n'
            f'  const dpc_pi_cfg_{suffix}_t cfg = '
            f'{{{literals}}};\n'
            f'  return (dpc_pi_init_{suffix}(&pi, &cfg) == DPC_OK) ? 0 : 1;\n'
            f'}}\n', encoding="utf-8")
        # A standalone consumer compiles *only exported* files, not repository sources.
        binary = root / (name + "_consumer.exe" if sys.platform == "win32" else name + "_consumer")
        run(compiler, "-std=c99", "-pedantic-errors", "-Wall", "-Wextra",
            "-Wconversion", "-Wdouble-promotion", "-Wshadow", "-Wundef", "-Werror",
            "-I", include, *(dest / source for source in sources), consumer, "-lm",
            "-o", binary)
        run(binary)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compile", action="store_true",
                        help="Compile and link every exported source with an external consumer")
    parser.add_argument("--compiler", default="gcc", help="C99 compiler for --compile")
    args = parser.parse_args()
    if args.compile and not shutil.which(args.compiler):
        parser.error(f"compiler not in PATH: {args.compiler}")
    with tempfile.TemporaryDirectory(prefix="dpck-export-check-") as directory:
        for name, f64 in CONFIGS:
            verify_export(name, f64, Path(directory), args.compiler if args.compile else None)
    print("DPCK f32/f64 exports passed" + (" (standalone compile/link)" if args.compile else ""))


if __name__ == "__main__":
    main()
