# SPDX-License-Identifier: Apache-2.0
"""Generate/check f64 mirrors of the M0 f32 PI slice. f64 is not a M0 public option."""

import argparse
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
F32_FILES = (
    "include/L1/math/dpc_basic_f32.h",
    "include/L2/ctrl/controller/dpc_pi_f32.h",
    "src/L2/ctrl/controller/dpc_pi_f32.c",
)
FLOAT_LITERAL = re.compile(r"\b(\d+\.\d+(?:[eE][+-]?\d+)?)f\b")
F32_ONLY = re.compile(
    r"^[ \t]*/\* DPC_GEN_F32_ONLY_BEGIN \*/\n.*?^[ \t]*/\* DPC_GEN_F32_ONLY_END \*/\n",
    re.MULTILINE | re.DOTALL,
)


def translate(source):
    content = source.read_text(encoding="utf-8")
    content = F32_ONLY.sub("", content)
    if re.search(r"DPC_GEN_F32_ONLY_(BEGIN|END)", content):
        raise ValueError(f"unterminated f32-only block: {source}")
    content = FLOAT_LITERAL.sub(r"\1", content)
    content = content.replace("_f32", "_f64").replace("_F32", "_F64")
    content = re.sub(r"\bFLT_MAX\b", "DBL_MAX", content)
    content = content.replace("单精度", "双精度")
    first_line, _, rest = content.partition("\n")
    return f"{first_line}\n/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 {source.name}。 */\n{rest}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    stale = []
    for relative in F32_FILES:
        target = ROOT / relative.replace("_f32", "_f64")
        content = translate(ROOT / relative).encode("utf-8")
        if target.is_file() and target.read_bytes() == content:
            continue
        if args.check:
            stale.append(target.relative_to(ROOT).as_posix())
        else:
            target.write_bytes(content)
    if stale:
        sys.exit("Generated files differ: " + ", ".join(stale))


if __name__ == "__main__":
    main()
