# SPDX-License-Identifier: Apache-2.0
"""Kconfig session management, preset catalog, guiconfig launcher, and config summaries."""

from __future__ import annotations

from dataclasses import dataclass, field
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from typing import Any

def resolve_repo_root() -> Path:
    """Locate the DPCK repository root in both source-tree and PyInstaller frozen modes."""
    env_root = os.environ.get("DPCK_ROOT")
    if env_root:
        cand = Path(env_root).resolve()
        if (cand / "modules.json").is_file():
            return cand
    if getattr(sys, "frozen", False):
        exe_dir = Path(sys.executable).resolve().parent
        for cand in (exe_dir, exe_dir.parent):
            if (cand / "modules.json").is_file():
                return cand
        return exe_dir
    return Path(__file__).resolve().parents[3]


def kconfig_command(*args: str | Path) -> list[str]:
    """Build the subprocess command to invoke dpc_kconfig in source or frozen mode."""
    str_args = [str(a) for a in args]
    if getattr(sys, "frozen", False):
        return [sys.executable, "--run-kconfig", *str_args]
    return [sys.executable, "-B", str(KCONFIG_SCRIPT), *str_args]


ROOT = resolve_repo_root()
KCONFIG_SCRIPT = ROOT / "tools" / "kconfig" / "dpc_kconfig.py"
MODULES_JSON = ROOT / "modules.json"
CONFIGS_DIR = ROOT / "configs"
PREFS_PATH = Path.home() / ".dpck_studio.json"


@dataclass(frozen=True)
class PresetInfo:
    """User-friendly descriptor for a defconfig preset."""

    name: str
    path: Path
    platform: str
    title: str
    description: str
    priority: int = 50

    @property
    def display_label(self) -> str:
        return f"{self.title}  ({self.name})"


@dataclass(frozen=True)
class ModuleEntry:
    """Enabled module metadata derived from modules.json."""

    symbol: str
    layer: str
    category: str
    dtype: str
    header: str
    brief: str


@dataclass
class ConfigSummary:
    """Parsed and verified summary of the current Kconfig session."""

    platform: str
    platform_label: str
    zynq_core: str
    cortex_m_core: str
    trig_backend: str
    trig_backend_label: str
    enable_f64: bool
    enable_cla: bool
    ramfunc_enabled: bool
    fastdata_enabled: bool
    config_hash: str
    cpu_sources: list[str]
    cla_sources: list[str]
    enabled_modules: list[ModuleEntry]
    values: dict[str, Any]
    layer_counts: dict[str, int] = field(default_factory=dict)
    warnings: list[str] = field(default_factory=list)


_PRESET_META: dict[str, tuple[str, str, int]] = {
    # TI F28377S
    "f2837xs_all_defconfig": (
        "【推荐】F28377S 全量版（含全部电源/电机模块 + TMU0 + CLA1）",
        "适合大多数用户起步：包含全量 L1/L2 算法、L3 电源与电机应用，启用 TMU0 硬件三角与 CLA1。",
        1,
    ),
    "f2837xs_defconfig": (
        "F28377S 精简入门版（仅 PI 控制器 + TMU0 + CLA1）",
        "体积极小，适合仅需核心 PI/基础架构、再按需勾选模块的工程。",
        2,
    ),
    # Xilinx Zynq-7000
    "zynq7000_cpu0_all_defconfig": (
        "【推荐】Zynq-7000 CPU0 全量版（含全部电源/电机模块 + POLY + f64）",
        "推荐单核/主核起步：Cortex-A9 CPU0 裸机全量模块，启用高速多项式三角后端与双精度。",
        1,
    ),
    "zynq7000_cpu0_baremetal_defconfig": (
        "Zynq-7000 CPU0 精简入门版（仅核心 PI）",
        "最小裸机配置，适合从零勾选所需算法。",
        2,
    ),
    "zynq7000_cpu1_all_defconfig": (
        "Zynq-7000 CPU1 全量版（双核 AMP 从核实时控制）",
        "运行在 Cortex-A9 CPU1（如 CPU0 跑通信/Linux，CPU1 专跑实时控制环）。",
        10,
    ),
    "zynq7000_cpu1_baremetal_defconfig": (
        "Zynq-7000 CPU1 精简入门版",
        "CPU1 从核最小裸机配置。",
        11,
    ),
    # ARM Cortex-M (STM32G4 / F4 / H7)
    "cortex_m4f_all_defconfig": (
        "【推荐】STM32G4 / F4 全量版（Cortex-M4F 单精度 + POLY + .RamFunc）",
        "适合 STM32G474 / STM32F407 等数字电源与电机控制 MCU：全量算法，f32 单精度零软件模拟。",
        1,
    ),
    "cortex_m7f_all_defconfig": (
        "【推荐】STM32H7 全量版（Cortex-M7F 双精度 FPU + f64 + .RamFunc）",
        "适合 STM32H743 / STM32H723 等高端 MCU：启用硬件 FPv5-D16 双精度，默认开启 f32 + f64。",
        2,
    ),
    "cortex_m4f_defconfig": (
        "STM32G4 / F4 精简入门版（仅核心 PI + POLY）",
        "体积极小，适合按需勾选模块的入门工程。",
        3,
    ),
    "cortex_m4f_foc_defconfig": (
        "STM32G4 / F4 电机 FOC 专项（FOC + SMO + MTPA/FW + BLDC + Q15/Q31）",
        "面向永磁同步与无刷电机驱动，包含浮点 FOC、无感滑模观测器与定点 Q15/Q31 模块。",
        4,
    ),
    "cortex_m4f_power_defconfig": (
        "STM32G4 / F4 数字电源专项（Buck + PFC + DAB + LLC + FSM）",
        "面向数字电源拓扑，集成同步 Buck、图腾柱 PFC、DAB 移相、LLC 谐振与状态机。",
        5,
    ),
    # Host PC
    "host_all_defconfig": (
        "【推荐】PC 主机全量版（全量 L1/L2/L3 模块 + f64 双精度）",
        "适合 PC 上做 C99 闭环仿真、算法验证与上位机联调。",
        1,
    ),
    "host_sim_defconfig": (
        "PC 主机轻量仿真版（精简 PI + SIL）",
        "最轻量的 PC 仿真配置，编译极快。",
        2,
    ),
    "host_poly_defconfig": (
        "PC 主机高速多项式数学版（验证 POLY 后端）",
        "在 PC 上提前验证与嵌入式一致的多项式三角函数精度。",
        3,
    ),
    "host_dab_only_defconfig": (
        "PC 主机单拓扑裁剪版（DAB 移相专项）",
        "演示零冗余单拓扑按需裁剪配置。",
        4,
    ),
}

_DEMO_PRESETS: list[tuple[str, Path, str, str, str, int]] = [
    (
        "f28377s_demo_defconfig",
        ROOT / "examples" / "ccs_f28377s" / "config" / "f28377s_demo_defconfig",
        "f2837xs",
        "F28377S 官方 Demo 预设（Buck + CLA1 + 示波录波）",
        "与 examples/ccs_f28377s 示例工程完全一致的精选配置。",
        0,
    ),
    (
        "zynq7020_demo_defconfig",
        ROOT / "examples" / "vitis_zynq7020" / "config" / "zynq7020_demo_defconfig",
        "zynq7000",
        "Zynq-7020 官方 Demo 预设（Buck + FSM + 示波录波）",
        "与 examples/vitis_zynq7020 示例工程完全一致的精选配置。",
        0,
    ),
]


_dpc_kconfig_mod = None
_modules_catalog_cache: dict[str, dict[str, Any]] | None = None


def load_dpc_kconfig_module():
    """Import tools/kconfig/dpc_kconfig.py once as a helper module."""
    global _dpc_kconfig_mod
    if _dpc_kconfig_mod is None:
        spec = importlib.util.spec_from_file_location("dpck_kconfig_cli", KCONFIG_SCRIPT)
        if spec is None or spec.loader is None:
            raise RuntimeError(f"无法加载 Kconfig 脚本：{KCONFIG_SCRIPT}")
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        _dpc_kconfig_mod = mod
    return _dpc_kconfig_mod


def load_modules_catalog() -> dict[str, dict[str, Any]]:
    """Read modules.json into a symbol -> metadata map."""
    global _modules_catalog_cache
    if _modules_catalog_cache is None:
        if MODULES_JSON.is_file():
            data = json.loads(MODULES_JSON.read_text(encoding="utf-8"))
            _modules_catalog_cache = {
                entry["symbol"]: entry for entry in data.get("modules", [])
            }
        else:
            _modules_catalog_cache = {}
    return _modules_catalog_cache


def discover_presets(platform: str | None = None) -> list[PresetInfo]:
    """Return sorted presets, optionally filtered by target platform."""
    presets: list[PresetInfo] = []

    for name, path, plat, title, desc, prio in _DEMO_PRESETS:
        if path.is_file() and (platform is None or plat == platform):
            presets.append(PresetInfo(name, path, plat, title, desc, prio))

    if CONFIGS_DIR.is_dir():
        for path in sorted(CONFIGS_DIR.glob("*_defconfig")):
            name = path.name
            if name.startswith("f2837xs"):
                plat = "f2837xs"
            elif name.startswith("zynq7000"):
                plat = "zynq7000"
            elif name.startswith("cortex_m"):
                plat = "cortex_m"
            elif name.startswith("host"):
                plat = "host"
            else:
                plat = "host"
            if platform is not None and plat != platform:
                continue
            title, desc, prio = _PRESET_META.get(
                name,
                (name.removesuffix("_defconfig"), f"预设配置文件：{name}", 50),
            )
            presets.append(PresetInfo(name, path, plat, title, desc, prio))

    presets.sort(key=lambda item: (item.priority, item.name))
    return presets


def default_preset_for_platform(platform: str) -> PresetInfo:
    """Return the recommended default preset for a target platform."""
    presets = discover_presets(platform)
    if not presets:
        raise FileNotFoundError(f"未找到平台 {platform} 的预设配置文件")
    # Prefer the first priority==1 recommended preset when available.
    for preset in presets:
        if preset.priority == 1:
            return preset
    return presets[0]


def load_preferences() -> dict[str, Any]:
    """Load persisted user preferences (export path, XSA, tool paths)."""
    if not PREFS_PATH.is_file():
        return {}
    try:
        data = json.loads(PREFS_PATH.read_text(encoding="utf-8"))
        return data if isinstance(data, dict) else {}
    except (OSError, json.JSONDecodeError):
        return {}


def save_preferences(prefs: dict[str, Any]) -> None:
    """Persist user preferences safely; never raise on read-only environments."""
    try:
        PREFS_PATH.write_text(
            json.dumps(prefs, ensure_ascii=False, indent=2) + "\n",
            encoding="utf-8",
        )
    except OSError:
        pass


class StudioSession:
    """Holds an isolated .config working directory for interactive editing and export."""

    def __init__(self, work_dir: Path | None = None) -> None:
        self._owns_dir = work_dir is None
        if work_dir is None:
            self.work_dir = Path(tempfile.mkdtemp(prefix="dpck-studio-"))
        else:
            self.work_dir = Path(work_dir).resolve()
            self.work_dir.mkdir(parents=True, exist_ok=True)
        self.dotconfig = self.work_dir / ".config"
        self.seed_path: Path | None = None
        self.summary: ConfigSummary | None = None

    def cleanup(self) -> None:
        if self._owns_dir and self.work_dir.exists():
            shutil.rmtree(self.work_dir, ignore_errors=True)

    def load_config_file(self, config_path: Path) -> ConfigSummary:
        """Load a defconfig or .config into the isolated session and generate manifests."""
        cfg = Path(config_path).resolve()
        if not cfg.is_file():
            raise FileNotFoundError(f"配置文件不存在：{cfg}")
        cli = load_dpc_kconfig_module()
        kconf = cli.new_config()
        kconf.load_config(str(cfg))
        cli.verify(kconf)
        cli.generate(kconf, self.work_dir)
        kconf.write_config(str(self.dotconfig), save_old=False)
        self.seed_path = cfg
        self.summary = self._summarize(kconf)
        return self.summary

    def reset_to_clean_platform(
        self,
        platform: str,
        *,
        preserve_platform_opts: bool = False,
    ) -> ConfigSummary:
        """Reset session to a clean zero-module baseline for the given target platform.

        Enables ONLY the target platform choice and its recommended math/section defaults,
        with 0 L1/L2/L3/CLA algorithm modules enabled.
        """
        prev = self.summary if preserve_platform_opts else None
        cli = load_dpc_kconfig_module()
        kconf = cli.new_config()

        def _choose(sym_name: str) -> None:
            sym = kconf.syms.get(sym_name)
            if sym is None:
                return
            if sym.choice is not None:
                for peer in sym.choice.syms:
                    if peer is not sym:
                        peer.unset_value()
            sym.set_value("y")

        if platform == "f2837xs":
            _choose("PLATFORM_F2837XS")
            if prev is not None and prev.platform == "f2837xs":
                kconf.syms["ENABLE_F64"].set_value("y" if prev.enable_f64 else "n")
                kconf.syms["ENABLE_CLA"].set_value("y" if prev.enable_cla else "n")
                kconf.syms["SECT_RAMFUNC_ENABLE"].set_value("y" if prev.ramfunc_enabled else "n")
        elif platform == "zynq7000":
            _choose("PLATFORM_ZYNQ7000")
            if prev is not None and prev.platform == "zynq7000":
                _choose("CORE_CPU1" if prev.zynq_core == "CPU1" else "CORE_CPU0")
                kconf.syms["ENABLE_F64"].set_value("y" if prev.enable_f64 else "n")
                kconf.syms["SECT_RAMFUNC_ENABLE"].set_value("y" if prev.ramfunc_enabled else "n")
            else:
                _choose("CORE_CPU0")
            _choose("BACKEND_TRIG_POLY")
        elif platform == "cortex_m":
            _choose("PLATFORM_CORTEX_M")
            if prev is not None and prev.platform == "cortex_m":
                cm_sym = (
                    "CORTEX_M_M7F_DP"
                    if prev.cortex_m_core == "M7F_DP"
                    else ("CORTEX_M_M7F_SP" if prev.cortex_m_core == "M7F_SP" else "CORTEX_M_M4F")
                )
                _choose(cm_sym)
                kconf.syms["ENABLE_F64"].set_value("y" if prev.enable_f64 else "n")
                kconf.syms["SECT_RAMFUNC_ENABLE"].set_value("y" if prev.ramfunc_enabled else "n")
            else:
                _choose("CORTEX_M_M4F")
                kconf.syms["SECT_RAMFUNC_ENABLE"].set_value("y")
            _choose("BACKEND_TRIG_POLY")
        else:
            _choose("PLATFORM_HOST")
            if prev is not None and prev.platform == "host":
                kconf.syms["ENABLE_F64"].set_value("y" if prev.enable_f64 else "n")

        # Explicitly ensure zero algorithm/app/CLA modules are turned on
        for sym in kconf.unique_defined_syms:
            if sym.name.startswith(("MOD_", "APP_", "CLA_MOD_")):
                sym.set_value("n")

        cli.verify(kconf)
        cli.generate(kconf, self.work_dir)
        kconf.write_config(str(self.dotconfig), save_old=False)
        self.seed_path = None
        self.summary = self._summarize(kconf)
        return self.summary

    def apply_clean_example_config(self, platform: str, required_symbols: list[str] | tuple[str, ...]) -> ConfigSummary:
        """Clear all modules on `platform` and enable ONLY `required_symbols` (plus Kconfig selects)."""
        self.reset_to_clean_platform(platform, preserve_platform_opts=True)
        if not required_symbols:
            assert self.summary is not None
            return self.summary
        return self.apply_symbol_overrides({sym: "y" for sym in required_symbols})

    def reload_current(self) -> ConfigSummary:
        """Reload and validate the session's .config after external editing (e.g. guiconfig)."""
        if not self.dotconfig.is_file():
            raise FileNotFoundError("当前会话尚未加载任何配置")
        cli = load_dpc_kconfig_module()
        kconf = cli.new_config()
        kconf.load_config(str(self.dotconfig))
        cli.verify(kconf)
        cli.generate(kconf, self.work_dir)
        kconf.write_config(str(self.dotconfig), save_old=False)
        self.summary = self._summarize(kconf)
        return self.summary

    def apply_symbol_overrides(self, overrides: dict[str, str]) -> ConfigSummary:
        """Apply quick Kconfig symbol changes directly from Studio UI and regenerate manifests."""
        if not self.dotconfig.is_file():
            raise FileNotFoundError("当前会话尚未加载任何配置")
        cli = load_dpc_kconfig_module()
        kconf = cli.new_config()
        kconf.load_config(str(self.dotconfig))
        if any(k.startswith("CLA_MOD_") and v == "y" for k, v in overrides.items()):
            cla_gate = kconf.syms.get("ENABLE_CLA")
            if cla_gate is not None:
                cla_gate.set_value("y")
        for sym_name, val in overrides.items():
            sym = kconf.syms.get(sym_name)
            if sym is None:
                raise ValueError(f"未知 Kconfig 符号：{sym_name}")
            if sym.choice is not None and val == "y":
                for peer in sym.choice.syms:
                    if peer is not sym:
                        peer.unset_value()
            sym.set_value(val)
        cli.verify(kconf)
        cli.generate(kconf, self.work_dir)
        kconf.write_config(str(self.dotconfig), save_old=False)
        self.summary = self._summarize(kconf)
        return self.summary

    def read_autoconf_text(self) -> str:
        """Return generated dpc_autoconf.h contents for quick preview."""
        hdr = self.work_dir / "generated" / "L0" / "core" / "dpc_autoconf.h"
        if not hdr.is_file():
            return "/* 尚未生成 dpc_autoconf.h */"
        return hdr.read_text(encoding="utf-8")

    def save_defconfig(self, target_path: Path) -> Path:
        """Save current configuration as a minimal canonical defconfig file."""
        if not self.dotconfig.is_file():
            raise FileNotFoundError("当前会话尚未加载任何配置")
        cli = load_dpc_kconfig_module()
        kconf = cli.new_config()
        kconf.load_config(str(self.dotconfig))
        cli.verify(kconf)
        out = Path(target_path).resolve()
        cli.save_min_config(kconf, out)
        return out

    def launch_guiconfig(self) -> ConfigSummary:
        """Launch kconfiglib guiconfig in an isolated subprocess and reload after exit."""
        if not self.dotconfig.is_file():
            raise FileNotFoundError("请先选择一个起步模板或配置文件")
        cmd = kconfig_command("guiconfig", "-o", self.work_dir)
        env = os.environ.copy()
        env["PYTHONUTF8"] = "1"
        creationflags = 0
        if sys.platform == "win32":
            creationflags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
        proc = subprocess.run(
            cmd,
            cwd=str(ROOT),
            env=env,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            creationflags=creationflags,
        )
        if proc.returncode != 0:
            err = (proc.stderr or proc.stdout or "").strip()
            raise RuntimeError(f"图形化配置窗口退出异常（code={proc.returncode}）：\n{err}")
        return self.reload_current()

    def _summarize(self, kconf) -> ConfigSummary:
        cli = load_dpc_kconfig_module()
        values = cli.config_values(kconf)
        cpu_sources, cla_sources = cli.sources(values)
        digest = hashlib.sha256(
            json.dumps(values, sort_keys=True).encode("ascii")
        ).hexdigest()

        if values.get("PLATFORM_F2837XS"):
            platform = "f2837xs"
            zynq_core = ""
            cortex_m_core = ""
            platform_label = "TI TMS320F28377S (C28x)"
        elif values.get("PLATFORM_ZYNQ7000"):
            platform = "zynq7000"
            zynq_core = "CPU1" if values.get("CORE_CPU1") else "CPU0"
            cortex_m_core = ""
            platform_label = f"Xilinx Zynq-7000 (Cortex-A9 {zynq_core})"
        elif values.get("PLATFORM_CORTEX_M"):
            platform = "cortex_m"
            zynq_core = ""
            if values.get("CORTEX_M_M7F_DP"):
                cortex_m_core = "M7F_DP"
                platform_label = "ARM Cortex-M7F DP (STM32H7)"
            elif values.get("CORTEX_M_M7F_SP"):
                cortex_m_core = "M7F_SP"
                platform_label = "ARM Cortex-M7F SP (STM32F7)"
            else:
                cortex_m_core = "M4F"
                platform_label = "ARM Cortex-M4F (STM32G4 / F4)"
        else:
            platform = "host"
            zynq_core = ""
            cortex_m_core = ""
            platform_label = "PC 主机 (Host)"

        if values.get("BACKEND_TRIG_TMU"):
            trig_backend = "TMU"
            trig_backend_label = "TI C28x TMU0 硬件三角指令"
        elif values.get("BACKEND_TRIG_POLY"):
            trig_backend = "POLY"
            trig_backend_label = "内联多项式（高速免 libm）"
        else:
            trig_backend = "LIBM"
            trig_backend_label = "标准 C 数学库 (libm)"

        catalog = load_modules_catalog()
        enabled_modules: list[ModuleEntry] = []
        layer_counts = {"L1": 0, "L2": 0, "L3": 0, "CLA": 0}
        for sym, val in sorted(values.items()):
            if not val or not sym.startswith(("MOD_", "APP_", "CLA_MOD_")):
                continue
            meta = catalog.get(sym)
            if meta is not None:
                layer = "CLA" if sym.startswith("CLA_MOD_") else str(meta.get("layer", "L2"))
                entry = ModuleEntry(
                    symbol=sym,
                    layer=layer,
                    category=str(meta.get("category", "")),
                    dtype=str(meta.get("dtype", "f32")),
                    header=str(meta.get("header", "")),
                    brief=str(meta.get("brief", "")),
                )
            else:
                layer = "CLA" if sym.startswith("CLA_MOD_") else (
                    "L3" if sym.startswith("APP_") else "L2"
                )
                entry = ModuleEntry(
                    symbol=sym,
                    layer=layer,
                    category="",
                    dtype="f32",
                    header="",
                    brief="",
                )
            enabled_modules.append(entry)
            layer_counts[layer] = layer_counts.get(layer, 0) + 1

        warnings: list[str] = []
        if platform == "f2837xs" and values.get("ENABLE_F64"):
            warnings.append("F28377S 为 32 位单精度 FPU32，开启 f64 将回退软件双精度，建议仅在需要时开启。")
        if platform == "cortex_m" and cortex_m_core != "M7F_DP" and values.get("ENABLE_F64"):
            warnings.append("当前 Cortex-M 内核为单精度 FPU，开启 f64 将使用软件双精度模拟；STM32H7 请切换至 M7F DP。")
        if values.get("ENABLE_CLA") and not cla_sources:
            warnings.append("已开启 CLA1 支持，但尚未勾选具体 CLA 算法模块（CLA_MOD_PI / CLA_MOD_FOC_CURRENT）。")

        return ConfigSummary(
            platform=platform,
            platform_label=platform_label,
            zynq_core=zynq_core,
            cortex_m_core=cortex_m_core,
            trig_backend=trig_backend,
            trig_backend_label=trig_backend_label,
            enable_f64=bool(values.get("ENABLE_F64")),
            enable_cla=bool(values.get("ENABLE_CLA")),
            ramfunc_enabled=bool(values.get("SECT_RAMFUNC_ENABLE")),
            fastdata_enabled=bool(values.get("SECT_FASTDATA_ENABLE")),
            config_hash=digest,
            cpu_sources=cpu_sources,
            cla_sources=cla_sources,
            enabled_modules=enabled_modules,
            values=values,
            layer_counts=layer_counts,
            warnings=warnings,
        )
