# SPDX-License-Identifier: Apache-2.0
"""Single-source-of-truth framework example catalog loader for DPCK Studio & CLI."""

from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path

from dpck_tools.studio.session import ConfigSummary, ROOT

CATALOG_PATH = ROOT / "examples" / "catalog.json"

NO_STARTER_ID = "none"
NO_STARTER_LABEL = "仅导出裁剪库（不生成示例主程序）"


@dataclass(frozen=True)
class ExampleEntry:
    """One selectable framework example defined in examples/catalog.json."""

    id: str
    name: str
    category: str
    description: str
    required_symbols: tuple[str, ...]
    host_source: str | None
    needs_dbg_proto: bool
    embedded_profile: str
    platforms: tuple[str, ...]

    @property
    def display_label(self) -> str:
        return f"[{self.category}] {self.name}"

    def supports_platform(self, platform: str) -> bool:
        return platform in self.platforms


def load_catalog(path: Path = CATALOG_PATH) -> list[ExampleEntry]:
    """Load and validate all framework examples from examples/catalog.json."""
    raw = json.loads(path.read_text(encoding="utf-8"))
    if raw.get("schema_version") != 1:
        raise ValueError(f"Unsupported examples/catalog.json schema_version: {raw.get('schema_version')}")
    entries: list[ExampleEntry] = []
    seen_ids: set[str] = set()
    for item in raw.get("examples", []):
        eid = str(item["id"]).strip()
        if not eid or eid in seen_ids or eid == NO_STARTER_ID:
            raise ValueError(f"Invalid or duplicate example id in catalog.json: {eid!r}")
        seen_ids.add(eid)
        entries.append(
            ExampleEntry(
                id=eid,
                name=str(item["name"]),
                category=str(item["category"]),
                description=str(item["description"]),
                required_symbols=tuple(str(s) for s in item.get("required_symbols", [])),
                host_source=str(item["host_source"]) if item.get("host_source") else None,
                needs_dbg_proto=bool(item.get("needs_dbg_proto", False)),
                embedded_profile=str(item.get("embedded_profile", "minimal")),
                platforms=tuple(str(p) for p in item.get("platforms", [])),
            )
        )
    return entries


def list_examples_for_platform(platform: str | None = None) -> list[ExampleEntry]:
    """Return catalog entries filtered to a platform (or all entries if platform is None)."""
    entries = load_catalog()
    if platform is None:
        return entries
    return [entry for entry in entries if entry.supports_platform(platform)]


def get_example(example_id: str) -> ExampleEntry:
    """Look up an example by id, raising KeyError with helpful options if unknown."""
    for entry in load_catalog():
        if entry.id == example_id:
            return entry
    available = ", ".join(e.id for e in load_catalog())
    raise KeyError(f"未知的示例 ID：{example_id!r}（可选：{available}）")


def missing_symbols(example: ExampleEntry, summary: ConfigSummary) -> list[str]:
    """Return required Kconfig symbol names that are not currently enabled in summary."""
    missing: list[str] = []
    for sym in example.required_symbols:
        val = summary.values.get(sym)
        if not val or val == "n":
            missing.append(sym)
    return missing


def compute_dependency_overrides(example: ExampleEntry) -> dict[str, str]:
    """Return symbol->'y' override dict for StudioSession.apply_symbol_overrides()."""
    return {sym: "y" for sym in example.required_symbols}
