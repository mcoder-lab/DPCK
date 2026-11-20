# SPDX-License-Identifier: Apache-2.0
"""Verify independent Kconfig selection and optionally build/test each L1/L2 module."""

import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "tools/kconfig/dpc_kconfig.py"


def load_kconfig_cli():
    spec = importlib.util.spec_from_file_location("dpc_kconfig_b0", CLI)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run(*args):
    subprocess.run([str(arg) for arg in args], cwd=ROOT, check=True)


def verify_module(module, name, base, build, generator):
    kconf = module.new_config()
    kconf.syms["PLATFORM_HOST"].set_value("y")
    kconf.syms[name].set_value("y")
    kconf.syms["HOST_BUILD_TESTS"].set_value("y")
    module.verify(kconf)
    if kconf.syms[name].str_value != "y":
        raise AssertionError(f"{name} was not enabled")
    if kconf.syms["HOST_BUILD_TESTS"].str_value != "y":
        raise AssertionError(f"{name} standalone host tests were not enabled")
    forbidden = [symbol.name for symbol in kconf.unique_defined_syms
                 if (symbol.name.startswith("APP_") or
                     symbol.name in ("M1", "M2", "M3", "M2_GRID", "M2_ALGORITHMS",
                                     "M2_PFC", "M2_HALL")) and symbol.str_value == "y"]
    if forbidden:
        raise AssertionError(f"{name} enabled unrelated applications/stages: {forbidden}")
    out = base / name
    module.generate(kconf, out)
    kconf.write_config(str(out / ".config"), save_old=False)
    manifest = (out / "generated/dpc_sources.txt").read_text(encoding="utf-8")
    if "src/L3/" in manifest:
        raise AssertionError(f"{name} unexpectedly selects L3 sources")
    if name not in module.HEADER_ONLY:
        stem = "dpc_fault" if name == "MOD_FAULT" else f"dpc_{name[4:].lower()}_f32"
        expected = module.module_source(stem, ".c")
        if expected not in manifest.splitlines():
            raise AssertionError(f"{name}: missing selected source {expected}")
    if build:
        target = out / "build"
        args = ["cmake", "-S", ROOT, "-B", target,
                f"-DDPC_CONFIG_FILE={out / '.config'}", "-DCMAKE_BUILD_TYPE=Release"]
        if generator:
            args.extend(["-G", generator])
        run(*args)
        run("cmake", "--build", target, "--config", "Release",
            "--target", "dpck_module_smoke", "dpck_cpp_headers", "--parallel", "4")
        run("ctest", "--test-dir", target, "-C", "Release",
            "--output-on-failure", "--no-tests=error", "-R", f"^module_{name}_smoke$")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--module", action="append", help="MOD_* name; repeat for a subset; default all")
    parser.add_argument("--build", action="store_true", help="Compile/link and run module smoke tests")
    parser.add_argument("--generator", help="Optional CMake generator, e.g. MinGW Makefiles")
    args = parser.parse_args()
    module = load_kconfig_cli()
    baseline = module.new_config()
    all_names = module.l0_l2_modules(baseline)
    smoke = (ROOT / "test/unit/dpc_module_smoke.c").read_text(encoding="utf-8")
    unmapped = [name for name in all_names if f'"{name}"' not in smoke]
    if unmapped:
        raise AssertionError(f"modules missing independent smoke registration: {unmapped}")
    names = args.module or all_names
    invalid = sorted(set(names) - set(all_names))
    if invalid:
        parser.error(f"undefined modules: {invalid}")
    run(sys.executable, ROOT / "tools/codegen/gen_precision.py", "--check")
    with tempfile.TemporaryDirectory(prefix="dpck-mod-matrix-") as temp:
        for name in names:
            verify_module(module, name, Path(temp), args.build, args.generator)
    print(f"DPCK module matrix passed: {len(names)} modules; "
          f"{'built and smoke-tested' if args.build else 'config/manifest verified'}")


if __name__ == "__main__":
    main()
