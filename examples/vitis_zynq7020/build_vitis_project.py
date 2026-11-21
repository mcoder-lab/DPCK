# SPDX-License-Identifier: Apache-2.0
"""Generate and build a native Xilinx Vitis 2021.1 workspace using fpga/test_002.xsa."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys

EX_DIR = Path(__file__).resolve().parent
ROOT = EX_DIR.parents[1]
DEFAULT_XSCT = Path(r"D:\Xilinx\Vitis\2021.1\bin\xsct.bat")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ws", default=str(ROOT / "build/vitis_zynq7020_ws"), help="Output Vitis 2021.1 workspace")
    parser.add_argument("--xsa", default=str(ROOT / "fpga/test_002.xsa"), help="Path to Zynq-7020 XSA file")
    parser.add_argument("--xsct", default=str(DEFAULT_XSCT), help="Path to Vitis 2021.1 xsct.bat/xsct")
    args = parser.parse_args()

    xsa = Path(args.xsa).resolve()
    if not xsa.is_file():
        sys.exit(f"XSA file not found: {xsa}")

    xsct = Path(args.xsct)
    if not xsct.is_file():
        found = shutil.which("xsct")
        if found:
            xsct = Path(found)
        else:
            sys.exit(f"Vitis 2021.1 xsct not found at {xsct}; pass --xsct <path>")

    ws = Path(args.ws).resolve()
    if ws.exists():
        shutil.rmtree(ws)
    ws.mkdir(parents=True, exist_ok=True)

    # Prepare clean staging source tree containing main.c, dpc_dbg_proto.h, and exported DPCK sources
    stage_src = ws.parent / (ws.name + "_src_stage")
    if stage_src.exists():
        shutil.rmtree(stage_src)
    stage_src.mkdir(parents=True, exist_ok=True)

    shutil.copy2(EX_DIR / "src/main.c", stage_src / "main.c")
    shutil.copy2(ROOT / "examples/common/dpc_dbg_proto.h", stage_src / "dpc_dbg_proto.h")

    export_dir = stage_src / "dpck"
    subprocess.run(
        [
            sys.executable, "-B", str(ROOT / "tools/export/dpc_export.py"),
            "-c", str(EX_DIR / "config/zynq7020_demo_defconfig"),
            "-o", str(export_dir),
        ],
        check=True,
    )

    tcl = EX_DIR / "scripts/create_vitis_workspace.tcl"
    cmd = [str(xsct), str(tcl), str(ws), str(xsa), str(stage_src)]
    print("Running Vitis 2021.1 XSCT:", " ".join(cmd), flush=True)
    proc = subprocess.run(cmd, cwd=ws)
    shutil.rmtree(stage_src, ignore_errors=True)
    if proc.returncode != 0:
        sys.exit(proc.returncode)

    elf = ws / "dpck_zynq7020_demo/Debug/dpck_zynq7020_demo.elf"
    print(f"\nVitis 2021.1 workspace ready: {ws}")
    print(f"Compiled ELF: {elf} ({elf.stat().st_size:,} bytes)")
    print("Open Vitis 2021.1 -> File -> Switch Workspace -> select the workspace folder above.")


if __name__ == "__main__":
    main()
