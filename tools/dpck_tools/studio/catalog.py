# SPDX-License-Identifier: Apache-2.0
"""Single-source-of-truth framework example catalog and transitive dependency resolver."""

from __future__ import annotations

from collections import deque
from dataclasses import dataclass
import json
from pathlib import Path

from dpck_tools.studio.session import ConfigSummary, ROOT

CATALOG_PATH = ROOT / "examples" / "catalog.json"
MODULES_JSON_PATH = ROOT / "modules.json"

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
    board_source: str | None
    app_source: str | None
    host_source: str | None
    needs_dbg_proto: bool
    platforms: tuple[str, ...]
    cla_symbols: tuple[str, ...] = ()

    @property
    def display_label(self) -> str:
        return f"[{self.category}] {self.name}"

    @property
    def is_board_ready(self) -> bool:
        return self.board_source is not None

    def supports_platform(self, platform: str) -> bool:
        return platform in self.platforms

    def symbols_for_platform(self, platform: str | None) -> tuple[str, ...]:
        if platform == "f2837xs" and self.cla_symbols:
            return self.required_symbols + tuple(s for s in self.cla_symbols if s not in self.required_symbols)
        return self.required_symbols


@dataclass(frozen=True)
class DependencyNode:
    """One resolved Kconfig module in an example's full transitive dependency tree."""

    symbol: str
    layer: str          # "L3" | "L2" | "L1" | "CLA" | "OTHER"
    category: str
    brief: str
    direct: bool        # True = directly listed in example.required_symbols
    required_by: tuple[str, ...]
    enabled: bool       # Live status in current ConfigSummary


_MODULES_CACHE: dict[str, dict] | None = None


def load_module_graph(path: Path = MODULES_JSON_PATH) -> dict[str, dict]:
    """Load symbol -> metadata (layer, category, brief, selects) from modules.json."""
    global _MODULES_CACHE
    if path == MODULES_JSON_PATH and _MODULES_CACHE is not None:
        return _MODULES_CACHE
    raw = json.loads(path.read_text(encoding="utf-8"))
    graph = {str(m["symbol"]): m for m in raw.get("modules", [])}
    if path == MODULES_JSON_PATH:
        _MODULES_CACHE = graph
    return graph


def load_catalog(path: Path = CATALOG_PATH) -> list[ExampleEntry]:
    """Load and validate all framework examples from examples/catalog.json."""
    raw = json.loads(path.read_text(encoding="utf-8"))
    if raw.get("schema_version") not in (1, 2):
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
                board_source=str(item["board_source"]) if item.get("board_source") else None,
                app_source=str(item["app_source"]) if item.get("app_source") else None,
                host_source=str(item["host_source"]) if item.get("host_source") else None,
                needs_dbg_proto=bool(item.get("needs_dbg_proto", False)),
                platforms=tuple(str(p) for p in item.get("platforms", [])),
                cla_symbols=tuple(str(s) for s in item.get("cla_symbols", [])),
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


def resolve_full_dependency_tree(
    example: ExampleEntry,
    summary: ConfigSummary | None = None,
) -> dict[str, list[DependencyNode]]:
    """Expand transitive Kconfig select closure for `example`, grouped by layer (L3/L2/L1/CLA).

    Returns an ordered dict {"L3": [...], "L2": [...], "L1": [...], "CLA": [...]} with every
    direct AND transitive dependency, its provenance (`required_by`), brief, and live enabled status.
    """
    graph = load_module_graph()
    root_syms = example.symbols_for_platform(summary.platform if summary is not None else None)
    direct_set = set(root_syms)
    parents: dict[str, list[str]] = {sym: [] for sym in root_syms}
    queue: deque[str] = deque(root_syms)
    visited: set[str] = set(root_syms)

    while queue:
        cur = queue.popleft()
        meta = graph.get(cur)
        if not meta:
            continue
        for child in meta.get("selects", []):
            parents.setdefault(child, [])
            if cur not in parents[child]:
                parents[child].append(cur)
            if child not in visited:
                visited.add(child)
                queue.append(child)

    grouped: dict[str, list[DependencyNode]] = {"L3": [], "L2": [], "L1": [], "CLA": []}
    for sym in sorted(visited):
        meta = graph.get(sym, {})
        dtype = str(meta.get("dtype", ""))
        layer = "CLA" if dtype == "cla_f32" else str(meta.get("layer", "L3"))
        if layer not in grouped:
            grouped[layer] = []
        val = summary.values.get(sym) if summary is not None else None
        enabled = bool(val and val != "n")
        grouped[layer].append(
            DependencyNode(
                symbol=sym,
                layer=layer,
                category=str(meta.get("category", "")),
                brief=str(meta.get("brief", "")),
                direct=(sym in direct_set),
                required_by=tuple(sorted(parents.get(sym, []))),
                enabled=enabled,
            )
        )

    # Sort each layer: direct requirements first, then alphabetically
    for layer_key in grouped:
        grouped[layer_key].sort(key=lambda n: (0 if n.direct else 1, n.symbol))
    return grouped


def missing_symbols(example: ExampleEntry, summary: ConfigSummary) -> list[str]:
    """Return all missing Kconfig symbols across the full transitive dependency closure."""
    tree = resolve_full_dependency_tree(example, summary)
    missing: list[str] = []
    for layer in ("L3", "L2", "L1", "CLA"):
        for node in tree.get(layer, []):
            if not node.enabled:
                missing.append(node.symbol)
    return missing


def compute_dependency_overrides(example: ExampleEntry, platform: str | None = None) -> dict[str, str]:
    """Return symbol->'y' override dict for StudioSession (direct roots auto-select transitive deps)."""
    syms = example.symbols_for_platform(platform)
    overrides: dict[str, str] = {}
    if any(s.startswith("CLA_MOD_") for s in syms):
        overrides["ENABLE_CLA"] = "y"
    for sym in syms:
        overrides[sym] = "y"
    return overrides
