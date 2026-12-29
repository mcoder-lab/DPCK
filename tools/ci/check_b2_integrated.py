# SPDX-License-Identifier: Apache-2.0
"""Build original M3 applications alongside every B2 math module, optionally gate gcov."""

import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
B2 = ("MOD_CONST", "MOD_BASIC", "MOD_ANGLE", "MOD_TRIG", "MOD_FASTMATH",
      "MOD_INTERP1D", "MOD_POLY", "MOD_INTERP2D", "MOD_MATRIX", "MOD_STAT")


def invoke(*args):
    command = [str(arg) for arg in args]
    proc = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if any("check_coverage.py" in part for part in command):
        summary = [line for line in proc.stdout.splitlines()
                   if line.startswith(("L0-L2 line:", "L0-L2 branch:",
                                       "L3 line:", "L3 branch:"))]
        print("\n".join(summary), flush=True)
    elif command[0] == "ctest" or "codegen" in " ".join(command):
        print(proc.stdout[-1600:].strip(), flush=True)
    if proc.returncode:
        sys.exit("failed: " + " ".join(command) + "\n" +
                 (proc.stderr[-3000:] if any("check_coverage.py" in part for part in command)
                  else proc.stdout[-4000:] + "\n" + proc.stderr[-3000:]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator", default="MinGW Makefiles")
    parser.add_argument("--coverage", action="store_true")
    parser.add_argument("--gcov", default="gcov")
    args = parser.parse_args()
    source = ROOT / "tools/kconfig/dpc_kconfig.py"
    spec = importlib.util.spec_from_file_location("dpc_cfg_b2_integrated", source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    invoke(sys.executable, ROOT / "tools/codegen/gen_precision.py", "--check")
    invoke(sys.executable, ROOT / "tools/dpck_tools/ref/L1/math/b2.py", "--check")
    with tempfile.TemporaryDirectory(prefix="dpck-b2-integrated-") as temporary:
        directory = Path(temporary)
        kconf = module.new_config()
        for name in ("PLATFORM_HOST", "APP_BUCK", "APP_MC_FOC", "APP_BOOST_PFC", "APP_MC_HALL", "APP_MC_SMO", "APP_DAB_SPS", "APP_DAB_EPS", "APP_LLC", "APP_TOTEM_PFC", "APP_GRID_TIE", "APP_MOTOR_ID", "MOD_INTERP1D", "MOD_BIQUAD", "MOD_3P3Z", "MOD_ADC_CAL", "MOD_THRESH", "MOD_SOGI_PLL", "MOD_RMS", "MOD_POWER", "MOD_ZCD", "MOD_PR", "MOD_NOTCH", "MOD_ATO", "MOD_PHASE_SHIFT_EPS", "MOD_FRA", "MOD_PFM", "MOD_BURST", "MOD_INTERLEAVE", "MOD_FLUX", "HOST_BUILD_TESTS", "ENABLE_F64", *B2):
            kconf.syms[name].set_value("y")
        module.generate(kconf, directory)
        kconf.write_config(str(directory / ".config"), save_old=False)
        for name in B2:
            if kconf.syms[name].str_value != "y":
                raise AssertionError(f"M3+B2 failed to select {name}")
        build = directory / "build"
        invoke("cmake", "-S", ROOT, "-B", build, "-G", args.generator,
               f"-DDPC_CONFIG_FILE={directory / '.config'}",
               "-DCMAKE_BUILD_TYPE=Debug", "-DDPC_FLOAT_TRAPS=ON",
               f"-DDPC_COVERAGE={'ON' if args.coverage else 'OFF'}")
        invoke("cmake", "--build", build, "--parallel", "4")
        invoke("ctest", "--test-dir", build, "--output-on-failure", "--no-tests=error")
        if args.coverage:
            invoke(sys.executable, ROOT / "tools/ci/check_coverage.py", build, "--gcov", args.gcov)
    print("DPCK integrated B2 + M3 passed" + (" with gcov" if args.coverage else ""))


if __name__ == "__main__":
    main()
