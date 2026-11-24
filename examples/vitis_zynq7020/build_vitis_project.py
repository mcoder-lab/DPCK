# SPDX-License-Identifier: Apache-2.0
"""Generate and build a native Xilinx Vitis workspace from a user-provided Zynq-7000 .xsa file."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys

EX_DIR = Path(__file__).resolve().parent
ROOT = EX_DIR.parents[1]
sys.path.insert(0, str(ROOT / "tools"))

from dpck_tools.studio.exporters import detect_xsct  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ws", default=str(ROOT / "build/vitis_zynq7020_ws"), help="Output Vitis workspace")
    parser.add_argument("--xsa", required=True, help="Path to your Vivado-exported Zynq-7000 .xsa file")
    parser.add_argument("--xsct", default="", help="Optional path to Vitis xsct.bat/xsct (auto-detected if omitted)")
    args = parser.parse_args()

    xsa = Path(args.xsa).resolve()
    if not xsa.is_file():
        sys.exit(f"XSA file not found: {xsa}")

    xsct = Path(args.xsct) if args.xsct else detect_xsct()
    if xsct is None or not xsct.is_file():
        sys.exit("Vitis xsct not found automatically; pass --xsct <path/to/xsct.bat>")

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
    print("Running Vitis XSCT:", " ".join(cmd), flush=True)
    proc = subprocess.run(cmd, cwd=ws)
    shutil.rmtree(stage_src, ignore_errors=True)
    if proc.returncode != 0:
        sys.exit(proc.returncode)

    elf = ws / "dpck_zynq7020_demo/Debug/dpck_zynq7020_demo.elf"
    print(f"\nVitis workspace ready: {ws}")
    print(f"Compiled ELF: {elf} ({elf.stat().st_size:,} bytes)")
    print("Open Vitis IDE -> File -> Switch Workspace -> select the workspace folder above.")


if __name__ == "__main__":
    main()
