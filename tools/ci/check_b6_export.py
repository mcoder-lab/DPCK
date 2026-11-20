# SPDX-License-Identifier: Apache-2.0
"""Independently link/run B6 selected f32/f64 packages as external C99 consumers."""

import argparse
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
MODULES = ("MOD_SRF_PLL", "MOD_SOGI_PLL", "MOD_ATO", "MOD_SMO", "MOD_FLUX",
           "MOD_FRA", "MOD_SOGI", "MOD_DSOGI_PLL", "MOD_FREQMEAS", "MOD_DOB",
           "MOD_DDSRF_PLL", "MOD_SOGI_FLL", "MOD_EKF", "MOD_LUENBERGER",
           "MOD_RELAY_TUNE")
NEW = ("sogi", "dsogi_pll", "freqmeas", "dob", "ddsrf_pll",
       "sogi_fll", "ekf", "luenberger", "relay_tune")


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
            raise AssertionError(f"{name} not selected in B6 {precision}")
    export = folder / "pkg"
    invoke(sys.executable, ROOT / "tools/export/dpc_export.py",
           "-c", folder / ".config", "-o", export)
    sources = (export / "dpc_sources.txt").read_text(encoding="utf8").splitlines()
    for filename in sources:
        if not (export / filename).is_file():
            raise AssertionError(f"missing B6 source {filename}")
    for name in NEW:
        for suffix in ("f32", "f64") if precision == "f64" else ("f32",):
            if not any(f"dpc_{name}_{suffix}.c" in entry for entry in sources):
                raise AssertionError(f"B6 {precision} missing dpc_{name}_{suffix}.c")
            if not (export / "include" / "L2" / "ctrl" / "observer" /
                    f"dpc_{name}_{suffix}.h").is_file():
                raise AssertionError(f"B6 {precision} missing public header {name}")
    if precision == "f32" and list((export / "include").rglob("*_f64.h")):
        raise AssertionError("f32-only package unexpectedly exported f64 headers")
    literal = "f" if precision == "f32" else ""
    consumer = folder / "consumer.c"
    consumer.write_text(
        '#include "L2/ctrl/observer/dpc_sogi_' + precision + '.h"\n'
        '#include "L2/ctrl/observer/dpc_freqmeas_' + precision + '.h"\n'
        '#include "L2/ctrl/observer/dpc_dob_' + precision + '.h"\n'
        '#include "L2/ctrl/observer/dpc_ekf_' + precision + '.h"\n'
        'int main(void) {\n'
        ' dpc_sogi_' + precision + '_t sogi;\n'
        ' dpc_dob_' + precision + '_t dob;\n'
        ' dpc_freqmeas_' + precision + '_t fm;\n'
        ' dpc_ekf_' + precision + '_t ekf;\n'
        ' dpc_ab_' + precision + '_t ab;\n'
        ' const dpc_sogi_cfg_' + precision + '_t sc = {0.0001' + literal + ',314.0' +
        literal + ',1.0' + literal + ',1.0' + literal + '};\n'
        ' const dpc_dob_cfg_' + precision + '_t dc = {0.8' + literal + ',0.2' +
        literal + ',0.5' + literal + ',0.2' + literal + ',2.0' + literal + '};\n'
        ' const dpc_freqmeas_cfg_' + precision + '_t fc = {0.0001' + literal +
        ',0.1' + literal + ',40.0' + literal + ',60.0' + literal + ',400u};\n'
        ' const dpc_ekf_cfg_' + precision + '_t ec = {0.0001' + literal +
        ',0.001' + literal + ',50.0' + literal + ',0.01' + literal + ',1000.0' +
        literal + '};\n'
        ' if (dpc_sogi_init_' + precision + '(&sogi,&sc) != DPC_OK) return 1;\n'
        ' if (dpc_dob_init_' + precision + '(&dob,&dc) != DPC_OK) return 2;\n'
        ' if (dpc_freqmeas_init_' + precision + '(&fm,&fc) != DPC_OK) return 3;\n'
        ' if (dpc_ekf_init_' + precision + '(&ekf,&ec) != DPC_OK) return 4;\n'
        ' if (dpc_sogi_run_' + precision + '(&sogi,0.1' + literal +
        ',&ab) != DPC_OK) return 5;\n'
        ' if (dpc_dob_run_' + precision + '(&dob,0.0' + literal +
        ',0.0' + literal + ') != DPC_OK) return 6;\n'
        ' if (dpc_ekf_run_' + precision + '(&ekf,0.1' + literal +
        ') != DPC_OK) return 7;\n'
        ' return dpc_freqmeas_run_' + precision + '(&fm,0.0' + literal +
        ') == DPC_OK ? 0 : 8;\n'
        '}\n', encoding="utf8")
    binary = folder / ("consumer.exe" if sys.platform == "win32" else "consumer")
    invoke(compiler, "-std=c99", "-pedantic-errors", "-Wall", "-Wextra", "-Wconversion",
           "-Wdouble-promotion", "-Wshadow", "-Wundef", "-Werror",
           "-I", export / "include", *(export / item for item in sources),
           consumer, "-lm", "-o", binary)
    invoke(binary)
    print(f"PASS B6 {precision}: all selected observer modules exported and external consumer linked")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="gcc")
    args = parser.parse_args()
    if shutil.which(args.compiler) is None:
        parser.error(f"C99 compiler not installed: {args.compiler}")
    spec = importlib.util.spec_from_file_location(
        "dpc_b6_export_kconf", ROOT / "tools/kconfig/dpc_kconfig.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    with tempfile.TemporaryDirectory(prefix="dpck-b6-export-") as temporary:
        root = Path(temporary)
        for precision in ("f32", "f64"):
            folder = root / precision
            folder.mkdir()
            verify(folder, precision, mod, args.compiler)
    print("DPCK B6 independent f32/f64 exported package consumers passed")


if __name__ == "__main__":
    main()
