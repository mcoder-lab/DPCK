# SPDX-License-Identifier: Apache-2.0
"""Export the selected DPCK headers and CPU/CLA source lists for CCS or Vitis."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def entries(path):
    sources = path.read_text(encoding="utf-8").splitlines()
    for source in sources:
        candidate = (ROOT / source).resolve()
        if not candidate.is_relative_to(ROOT) or not candidate.is_file():
            raise ValueError(f"invalid source entry: {source}")
    return sources


def copy(source, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, target)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-c", "--config", type=Path, required=True, help="defconfig or .config")
    parser.add_argument("-o", "--output", type=Path, required=True, help="New export directory")
    args = parser.parse_args()
    dest = args.output.resolve()
    if dest.exists():
        raise ValueError(f"export destination already exists: {dest}")

    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".dpck-export-", dir=dest.parent) as temp:
        stage = Path(temp)
        subprocess.run([sys.executable, str(ROOT / "tools/kconfig/dpc_kconfig.py"),
                        "defconfig", str(args.config.resolve()), "-o", str(stage / "build")],
                       check=True)
        generated = stage / "build/generated"
        package = stage / "package"
        # f64 source manifests must never be exported without their f64 public headers.
        enabled_f64 = "DPC_CFG_ENABLE_F64=y" in (stage / "build/.config").read_text(
            encoding="utf-8").splitlines()
        ignored = ["*.md"]
        if not enabled_f64:
            ignored.append("*_f64.h")
        shutil.copytree(ROOT / "include", package / "include",
                        ignore=shutil.ignore_patterns(*ignored))
        config_header = "L0/core/dpc_autoconf.h"
        copy(generated / config_header, package / "include" / config_header)
        copy(stage / "build/.config", package / ".config")
        for role in ("dpc_sources.txt", "dpc_sources_cla.txt"):
            manifest = generated / role
            for source in entries(manifest):
                copy(ROOT / source, package / source)
            copy(manifest, package / role)
        for legal_file in ("LICENSE", "NOTICE"):
            copy(ROOT / legal_file, package / legal_file)
        package.rename(dest)

    print(f"DPCK export: {dest}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"DPCK export: {error}")
