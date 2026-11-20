# SPDX-License-Identifier: Apache-2.0
"""Exercise canonical defconfigs and build deterministic host configurations."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CLI = [sys.executable, str(ROOT / "tools/kconfig/dpc_kconfig.py")]


def run(*args, **kwargs):
    subprocess.run([str(arg) for arg in args], cwd=ROOT, check=True, **kwargs)


def enabled(config, option):
    return f"DPC_CFG_{option}=y" in config.read_text(encoding="utf-8").splitlines()


def roundtrip(directory):
    for config in sorted((ROOT / "configs").glob("*_defconfig")):
        build = directory / config.name
        normalized = build / "normalized"
        run(*CLI, "defconfig", config, "-o", build)
        run(*CLI, "savedefconfig", normalized, "-o", build)
        if config.read_text(encoding="utf-8") != normalized.read_text(encoding="utf-8"):
            sys.exit(f"Noncanonical defconfig: {config}")


def matrix(directory, generator):
    configurations = [("allnoconfig", 0), ("allyesconfig", 0)]
    configurations.extend(("randomconfig", seed) for seed in (0, 1, 4, 6))
    for mode, seed in configurations:
        name = f"{mode}-{seed}"
        config_dir = directory / name
        run(*CLI, mode, "-o", config_dir, "--seed", seed)
        config = config_dir / ".config"
        if enabled(config, "MOD_PI") and not enabled(config, "MOD_BASIC"):
            sys.exit(f"Missing automatic dependency in {config}")
        if generator:
            build = config_dir / "build"
            run("cmake", "-S", ROOT, "-B", build, "-G", generator,
                f"-DDPC_CONFIG_FILE={config}", "-DCMAKE_BUILD_TYPE=Release")
            run("cmake", "--build", build, "--config", "Release", "--parallel", "4")
            if enabled(config, "HOST_BUILD_TESTS") or enabled(config, "HOST_BUILD_SIL"):
                run("ctest", "--test-dir", build, "-C", "Release", "--output-on-failure",
                    "--no-tests=error")


def reject_invalid(directory):
    invalid = directory / "invalid_defconfig"
    invalid.write_text("DPC_CFG_BACKEND_TRIG_TMU=y\n", encoding="utf-8")
    result = subprocess.run([*CLI, "defconfig", str(invalid), "-o", str(directory / "invalid")],
                            cwd=ROOT, capture_output=True, text=True, check=False)
    if result.returncode == 0 or "unsatisfied" not in result.stderr:
        sys.exit("host configuration unexpectedly accepted the TMU backend")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-o", "--output", type=Path,
                        help="验证目录；未指定时使用隔离临时目录，避免旧 CMakeCache 跨路径污染")
    parser.add_argument("--generator", help="CMake generator to build and test the host matrix")
    args = parser.parse_args()
    if args.output is None:
        # 不重用其他工作树或已经迁移的仓库留下的 CMakeCache.txt。
        with tempfile.TemporaryDirectory(prefix="dpck-config-checks-") as temporary:
            verify(Path(temporary), args.generator)
    else:
        verify(args.output.resolve(), args.generator)


def verify(directory, generator):
    directory.mkdir(parents=True, exist_ok=True)
    roundtrip(directory)
    reject_invalid(directory)
    matrix(directory, generator)
    print(json.dumps({"defconfig_roundtrips": "pass", "invalid_config": "rejected",
                      "host_matrix": "built" if generator else "generated"}))


if __name__ == "__main__":
    main()
