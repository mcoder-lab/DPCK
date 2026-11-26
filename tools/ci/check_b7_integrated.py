# SPDX-License-Identifier: Apache-2.0
"""Build original M3 applications alongside every B7 modulation module, optionally gate gcov."""

import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
B7 = ("MOD_SVPWM", "MOD_DEADTIME_COMP", "MOD_PHASE_SHIFT", "MOD_PHASE_SHIFT_EPS",
      "MOD_PFM", "MOD_INTERLEAVE", "MOD_BURST", "MOD_SPWM", "MOD_MINPULSE",
      "MOD_DPWM", "MOD_THI", "MOD_OVERMOD", "MOD_DITHER")
B6 = ("MOD_SRF_PLL", "MOD_SOGI_PLL", "MOD_ATO", "MOD_SMO", "MOD_FLUX", "MOD_FRA",
      "MOD_SOGI", "MOD_DSOGI_PLL", "MOD_FREQMEAS", "MOD_DOB",
      "MOD_DDSRF_PLL", "MOD_SOGI_FLL", "MOD_EKF", "MOD_LUENBERGER", "MOD_RELAY_TUNE")
B5 = ("MOD_ADC_CAL", "MOD_RMS", "MOD_POWER", "MOD_ZCD", "MOD_THRESH",
      "MOD_FAULT", "MOD_NTC", "MOD_ENERGY", "MOD_I2T", "MOD_DERATE",
      "MOD_THD", "MOD_PLAUSIBILITY")
B4 = ("MOD_PI", "MOD_PID", "MOD_2P2Z", "MOD_3P3Z", "MOD_PR", "MOD_NOTCH",
      "MOD_RAMP", "MOD_SOFTSTART", "MOD_SINEGEN", "MOD_SCURVE",
      "MOD_GAINSCHED", "MOD_FF", "MOD_ADRC", "MOD_REPETITIVE",
      "MOD_DEADBEAT", "MOD_SMC")
B3 = ("MOD_LPF1", "MOD_HPF1", "MOD_BIQUAD", "MOD_MAVG", "MOD_INTEGRATOR",
      "MOD_TRANSFORM", "MOD_MEDIAN", "MOD_DIFF", "MOD_GOERTZEL",
      "MOD_SYMCOMP", "MOD_FIR", "MOD_SDFT", "MOD_KALMAN1")
B2 = ("MOD_CONST", "MOD_BASIC", "MOD_ANGLE", "MOD_TRIG", "MOD_FASTMATH",
      "MOD_INTERP1D", "MOD_POLY", "MOD_INTERP2D", "MOD_MATRIX", "MOD_STAT")


def invoke(*args):
    command = [str(arg) for arg in args]
    proc = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if any("check_coverage.py" in part for part in command):
        summary = [line for line in proc.stdout.splitlines()
                   if line.startswith(("L0-L2 line:", "L0-L2 branch:",
                                       "L3 line:", "L3 branch:", "B7 dpc_", "B7 touched",
                                       "B7 per-module"))]
        print("\n".join(summary), flush=True)
        if proc.returncode:
            missing = sorted({line for line in proc.stdout.splitlines()
                              if line.startswith(("uncovered branch:", "uncovered line:"))
                              and "modulation" in line})
            print("\n".join(missing[:130]), flush=True)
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
    spec = importlib.util.spec_from_file_location("dpc_cfg_b7_integrated", source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    invoke(sys.executable, ROOT / "tools/codegen/gen_precision.py", "--check")
    invoke(sys.executable, ROOT / "tools/dpck_tools/ref/L2/pe/b7.py", "--check")
    with tempfile.TemporaryDirectory(prefix="dpck-b7-integrated-") as temporary:
        directory = Path(temporary)
        kconf = module.new_config()
        for name in ("PLATFORM_HOST", "APP_BUCK", "APP_MC_FOC", "APP_BOOST_PFC", "APP_MC_HALL", "APP_MC_SMO", "APP_DAB_SPS", "APP_DAB_EPS", "APP_LLC", "APP_TOTEM_PFC", "APP_GRID_TIE", "APP_MOTOR_ID", "MOD_INTERP1D", "MOD_BIQUAD", "MOD_3P3Z", "MOD_ADC_CAL", "MOD_THRESH", "MOD_SOGI_PLL", "MOD_RMS", "MOD_POWER", "MOD_ZCD", "MOD_PR", "MOD_NOTCH", "MOD_ATO", "MOD_PHASE_SHIFT_EPS", "MOD_FRA", "MOD_PFM", "MOD_BURST", "MOD_INTERLEAVE", "MOD_FLUX", "HOST_BUILD_TESTS", "ENABLE_F64", *B2, *B3, *B4, *B5, *B6, *B7):
            kconf.syms[name].set_value("y")
        module.generate(kconf, directory)
        kconf.write_config(str(directory / ".config"), save_old=False)
        for name in B7:
            if kconf.syms[name].str_value != "y":
                raise AssertionError(f"M3+B7 failed to select {name}")
        build = directory / "build"
        invoke("cmake", "-S", ROOT, "-B", build, "-G", args.generator,
               f"-DDPC_CONFIG_FILE={directory / '.config'}",
               "-DCMAKE_BUILD_TYPE=Debug", "-DDPC_FLOAT_TRAPS=ON",
               f"-DDPC_COVERAGE={'ON' if args.coverage else 'OFF'}")
        invoke("cmake", "--build", build, "--parallel", "4")
        invoke("ctest", "--test-dir", build, "--output-on-failure", "--no-tests=error")
        if args.coverage:
            invoke(sys.executable, ROOT / "tools/ci/check_coverage.py", build, "--gcov", args.gcov,
                   "--b7-details")
    print("DPCK integrated B7 + M3 passed" + (" with gcov" if args.coverage else ""))


if __name__ == "__main__":
    main()
