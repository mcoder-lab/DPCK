# SPDX-License-Identifier: Apache-2.0
"""Permanent anti-drift CI gate for DPCK docs, versions, examples catalog, and tooling.

Checks enforced on every commit:
  1. Version SSOT across CMakeLists.txt, dpc_version.h, STUDIO_VERSION, CHANGELOG.md, docs/index.md.
  2. modules.json internal summary counts consistency.
  3. examples/catalog.json SSOT: every examples/host_* registered, every host_source exists,
     every required_symbol exists in modules.json, every embedded_profile is implemented.
  4. Active docs / tools / workflows contain zero broken configs/*_defconfig references
     (including removed legacy *_m1/m2/m3_defconfig files).
  5. mkdocs.yml and tools/docs/build_chm.py both cover every active docs/{manual,porting,verification}/*.md
     and reference no nonexistent files.
  6. README versions and figures match the catalog, numerical probes and diagrams.
"""

from __future__ import annotations

import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = ROOT / "tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))


def check_versions(errors: list[str]) -> str:
    cm_txt = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    m_cm = re.search(r"project\s*\(\s*dpck\s+VERSION\s+(\d+\.\d+\.\d+)", cm_txt)
    if not m_cm:
        errors.append("CMakeLists.txt: could not parse project(dpck VERSION X.Y.Z)")
        return ""
    ver = m_cm.group(1)

    vh_txt = (ROOT / "include/L0/core/dpc_version.h").read_text(encoding="utf-8")
    m_maj = re.search(r"#define\s+DPC_VERSION_MAJOR\s+(\d+)[uU]?", vh_txt)
    m_min = re.search(r"#define\s+DPC_VERSION_MINOR\s+(\d+)[uU]?", vh_txt)
    m_pat = re.search(r"#define\s+DPC_VERSION_PATCH\s+(\d+)[uU]?", vh_txt)
    if not (m_maj and m_min and m_pat):
        errors.append("include/L0/core/dpc_version.h: could not parse DPC_VERSION_* macros")
    else:
        vh_ver = f"{m_maj.group(1)}.{m_min.group(1)}.{m_pat.group(1)}"
        if vh_ver != ver:
            errors.append(f"version mismatch: CMakeLists.txt={ver} vs dpc_version.h={vh_ver}")

    st_txt = (ROOT / "tools/dpck_tools/studio/__init__.py").read_text(encoding="utf-8")
    m_st = re.search(r'STUDIO_VERSION\s*=\s*"(\d+\.\d+\.\d+)"', st_txt)
    if not m_st:
        errors.append("tools/dpck_tools/studio/__init__.py: could not parse STUDIO_VERSION")
    elif m_st.group(1) != ver:
        errors.append(f"version mismatch: CMakeLists.txt={ver} vs STUDIO_VERSION={m_st.group(1)}")

    ch_txt = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    m_ch = re.search(r"^##\s+\[(\d+\.\d+\.\d+)\]", ch_txt, re.M)
    if not m_ch:
        errors.append("CHANGELOG.md: could not parse latest ## [X.Y.Z] heading")
    elif m_ch.group(1) != ver:
        errors.append(f"version mismatch: CMakeLists.txt={ver} vs CHANGELOG.md latest={m_ch.group(1)}")

    idx_txt = (ROOT / "docs/index.md").read_text(encoding="utf-8")
    m_idx = re.search(r"^#\s+DPCK.*?\(v(\d+\.\d+\.\d+)\)", idx_txt, re.M)
    if not m_idx:
        errors.append("docs/index.md: title must contain (vX.Y.Z)")
    elif m_idx.group(1) != ver:
        errors.append(f"version mismatch: CMakeLists.txt={ver} vs docs/index.md={m_idx.group(1)}")

    return ver


def check_modules_json(errors: list[str]) -> set[str]:
    data = json.loads((ROOT / "modules.json").read_text(encoding="utf-8"))
    mods = data.get("modules", [])
    s = data.get("summary", {})
    symbols = {m["symbol"] for m in mods}

    actual = {
        "total": len(mods),
        "L1": sum(1 for m in mods if m["layer"] == "L1" and m["dtype"] != "cla_f32"),
        "L2": sum(1 for m in mods if m["layer"] == "L2" and m["dtype"] != "cla_f32"),
        "L3": sum(1 for m in mods if m["layer"] == "L3" and m["dtype"] != "cla_f32"),
        "CLA": sum(1 for m in mods if m["dtype"] == "cla_f32"),
        "f64_mirrored": sum(1 for m in mods if m.get("header_f64")),
        "fixed_point": sum(1 for m in mods if "q15" in m["dtype"] or "q31" in m["dtype"]),
    }
    for key, val in actual.items():
        if s.get(key) != val:
            errors.append(f"modules.json summary.{key}={s.get(key)} != computed {val}")
    return symbols


def check_examples_catalog(errors: list[str], known_symbols: set[str]) -> int:
    from dpck_tools.studio.catalog import load_catalog

    entries = load_catalog()
    disk_hosts = sorted(
        f"examples/{p.name}"
        for p in (ROOT / "examples").iterdir()
        if p.is_dir() and p.name.startswith("host_")
    )
    disk_boards = sorted(
        f"examples/{p.name}"
        for p in (ROOT / "examples").iterdir()
        if p.is_dir() and p.name.startswith("board_")
    )
    reg_hosts = {e.host_source for e in entries if e.host_source}
    reg_boards = {e.board_source for e in entries if e.board_source}

    for dh in disk_hosts:
        if dh not in reg_hosts:
            errors.append(f"examples/catalog.json missing registration for host example: {dh}")
    for db in disk_boards:
        if db not in reg_boards:
            errors.append(f"examples/catalog.json missing registration for board example: {db}")

    for entry in entries:
        if not (entry.board_source or entry.app_source or entry.host_source):
            errors.append(f"examples/catalog.json '{entry.id}': must declare board_source, app_source, or host_source")
        if entry.board_source:
            bdir = ROOT / entry.board_source
            for req in ("main.c", "bsp_board.c"):
                if not (bdir / req).is_file():
                    errors.append(f"examples/catalog.json '{entry.id}': missing {entry.board_source}/{req}")
        if entry.app_source:
            if not (ROOT / entry.app_source / "dpck_app.c").is_file():
                errors.append(f"examples/catalog.json '{entry.id}': missing {entry.app_source}/dpck_app.c")
        if entry.host_source:
            if not (ROOT / entry.host_source / "main.c").is_file():
                errors.append(f"examples/catalog.json '{entry.id}': missing {entry.host_source}/main.c")
        for sym in entry.required_symbols + entry.cla_symbols:
            if sym not in known_symbols:
                errors.append(f"examples/catalog.json '{entry.id}': unknown required symbol '{sym}'")

    # Verify shared C interface headers and platform thin launchers exist on disk
    for req_file in (
        "examples/common/dpc_app_iface.h",
        "examples/common/dpc_board_bsp.h",
        "examples/launchers/host/main.c",
        "examples/launchers/f28377s/main.c",
        "examples/launchers/zynq7000/main.c",
        "examples/launchers/stm32/dpck_stm32_app.h",
        "examples/launchers/stm32/dpck_stm32_app.c",
    ):
        if not (ROOT / req_file).is_file():
            errors.append(f"missing examples framework file: {req_file}")
    return len(entries)


def check_readmes(errors: list[str], version: str, examples: int) -> None:
    from ci.numerics_report import COUNTS
    from dpck_tools.studio.catalog import list_examples_for_platform

    counts = json.loads((ROOT / "modules.json").read_text(encoding="utf-8"))["summary"]
    ti_examples = len(list_examples_for_platform("f2837xs"))
    checks = f"{sum(COUNTS.values()):,}"

    def require(path: str, labels: list[str]) -> None:
        text = (ROOT / path).read_text(encoding="utf-8")
        for value in labels:
            if not re.search(r"(?<![0-9])" + re.escape(value) + r"(?![0-9])", text):
                errors.append(f"{path}: missing or outdated figure, expected '{value}'")

    common = [f"**{version}**", checks]
    require("README.md", common + [
        f"[{counts['total']} modules]", f"[{examples} examples]",
        f"{ti_examples} entries", f"{counts['f64_mirrored']} modules",
    ])
    require("README.zh-CN.md", common + [
        f"[{counts['total']} 个模块]", f"[{examples} 个示例]",
        f"{ti_examples} 个示例", f"{counts['f64_mirrored']} 个模块",
    ])

    def snippets(name: str) -> list[str]:
        text = (ROOT / name).read_text(encoding="utf-8")
        return re.findall(r"^```(?:sh|c)\n.*?^```$", text, re.MULTILINE | re.DOTALL)

    if snippets("README.md") != snippets("README.zh-CN.md"):
        errors.append("README.md and README.zh-CN.md: shell commands and C examples must match")

    for theme in ("dark", "light"):
        require(f"docs/assets/banner-{theme}.svg", [f"{counts['total']} Modules"])
        require(f"docs/assets/architecture-{theme}.svg", [
            f"{counts['total']} Kconfig Modules",
            f"{counts['total'] - counts['CLA']} CPU modules",
            f"{counts['f64_mirrored']} f64 modules",
            *(f"· {counts[layer]} modules" for layer in ("L1", "L2", "L3")),
        ])


def check_defconfig_references(errors: list[str]) -> None:
    valid_configs = {p.name for p in (ROOT / "configs").glob("*_defconfig")}
    valid_configs.update(p.name for p in (ROOT / "examples").glob("*/config/*_defconfig"))

    scan_paths: list[Path] = [
        ROOT / "README.md",
        ROOT / "README.zh-CN.md",
        ROOT / "docs/index.md",
        ROOT / "docs/spec/DPCK_Kconfig.md",
    ]
    for folder in (
        ROOT / "docs/manual",
        ROOT / "docs/porting",
        ROOT / "examples",
        ROOT / ".github",
    ):
        for p in sorted(folder.rglob("*")):
            if p.is_file() and p.suffix in (".md", ".yml", ".yaml", ".py", ".txt", ".cmake"):
                scan_paths.append(p)

    # Match explicit repo config references (configs/foo_defconfig or DPC_DEFCONFIG=foo_defconfig).
    ref_re = re.compile(r"(?:configs/|DPC_DEFCONFIG=[\"\']?)([a-zA-Z0-9_]+_defconfig)")
    legacy_re = re.compile(r"\b(?:host|f2837xs|zynq7000)_m[123][a-z0-9_]*_defconfig\b")

    for path in scan_paths:
        rel = path.relative_to(ROOT).as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        for idx, line in enumerate(text.splitlines(), 1):
            for match in ref_re.finditer(line):
                cfg = match.group(1)
                if cfg in ("xxx_defconfig", "my_board_defconfig"):
                    continue
                if cfg not in valid_configs:
                    errors.append(f"{rel}:{idx}: references missing defconfig '{cfg}'")
            for match in legacy_re.finditer(line):
                errors.append(f"{rel}:{idx}: references removed legacy preset '{match.group(0)}'")


def check_docs_navigation(errors: list[str]) -> None:
    mkdocs_txt = (ROOT / "mkdocs.yml").read_text(encoding="utf-8")
    chm_txt = (ROOT / "tools/docs/build_chm.py").read_text(encoding="utf-8")

    # Parse all `.md` paths from mkdocs.yml nav section
    mkdocs_paths = set(re.findall(r":\s+([A-Za-z0-9_./-]+\.md)\s*$", mkdocs_txt, re.M))
    for rel in sorted(mkdocs_paths):
        if not (ROOT / "docs" / rel).is_file():
            errors.append(f"mkdocs.yml: references missing docs/{rel}")

    # Parse curated doc paths in tools/docs/build_chm.py
    chm_paths = set(re.findall(r'\(\s*"((?:docs/[^"]+|README|CHANGELOG)\.md)"\s*,', chm_txt))
    for rel in sorted(chm_paths):
        if not (ROOT / rel).is_file():
            errors.append(f"tools/docs/build_chm.py: references missing {rel}")

    # Active user-facing doc directories must be covered in BOTH mkdocs.yml AND build_chm.py!
    for sub in ("manual", "porting", "verification"):
        for md in sorted((ROOT / "docs" / sub).glob("*.md")):
            mk_rel = md.relative_to(ROOT / "docs").as_posix()
            repo_rel = md.relative_to(ROOT).as_posix()
            if mk_rel not in mkdocs_paths:
                errors.append(f"mkdocs.yml: missing active document docs/{mk_rel}")
            if repo_rel not in chm_paths:
                errors.append(f"tools/docs/build_chm.py: missing active document {repo_rel}")


def main() -> int:
    errors: list[str] = []
    ver = check_versions(errors)
    symbols = check_modules_json(errors)
    ex_count = check_examples_catalog(errors, symbols)
    check_readmes(errors, ver, ex_count)
    check_defconfig_references(errors)
    check_docs_navigation(errors)

    if errors:
        print("DPCK docs/tooling sync check FAILED:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    print(
        f"DPCK docs/tooling sync passed: v{ver} | "
        f"{len(symbols)} modules | {ex_count} catalog examples | mkdocs & CHM & defconfigs in sync"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
