# SPDX-License-Identifier: Apache-2.0
"""Build and run the full B7 f32/f64 L2 modulation suites under both trigonometric backends."""

import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "tools/kconfig/dpc_kconfig.py"
B7_MODULES = (
    "MOD_SVPWM", "MOD_DEADTIME_COMP", "MOD_PHASE_SHIFT", "MOD_PHASE_SHIFT_EPS",
    "MOD_PFM", "MOD_INTERLEAVE", "MOD_BURST", "MOD_SPWM", "MOD_MINPULSE",
    "MOD_DPWM", "MOD_THI", "MOD_OVERMOD", "MOD_DITHER",
)


def invoke(*args):
    cmd = [str(value) for value in args]
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if proc.returncode:
        sys.exit("failed: " + " ".join(cmd) + "\n" +
                 proc.stdout[-5500:] + "\n" + proc.stderr[-5500:])


def config_module():
    spec = importlib.util.spec_from_file_location("dpc_kconfig_b7", CLI)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def one_case(module, temp, poly, f64, generator, sanitize):
    name = f"{'poly' if poly else 'libm'}-f64{f64}"
    directory = temp / name
    directory.mkdir()
    cfg = module.new_config()
    cfg.syms["PLATFORM_HOST"].set_value("y")
    cfg.syms["ENABLE_F64"].set_value("y" if f64 else "n")
    cfg.syms["BACKEND_TRIG_POLY" if poly else "BACKEND_TRIG_LIBM"].set_value("y")
    cfg.syms["HOST_BUILD_TESTS"].set_value("y")
    for name_mod in B7_MODULES:
        cfg.syms[name_mod].set_value("y")
    module.generate(cfg, directory)
    cfg.write_config(str(directory / ".config"), save_old=False)
    for name_mod in B7_MODULES:
        if cfg.syms[name_mod].str_value != "y":
            raise AssertionError(f"{name}: missing {name_mod}")
    for app in ("APP_BUCK", "APP_BOOST_PFC", "APP_GRID_TIE", "APP_DAB_SPS", "APP_MC_FOC"):
        if cfg.syms[app].str_value != "n":
            raise AssertionError(f"{name}: unintended {app}")
    build = directory / "build"
    cmake = ["cmake", "-S", ROOT, "-B", build, "-G", generator]
    if generator.startswith("Visual Studio"):
        cmake.extend(("-A", "x64"))
    cmake.extend((f"-DDPC_CONFIG_FILE={directory / '.config'}",
                  "-DCMAKE_BUILD_TYPE=Debug",
                  f"-DDPC_FLOAT_TRAPS={'OFF' if sanitize or generator.startswith('Visual Studio') else 'ON'}",
                  f"-DDPC_SANITIZE={'ON' if sanitize else 'OFF'}"))
    invoke(*cmake)
    invoke("cmake", "--build", build, "--config", "Debug", "--parallel", "4")
    invoke("ctest", "--test-dir", build, "-C", "Debug", "--output-on-failure", "--no-tests=error")
    print(f"PASS B7 {name} all modulation tests", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator", default="MinGW Makefiles")
    parser.add_argument("--sanitize", action="store_true")
    args = parser.parse_args()
    module = config_module()
    invoke(sys.executable, ROOT / "tools/codegen/gen_precision.py", "--check")
    invoke(sys.executable, ROOT / "tools/dpck_tools/ref/L2/pe/b7.py", "--check")
    with tempfile.TemporaryDirectory(prefix="dpck-b7-matrix-") as tmp:
        for poly in (False, True):
            for f64 in (False, True):
                one_case(module, Path(tmp), poly, f64, args.generator, args.sanitize)
    print("DPCK B7 matrix passed: 4 standalone modulation configurations")


if __name__ == "__main__":
    main()
