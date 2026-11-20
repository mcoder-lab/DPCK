# SPDX-License-Identifier: Apache-2.0
"""Build and execute B5 energy, sliding RMS, I2t and redundant sensor long run (100 million state updates)."""

import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def run(*args):
    cmd = [str(a) for a in args]
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if result.returncode:
        sys.exit(f"failed: {' '.join(cmd)}\n{result.stdout[-4000:]}\n{result.stderr[-4000:]}")
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator", default="MinGW Makefiles")
    args = parser.parse_args()
    source = ROOT / "tools/kconfig/dpc_kconfig.py"
    spec = importlib.util.spec_from_file_location("dpc_cfg_b5_longrun", source)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    with tempfile.TemporaryDirectory(prefix="dpck-b5-longrun-") as tmp:
        path = Path(tmp)
        config = mod.new_config()
        config.syms["PLATFORM_HOST"].set_value("y")
        for symbol in ("MOD_ENERGY", "MOD_RMS", "MOD_I2T", "MOD_PLAUSIBILITY"):
            config.syms[symbol].set_value("y")
        config.syms["HOST_BUILD_TESTS"].set_value("y")
        mod.generate(config, path)
        config.write_config(str(path / ".config"), save_old=False)
        build = path / "build"
        run("cmake", "-S", ROOT, "-B", build, "-G", args.generator,
            f"-DDPC_CONFIG_FILE={path / '.config'}", "-DCMAKE_BUILD_TYPE=Release")
        run("cmake", "--build", build, "--target", "dpck_b5_longrun", "--parallel", "4")
        binary = build / ("dpck_b5_longrun.exe" if sys.platform == "win32" else "dpck_b5_longrun")
        print(run(binary).strip())
    print("DPCK B5 100000000-step long run passed")


if __name__ == "__main__":
    main()