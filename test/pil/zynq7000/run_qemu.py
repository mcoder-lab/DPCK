# SPDX-License-Identifier: Apache-2.0
"""Run the ARMv7-A ELF on QEMU's Zynq-7000 model and require a success marker."""

import argparse
from pathlib import Path
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("qemu")
    parser.add_argument("elf", type=Path)
    parser.add_argument("--require-m1", action="store_true")
    parser.add_argument("--require-m2", action="store_true")
    parser.add_argument("--require-m2-full", action="store_true")
    parser.add_argument("--require-m3-dab", action="store_true")
    parser.add_argument("--require-m3-full", action="store_true")
    args = parser.parse_args()
    result = subprocess.run(
        [args.qemu, "-M", "xilinx-zynq-a9", "-smp", "1", "-m", "128M",
         "-display", "none", "-serial", "none", "-monitor", "none",
         "-semihosting-config", "enable=on,target=native",
         "-device", f"loader,file={args.elf.resolve()},cpu-num=0"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=160, check=False,
    )
    print(result.stdout, end="")
    marker = ("DPCK M3 FULL PASS" if args.require_m3_full else
              "DPCK M3 DAB SPS PASS" if args.require_m3_dab else
              "DPCK M2 FULL PASS" if args.require_m2_full else
              "DPCK M2 GRID PASS" if args.require_m2 else
              "DPCK M1 PASS" if args.require_m1 else "DPCK ZYNQ PI PASS")
    return 0 if result.returncode == 0 and marker in result.stdout else 1


if __name__ == "__main__":
    sys.exit(main())
