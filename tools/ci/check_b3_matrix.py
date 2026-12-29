# SPDX-License-Identifier: Apache-2.0
"""Build and run the full B3 f32/f64 DSP suites under both trigonometric backends."""

import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "tools/kconfig/dpc_kconfig.py"
B3_MODULES = ("MOD_LPF1", "MOD_HPF1", "MOD_BIQUAD", "MOD_MAVG", "MOD_INTEGRATOR",
              "MOD_TRANSFORM", "MOD_MEDIAN", "MOD_DIFF", "MOD_GOERTZEL",
              "MOD_SYMCOMP", "MOD_FIR", "MOD_SDFT", "MOD_KALMAN1")


def invoke(*args):
    cmd = [str(value) for value in args]
    p = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if p.returncode:
        sys.exit("failed: " + " ".join(cmd) + "\n" +
                 p.stdout[-5500:] + "\n" + p.stderr[-5500:])


def config_module():
    spec = importlib.util.spec_from_file_location("dpc_kconfig_b3", CLI)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def one_case(module, temp, poly, f64, generator):
    name = f"{'poly' if poly else 'libm'}-f64{f64}"
    directory = temp / name
    directory.mkdir()
    cfg = module.new_config()
    cfg.syms["PLATFORM_HOST"].set_value("y")
    cfg.syms["ENABLE_F64"].set_value("y" if f64 else "n")
    cfg.syms["BACKEND_TRIG_POLY" if poly else "BACKEND_TRIG_LIBM"].set_value("y")
    cfg.syms["HOST_BUILD_TESTS"].set_value("y")
    for name_mod in B3_MODULES:
        cfg.syms[name_mod].set_value("y")
    module.generate(cfg, directory)
    cfg.write_config(str(directory / ".config"), save_old=False)
    for name_mod in B3_MODULES:
        if cfg.syms[name_mod].str_value != "y":
            raise AssertionError(f"{name}: missing {name_mod}")
    for app in ("APP_BUCK", "APP_BOOST_PFC", "APP_GRID_TIE", "APP_DAB_SPS", "APP_MC_FOC"):
        if cfg.syms[app].str_value != "n":
            raise AssertionError(f"{name}: unintended {app}")
    build = directory / "build"
    invoke("cmake", "-S", ROOT, "-B", build, "-G", generator,
           f"-DDPC_CONFIG_FILE={directory / '.config'}",
           "-DCMAKE_BUILD_TYPE=Debug", "-DDPC_FLOAT_TRAPS=ON")
    invoke("cmake", "--build", build, "--parallel", "4")
    invoke("ctest", "--test-dir", build, "--output-on-failure", "--no-tests=error")
    print(f"PASS B3 {name} all DSP tests", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator", default="MinGW Makefiles")
    args = parser.parse_args()
    module = config_module()
    invoke(sys.executable, ROOT / "tools/codegen/gen_precision.py", "--check")
    invoke(sys.executable, ROOT / "tools/dpck_tools/ref/L1/dsp/b3.py", "--check")
    with tempfile.TemporaryDirectory(prefix="dpck-b3-matrix-") as tmp:
        for poly in (False, True):
            for f64 in (False, True):
                one_case(module, Path(tmp), poly, f64, args.generator)
    print("DPCK B3 matrix passed: 4 standalone DSP configurations")


if __name__ == "__main__":
    main()