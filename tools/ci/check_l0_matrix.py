# SPDX-License-Identifier: Apache-2.0
"""B1: compile and run L0 with all selected backend/precision/assert/denormal combinations."""

import importlib.util
from itertools import product
from pathlib import Path
import subprocess
import tempfile
import sys

ROOT = Path(__file__).resolve().parents[2]
KCONFIG = ROOT / "tools/kconfig/dpc_kconfig.py"


def load_config():
    spec = importlib.util.spec_from_file_location("dpc_kconfig_b1", KCONFIG)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def invoke(*args):
    result = subprocess.run([str(arg) for arg in args], cwd=ROOT, capture_output=True, text=True)
    if result.returncode:
        sys.exit(f"failed: {' '.join(str(a) for a in args)}\n"
                 f"{result.stdout[-3500:]}\n{result.stderr[-3500:]}")


def execute_variant(module, root, backend, guard, precision, level, generator):
    identity = f"{backend}-guard{guard}-f64{precision}-assert{level}"
    directory = root / identity
    directory.mkdir()
    config = module.new_config()
    config.syms["PLATFORM_HOST"].set_value("y")
    config.syms[backend].set_value("y")
    config.syms["SAFE_DENORMAL"].set_value("y" if guard else "n")
    config.syms["ENABLE_F64"].set_value("y" if precision else "n")
    config.syms["DEBUG_ASSERT_LEVEL"].set_value(str(level))
    config.syms["HOST_BUILD_TESTS"].set_value("y")
    module.generate(config, directory)
    config.write_config(str(directory / ".config"), save_old=False)
    build = directory / "build"
    invoke("cmake", "-S", ROOT, "-B", build, "-G", generator,
           f"-DDPC_CONFIG_FILE={directory / '.config'}",
           "-DCMAKE_BUILD_TYPE=Debug", "-DDPC_FLOAT_TRAPS=ON")
    invoke("cmake", "--build", build, "--config", "Debug",
           "--target", "dpck_l0_tests", "--parallel", "4")
    invoke("ctest", "--test-dir", build, "-C", "Debug",
           "--output-on-failure", "--no-tests=error", "-R", "^l0_core$")
    print(f"PASS {identity}", flush=True)


def main():
    import argparse

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator", default="MinGW Makefiles")
    args = parser.parse_args()
    config = load_config()
    # 完整交叉检验：两种 trig 后端 × 两种 tiny 策略 × 两种精度 × 三级断言。
    # level 1 通过可计数的回调检查故意失败，level 2 只测试成功路径（禁止无限循环）。
    cases = list(product(("BACKEND_TRIG_LIBM", "BACKEND_TRIG_POLY"),
                         (0, 1), (0, 1), (0, 1, 2)))
    invoke(sys.executable, ROOT / "tools/dpck_tools/ref/L0/core/backend.py", "--check")
    with tempfile.TemporaryDirectory(prefix="dpck-b1-l0-matrix-") as temporary:
        for backend, guard, precision, level in cases:
            execute_variant(config, Path(temporary), backend, guard, precision, level, args.generator)
    print(f"DPCK L0 B1 matrix passed: {len(cases)} independent host configurations")


if __name__ == "__main__":
    main()
