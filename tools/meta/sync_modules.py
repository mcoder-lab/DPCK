# SPDX-License-Identifier: Apache-2.0
"""DPCK Single-Source-of-Truth (SSOT) module metadata generator & verifier.

Generates and validates:
  - modules.json: canonical registry of all L1/L2/L3 & CLA modules
  - include/dpck.h: unified configuration-gated public umbrella header

Usage:
  python -B tools/meta/sync_modules.py --generate
  python -B tools/meta/sync_modules.py --check
"""

import argparse
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/kconfig"))
import dpc_kconfig  # noqa: E402

MODULES_JSON = ROOT / "modules.json"
DPCK_HEADER = ROOT / "include/dpck.h"
BRIEF_RE = re.compile(r"@brief\s+([^\n*]+)")
COMPAT_HEADERS = {
    "MOD_PI": "L2/ctrl/controller/dpc_pi.h",
}


def extract_brief(header_path, fallback):
    text = header_path.read_text(encoding="utf-8")
    match = BRIEF_RE.search(text)
    if match:
        return match.group(1).strip()
    return fallback or ""


def infer_dtype(symbol, header_rel, has_f64):
    if symbol.startswith("CLA_MOD_"):
        return "cla_f32"
    if "qmath" in header_rel:
        return "q15+q31"
    if header_rel.endswith("_q31.h"):
        return "q31"
    if header_rel.endswith("_q15.h"):
        return "q15"
    if has_f64:
        return "f32+f64"
    if header_rel.endswith("_f32.h"):
        return "f32"
    return "generic"


def discover_modules():
    kconf = dpc_kconfig.new_config()
    entries = []
    for sym in kconf.unique_defined_syms:
        name = sym.name
        if not name.startswith(("MOD_", "APP_", "CLA_MOD_")):
            continue
        kfile = ""
        prompt = ""
        for node in sym.nodes:
            if node.filename:
                kfile = Path(node.filename).as_posix()
            if node.prompt:
                prompt = node.prompt[0]
        if name.startswith("CLA_MOD_"):
            stem = "dpc_cla_" + name.removeprefix("CLA_MOD_").lower() + "_f32"
            suffix = ".cla"
            header_only = False
        else:
            mod = name[4:].lower()
            stem = f"dpc_{mod}" if name in dpc_kconfig.NON_NUMERIC_MODS else f"dpc_{mod}_f32"
            suffix = ".c"
            header_only = name in dpc_kconfig.HEADER_ONLY

        src_rel = dpc_kconfig.module_source(stem, suffix)
        hdr_rel = Path(src_rel).relative_to("src").with_suffix(".h").as_posix()
        hdr_path = ROOT / "include" / hdr_rel
        src_path = ROOT / src_rel
        if not hdr_path.is_file():
            raise ValueError(f"{name}: missing header include/{hdr_rel}")
        if (not header_only) and (not src_path.is_file()):
            raise ValueError(f"{name}: missing source {src_rel}")

        parts = Path(hdr_rel).parts
        layer = parts[0]
        category = "/".join(parts[1:-1])

        hdr_f64_rel = None
        src_f64_rel = None
        if layer in ("L1", "L2") and hdr_rel.endswith("_f32.h") and not name.startswith("CLA_MOD_"):
            cand_h = hdr_rel.replace("_f32.h", "_f64.h")
            if (ROOT / "include" / cand_h).is_file():
                hdr_f64_rel = cand_h
            if not header_only:
                cand_s = src_rel.replace("_f32.c", "_f64.c")
                if (ROOT / cand_s).is_file():
                    src_f64_rel = cand_s

        selects = sorted({
            s.name for s, _ in sym.selects
            if hasattr(s, "name") and s.name.startswith(("MOD_", "APP_", "CLA_MOD_"))
        })

        entries.append({
            "symbol": name,
            "layer": layer,
            "category": category,
            "dtype": infer_dtype(name, hdr_rel, hdr_f64_rel is not None),
            "header": hdr_rel,
            "header_f64": hdr_f64_rel,
            "source": None if header_only else src_rel,
            "source_f64": src_f64_rel,
            "header_only": header_only,
            "kconfig_file": kfile,
            "brief": extract_brief(hdr_path, prompt),
            "selects": selects,
        })

    layer_order = {"L0": 0, "L1": 1, "L2": 2, "L3": 3}
    entries.sort(key=lambda e: (
        layer_order.get(e["layer"], 9),
        1 if e["symbol"].startswith("CLA_MOD_") else 0,
        e["category"],
        e["symbol"],
    ))
    return entries


def render_modules_json(entries):
    summary = {
        "total": len(entries),
        "L1": sum(1 for e in entries if e["layer"] == "L1"),
        "L2": sum(1 for e in entries if e["layer"] == "L2" and not e["symbol"].startswith("CLA_MOD_")),
        "L3": sum(1 for e in entries if e["layer"] == "L3" and not e["symbol"].startswith("CLA_MOD_")),
        "CLA": sum(1 for e in entries if e["symbol"].startswith("CLA_MOD_")),
        "f64_mirrored": sum(1 for e in entries if e["header_f64"] is not None),
        "fixed_point": sum(1 for e in entries if "q15" in e["dtype"] or "q31" in e["dtype"]),
    }
    payload = {
        "schema_version": 1,
        "generated_by": "tools/meta/sync_modules.py",
        "summary": summary,
        "modules": entries,
    }
    return json.dumps(payload, indent=2, ensure_ascii=False) + "\n"


def render_dpck_header(entries):
    lines = [
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/** @file dpck.h",
        " *  @brief 确定当前配置下可用的公共接口（由 tools/meta/sync_modules.py 根据 modules.json 生成）。",
        " */",
        "#ifndef DPCK_H",
        "#define DPCK_H",
        "",
        '#include "L0/core/dpc_types.h"',
        '#include "L0/core/dpc_version.h"',
        "",
        "#if DPC_CFG_ENABLE_F64",
    ]
    for e in entries:
        if e["header_f64"]:
            lines.append(f"#if DPC_CFG_{e['symbol']}")
            lines.append(f'#include "{e["header_f64"]}"')
            lines.append("#endif")
    lines.append("#endif")
    lines.append("")

    for e in entries:
        if e["symbol"].startswith("CLA_MOD_"):
            continue
        hdr = COMPAT_HEADERS.get(e["symbol"], e["header"])
        lines.append(f"#if DPC_CFG_{e['symbol']}")
        lines.append(f'#include "{hdr}"')
        lines.append("#endif")

    lines.append("")
    lines.append("#endif")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--generate", action="store_true", help="Regenerate modules.json and include/dpck.h")
    mode.add_argument("--check", action="store_true", help="Verify modules.json and include/dpck.h are in sync")
    args = parser.parse_args()

    entries = discover_modules()
    json_text = render_modules_json(entries)
    hdr_text = render_dpck_header(entries)

    if args.generate:
        MODULES_JSON.write_text(json_text, encoding="utf-8", newline="\n")
        DPCK_HEADER.write_text(hdr_text, encoding="utf-8", newline="\n")
        print(f"Synced SSOT: {len(entries)} modules -> modules.json & include/dpck.h")
        return

    errors = []
    if (not MODULES_JSON.is_file()) or (MODULES_JSON.read_text(encoding="utf-8") != json_text):
        errors.append("modules.json is out of sync (run: python -B tools/meta/sync_modules.py --generate)")
    if (not DPCK_HEADER.is_file()) or (DPCK_HEADER.read_text(encoding="utf-8") != hdr_text):
        errors.append("include/dpck.h is out of sync (run: python -B tools/meta/sync_modules.py --generate)")

    # Also verify no orphaned public module headers exist outside L0 / compatibility wrappers
    tracked_headers = {"dpck.h", "L2/ctrl/controller/dpc_pi.h"}
    for e in entries:
        tracked_headers.add(e["header"])
        if e["header_f64"]:
            tracked_headers.add(e["header_f64"])
    for h in sorted((ROOT / "include").rglob("*.h")):
        rel = h.relative_to(ROOT / "include").as_posix()
        if rel.startswith("L0/"):
            continue
        if rel not in tracked_headers:
            errors.append(f"untracked public header: include/{rel}")

    if errors:
        sys.exit("\n".join(errors))
    print(f"SSOT check passed: {len(entries)} modules in sync across Kconfig, modules.json, and include/dpck.h")


if __name__ == "__main__":
    main()
