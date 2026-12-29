# SPDX-License-Identifier: Apache-2.0
"""Generate/check f64 mirrors of all L1/L2 f32 C APIs for M2."""

import argparse
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
# Only L1/L2 CPU APIs: do not translate CLA-specific headers or L3 applications.
F32_FILES = tuple(
    path.relative_to(ROOT).as_posix()
    for folder in ("include/L1", "include/L2", "src/L1", "src/L2")
    for path in sorted((ROOT / folder).rglob("dpc_*_f32.*"))
    if path.suffix in (".h", ".c") and not path.name.startswith("dpc_cla_")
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
    content = re.sub(r"\bfabsf(?=\s*\()", "fabs", content)
    content = content.replace("_f32", "_f64").replace("_F32", "_F64")
    content = content.replace('"L0/core/dpc_math_backend.h"', '"L0/core/dpc_math_backend_f64.h"')
    content = re.sub(r"\bFLT_MANT_DIG\b", "DBL_MANT_DIG", content)
    content = re.sub(r"\bFLT_MAX\b", "DBL_MAX", content)
    content = re.sub(r"\bFLT_MIN\b", "DBL_MIN", content)
    content = re.sub(r"\bFLT_EPSILON\b", "DBL_EPSILON", content)
    # The translated double-precision path is CPU-only, including on F28377S.
    content = content.replace("支持 CLA", "仅 CPU 双精度执行")
    content = content.replace("CLA 由移植层提供固定阶数多项式。", "双精度仅在 CPU 计算。")
    content = content.replace("CLA 上由 BSP", "CPU 上由 BSP")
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
