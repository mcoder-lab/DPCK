# SPDX-License-Identifier: Apache-2.0
"""Independently link/run B7 selected f32/f64 packages as external C99 consumers."""

import argparse
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
MODULES = (
    "MOD_SVPWM", "MOD_DEADTIME_COMP", "MOD_PHASE_SHIFT", "MOD_PHASE_SHIFT_EPS",
    "MOD_PFM", "MOD_INTERLEAVE", "MOD_BURST", "MOD_SPWM", "MOD_MINPULSE",
    "MOD_DPWM", "MOD_THI", "MOD_OVERMOD", "MOD_DITHER",
)
NEW = ("spwm", "minpulse", "dpwm", "thi", "overmod", "dither")


def invoke(*command):
    command = [str(item) for item in command]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if result.returncode:
        sys.exit("failure: " + " ".join(command) + "\n" +
                 result.stdout[-3500:] + "\n" + result.stderr[-3500:])


def verify(folder, precision, kmod, compiler):
    cfg = kmod.new_config()
    cfg.syms["PLATFORM_HOST"].set_value("y")
    cfg.syms["ENABLE_F64"].set_value("y" if precision == "f64" else "n")
    for name in MODULES:
        cfg.syms[name].set_value("y")
    kmod.generate(cfg, folder)
    cfg.write_config(str(folder / ".config"), save_old=False)
    for name in MODULES:
        if cfg.syms[name].str_value != "y":
            raise AssertionError(f"{name} not selected in B7 {precision}")
    export = folder / "pkg"
    invoke(sys.executable, ROOT / "tools/export/dpc_export.py",
           "-c", folder / ".config", "-o", export)
    sources = (export / "dpc_sources.txt").read_text(encoding="utf8").splitlines()
    for filename in sources:
        if not (export / filename).is_file():
            raise AssertionError(f"missing B7 source {filename}")
    for name in NEW:
        for suffix in ("f32", "f64") if precision == "f64" else ("f32",):
            if not any(f"dpc_{name}_{suffix}.c" in entry for entry in sources):
                raise AssertionError(f"B7 {precision} missing dpc_{name}_{suffix}.c")
            if not (export / "include" / "L2" / "pe" / "modulation" /
                    f"dpc_{name}_{suffix}.h").is_file():
                raise AssertionError(f"B7 {precision} missing public header {name}")
    if precision == "f32" and list((export / "include").rglob("*_f64.h")):
        raise AssertionError("f32-only package unexpectedly exported f64 headers")
    lit = "f" if precision == "f32" else ""
    consumer = folder / "consumer.c"
    consumer.write_text(
        '#include "L2/pe/modulation/dpc_spwm_' + precision + '.h"\n'
        '#include "L2/pe/modulation/dpc_minpulse_' + precision + '.h"\n'
        '#include "L2/pe/modulation/dpc_dpwm_' + precision + '.h"\n'
        '#include "L2/pe/modulation/dpc_thi_' + precision + '.h"\n'
        '#include "L2/pe/modulation/dpc_overmod_' + precision + '.h"\n'
        '#include "L2/pe/modulation/dpc_dither_' + precision + '.h"\n'
        'int main(void) {\n'
        ' const dpc_ab_' + precision + '_t v = {0.4' + lit + ', 0.1' + lit + '};\n'
        ' dpc_abc_' + precision + '_t duty;\n'
        ' dpc_dpwm_out_' + precision + '_t dout;\n'
        ' dpc_minpulse_' + precision + '_t mp;\n'
        ' const dpc_minpulse_cfg_' + precision + '_t mcfg = {0.05' + lit + ', DPC_MINPULSE_SNAP, 0u};\n'
        ' dpc_overmod_' + precision + '_t om;\n'
        ' const dpc_overmod_cfg_' + precision + '_t ocfg = {1.0' + lit + ', 1u, 0u};\n'
        ' dpc_overmod_out_' + precision + '_t ores;\n'
        ' dpc_dither_' + precision + '_t dit;\n'
        ' const dpc_dither_cfg_' + precision + '_t dcfg = {100000.0' + lit + ', 0.05' + lit +
        ', 90000.0' + lit + ', 110000.0' + lit + ', 4u, 1u, DPC_DITHER_TRIANGLE, 0u};\n'
        ' dpc_' + precision + '_t freq = 0.0' + lit + ';\n'
        ' if (dpc_spwm_3ph_ab_run_' + precision + '(&v, 0.02' + lit + ', &duty) != DPC_OK) return 1;\n'
        ' if (dpc_dpwm_run_' + precision + '(&v, 0.02' + lit + ', DPC_DPWM_1, &dout) != DPC_OK) return 2;\n'
        ' if (dpc_thi_ab_run_' + precision + '(&v, 0.1666667' + lit + ', 0.02' + lit + ', &duty) != DPC_OK) return 3;\n'
        ' if (dpc_minpulse_init_' + precision + '(&mp, &mcfg) != DPC_OK) return 4;\n'
        ' if (dpc_minpulse_run3_' + precision + '(&mp, &duty, &duty) != DPC_OK) return 5;\n'
        ' if (dpc_overmod_init_' + precision + '(&om, &ocfg) != DPC_OK) return 6;\n'
        ' if (dpc_overmod_run_' + precision + '(&om, &v, &ores) != DPC_OK) return 7;\n'
        ' if (dpc_dither_init_' + precision + '(&dit, &dcfg) != DPC_OK) return 8;\n'
        ' return dpc_dither_run_' + precision + '(&dit, 1u, &freq) == DPC_OK ? 0 : 9;\n'
        '}\n', encoding="utf8")
    binary = folder / ("consumer.exe" if sys.platform == "win32" else "consumer")
    invoke(compiler, "-std=c99", "-pedantic-errors", "-Wall", "-Wextra", "-Wconversion",
           "-Wdouble-promotion", "-Wshadow", "-Wundef", "-Werror",
           "-I", export / "include", *(export / item for item in sources),
           consumer, "-lm", "-o", binary)
    invoke(binary)
    print(f"PASS B7 {precision}: all selected modulation modules exported and external consumer linked")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="gcc")
    args = parser.parse_args()
    if shutil.which(args.compiler) is None:
        parser.error(f"C99 compiler not installed: {args.compiler}")
    spec = importlib.util.spec_from_file_location(
        "dpc_b7_export_kconf", ROOT / "tools/kconfig/dpc_kconfig.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    with tempfile.TemporaryDirectory(prefix="dpck-b7-export-") as temporary:
        root = Path(temporary)
        for precision in ("f32", "f64"):
            folder = root / precision
            folder.mkdir()
            verify(folder, precision, mod, args.compiler)
    print("DPCK B7 independent f32/f64 exported package consumers passed")


if __name__ == "__main__":
    main()
