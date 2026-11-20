# SPDX-License-Identifier: Apache-2.0
"""Build f32/f64 standalone B5 exports and link all selected measurement/protection sources."""

import argparse
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
MODULES = ("MOD_ADC_CAL", "MOD_RMS", "MOD_POWER", "MOD_ZCD",
           "MOD_NTC", "MOD_ENERGY", "MOD_THD", "MOD_THRESH",
           "MOD_FAULT", "MOD_I2T", "MOD_DERATE", "MOD_PLAUSIBILITY")


def invoke(*args):
    args = [str(a) for a in args]
    run = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
    if run.returncode:
        sys.exit("failed: " + " ".join(args) + "\n" + run.stdout[-3500:] +
                 "\n" + run.stderr[-3500:])


def make_config():
    source = ROOT / "tools/kconfig/dpc_kconfig.py"
    spec = importlib.util.spec_from_file_location("dpc_config_b5_export", source)
    k = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(k)
    return k


def verify(precision, root, config_module, compiler):
    folder = root / precision
    folder.mkdir()
    cfg = config_module.new_config()
    cfg.syms["PLATFORM_HOST"].set_value("y")
    cfg.syms["ENABLE_F64"].set_value("y" if precision == "f64" else "n")
    for name in MODULES:
        cfg.syms[name].set_value("y")
    config_module.generate(cfg, folder)
    config_file = folder / ".config"
    cfg.write_config(str(config_file), save_old=False)
    for name in MODULES:
        if cfg.syms[name].str_value != "y":
            raise AssertionError(f"B5 {precision}: missing selection {name}")
    export = folder / "package"
    invoke(sys.executable, ROOT / "tools/export/dpc_export.py",
           "-c", config_file, "-o", export)
    sources = (export / "dpc_sources.txt").read_text(encoding="utf8").splitlines()
    for source in sources:
        if not (export / source).is_file():
            raise AssertionError(f"B5 {precision}: missing exported {source}")
    for name in ("dpc_ntc", "dpc_energy", "dpc_thd", "dpc_i2t",
                 "dpc_derate", "dpc_plausibility"):
        if not any(name + "_" + precision + ".c" in path for path in sources):
            raise AssertionError(f"B5 {precision}: missing source {name}")
    for suffix in ("f32", "f64"):
        headers = list((export / "include").rglob("*_" + suffix + ".h"))
        if suffix == "f64" and precision == "f32":
            if headers:
                raise AssertionError("f64 disabled yet headers exported")
        if suffix == precision and not headers:
            raise AssertionError(f"B5 {precision} public headers missing")
    numeric_suffix = "f" if precision == "f32" else ""
    table = ("{{" + ",".join(x + numeric_suffix for x in ("0.1", "0.3", "0.5", "0.7", "0.9")) +
             "},{" + ",".join(x + numeric_suffix for x in
                                ("120.0", "80.0", "40.0", "0.0", "-40.0")) + "}}")
    consumer = folder / "consumer.c"
    consumer.write_text(
        '#include "L2/pe/measure/dpc_energy_' + precision + '.h"\n'
        '#include "L2/pe/measure/dpc_ntc_' + precision + '.h"\n'
        '#include "L2/pe/protect/dpc_i2t_' + precision + '.h"\n'
        '#include "L2/pe/protect/dpc_fault.h"\n'
        'int main(void) {\n'
        '  dpc_energy_' + precision + '_t energy;\n'
        '  dpc_ntc_' + precision + '_t ntc;\n'
        '  dpc_i2t_' + precision + '_t thermal;\n'
        '  dpc_fault_policy_t policy;\n'
        '  dpc_ntc_cfg_' + precision + '_t cfg = ' + table + ';\n'
        '  if (dpc_energy_init_' + precision + '(&energy, 0.01' + numeric_suffix +
        ') != DPC_OK) return 1;\n'
        '  if (dpc_ntc_init_' + precision + '(&ntc, &cfg) != DPC_OK) return 2;\n'
        '  if (dpc_i2t_init_' + precision +
        '(&thermal, 1.0' + numeric_suffix + ', 0.01' + numeric_suffix +
        ', 10.0' + numeric_suffix + ', 0.95' + numeric_suffix + ') != DPC_OK) return 3;\n'
        '  if (dpc_fault_policy_init(&policy, DPC_FAULT_INPUT, 1u) != DPC_OK) return 4;\n'
        '  return (dpc_energy_run_' + precision + '(&energy, 1.0' +
        numeric_suffix + ') == DPC_OK) ? 0 : 5;\n'
        '}\n', encoding="utf8")
    binary = folder / ("consumer.exe" if sys.platform == "win32" else "consumer")
    invoke(compiler, "-std=c99", "-pedantic-errors", "-Wall", "-Wextra",
           "-Wconversion", "-Wdouble-promotion", "-Wshadow", "-Wundef", "-Werror",
           "-I", export / "include", *(export / name for name in sources),
           consumer, "-lm", "-o", binary)
    invoke(binary)
    print(f"PASS B5 {precision}: standalone exported sources, headers, external consumer")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--compiler", default="gcc")
    args = ap.parse_args()
    if not shutil.which(args.compiler):
        ap.error(f"C99 compiler unavailable: {args.compiler}")
    with tempfile.TemporaryDirectory(prefix="dpck-b5-export-") as folder:
        root = Path(folder)
        config_module = make_config()
        for precision in ("f32", "f64"):
            verify(precision, root, config_module, args.compiler)
    print("DPCK B5 f32/f64 selected package export passed")


if __name__ == "__main__":
    main()
