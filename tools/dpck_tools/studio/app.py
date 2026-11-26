# SPDX-License-Identifier: Apache-2.0
"""Tkinter GUI application for DPCK Studio (zero external dependencies)."""

from __future__ import annotations

import ctypes
import os
from pathlib import Path
import queue
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, scrolledtext, ttk
from typing import Any

from dpck_tools.studio import STUDIO_VERSION
from dpck_tools.studio.catalog import (
    ExampleEntry,
    NO_STARTER_ID,
    NO_STARTER_LABEL,
    compute_dependency_overrides,
    list_examples_for_platform,
    missing_symbols,
)
from dpck_tools.studio.exporters import (
    ExportRequest,
    ExportResult,
    detect_arm_gcc,
    detect_cmake,
    detect_environment_report,
    detect_ti_cgt,
    detect_xsct,
    export_project,
)
from dpck_tools.studio.session import (
    ConfigSummary,
    PresetInfo,
    ROOT,
    StudioSession,
    default_preset_for_platform,
    discover_presets,
    load_preferences,
    save_preferences,
)
from dpck_tools.studio.templates import sanitize_project_name


EXPORT_FORMATS: list[tuple[str, str]] = [
    ("ccs", "TI CCS 12.x 自包含工程 (.projectspec) — 导入即编"),
    ("vitis_ws", "Xilinx Vitis 完整工作空间（调用 xsct + .xsa，直接打开即用）"),
    ("vitis_portable", "Xilinx Vitis 便携源码包（无 .xsa / 双击脚本生成）"),
    ("stm32_cmake", "ARM Cortex-M / STM32 工程包（CubeIDE / CMake / Keil / IAR 通用）"),
    ("host_cmake", "PC 主机独立 CMake 工程（VS Code / CLion / VS 直接打开）"),
    ("generic", "通用纯裁剪源码包（include + src + 清单，适合集成已有工程）"),
]

EXPORT_LABEL_BY_KIND = dict(EXPORT_FORMATS)
EXPORT_KIND_BY_LABEL = {label: kind for kind, label in EXPORT_FORMATS}

DEFAULT_PROJECT_NAMES = {
    "f2837xs": "dpck_f28377s_app",
    "zynq7000": "dpck_zynq7000_app",
    "cortex_m": "dpck_stm32_app",
    "host": "dpck_host_app",
}

DEFAULT_EXPORT_FOR_PLATFORM = {
    "f2837xs": "ccs",
    "zynq7000": "vitis_ws",
    "cortex_m": "stm32_cmake",
    "host": "host_cmake",
}

CORTEX_M_CORE_OPTIONS: list[tuple[str, str]] = [
    ("CORTEX_M_M4F", "Cortex-M4F (STM32G4 / F4)"),
    ("CORTEX_M_M7F_DP", "Cortex-M7F 双精度 (STM32H7)"),
    ("CORTEX_M_M7F_SP", "Cortex-M7F 单精度 (STM32F7)"),
]
CORTEX_M_LABEL_BY_SYM = dict(CORTEX_M_CORE_OPTIONS)
CORTEX_M_SYM_BY_LABEL = {lbl: sym for sym, lbl in CORTEX_M_CORE_OPTIONS}


def _enable_hidpi() -> None:
    if sys.platform != "win32":
        return
    try:
        ctypes.windll.shcore.SetProcessDpiAwareness(1)
    except Exception:
        try:
            ctypes.windll.user32.SetProcessDPIAware()
        except Exception:
            pass


def _open_in_file_manager(path: Path) -> None:
    target = str(path.resolve())
    if sys.platform == "win32":
        os.startfile(target)  # type: ignore[attr-defined]
    elif sys.platform == "darwin":
        subprocess.Popen(["open", target])
    else:
        subprocess.Popen(["xdg-open", target])


class DPCKStudioApp:
    """Main window controller for DPCK Studio."""

    BG_MAIN = "#F3F5F9"
    BG_CARD = "#FFFFFF"
    BORDER = "#D6DEE8"
    TEXT_PRIMARY = "#1B2430"
    TEXT_MUTED = "#5A677A"
    ACCENT = "#1A66CC"
    ACCENT_HOVER = "#1451A3"
    ACCENT_SOFT = "#EAF2FD"
    SUCCESS = "#1B873F"
    WARN = "#B26B00"
    DANGER = "#C62828"

    def __init__(self, root: tk.Tk) -> None:
        self.root = root
        self.session = StudioSession()
        self.prefs = load_preferences()
        self.events: queue.Queue[tuple[str, Any]] = queue.Queue()
        self.busy = False
        self.current_presets: list[PresetInfo] = []
        self._custom_project_name = False
        self._log_visible = False

        self.font_family = "Microsoft YaHei UI" if sys.platform == "win32" else "TkDefaultFont"

        self._setup_window()
        self._setup_styles()
        self._init_vars()
        self._build_ui()

        # Load initial platform & preset.
        initial_platform = self.prefs.get("last_platform", "f2837xs")
        if initial_platform not in ("f2837xs", "zynq7000", "cortex_m", "host"):
            initial_platform = "f2837xs"
        self._select_platform(initial_platform, load_default=True)

        self.root.protocol("WM_DELETE_WINDOW", self._on_close)
        self.root.after(80, self._poll_events)

    def _setup_window(self) -> None:
        self.root.title(f"DPCK Studio v{STUDIO_VERSION} — 可视化配置与工程导出")
        self.root.configure(bg=self.BG_MAIN)
        self.root.minsize(920, 820)
        screen_w = self.root.winfo_screenwidth()
        screen_h = self.root.winfo_screenheight()
        win_w = min(1020, max(940, int(screen_w * 0.65)))
        win_h = min(960, max(880, int(screen_h * 0.88)))
        win_h = min(win_h, max(760, screen_h - 50))
        pos_x = max(20, (screen_w - win_w) // 2)
        pos_y = max(10, (screen_h - win_h) // 2)
        self.root.geometry(f"{win_w}x{win_h}+{pos_x}+{pos_y}")

    def _setup_styles(self) -> None:
        style = ttk.Style(self.root)
        for theme in ("vista", "xpnative", "clam", "default"):
            if theme in style.theme_names():
                style.theme_use(theme)
                break

        style.configure(".", font=(self.font_family, 9))
        style.configure("TCombobox", padding=4)
        style.configure("TEntry", padding=4)
        style.configure("TCheckbutton", background=self.BG_CARD, font=(self.font_family, 9))
        style.configure("TRadiobutton", background=self.BG_CARD, font=(self.font_family, 9))
        style.configure("Treeview", font=(self.font_family, 9), rowheight=24)
        style.configure("Treeview.Heading", font=(self.font_family, 9, "bold"))

    def _init_vars(self) -> None:
        default_out = self.prefs.get("export_parent_dir") or str(ROOT / "build" / "studio_exports")
        detected_xsct = self.prefs.get("xsct_path") or (str(detect_xsct()) if detect_xsct() else "")
        detected_cgt = self.prefs.get("ti_cgt_root") or (str(detect_ti_cgt()) if detect_ti_cgt() else "")
        detected_arm_gcc = self.prefs.get("arm_gcc_path") or (str(detect_arm_gcc()) if detect_arm_gcc() else "")

        self.var_platform = tk.StringVar(value="f2837xs")
        self.var_preset = tk.StringVar()
        self.var_preset_desc = tk.StringVar(value="")

        # Quick config toggles (synced live with session.summary)
        self._syncing_quick = False
        self.var_quick_f64 = tk.BooleanVar(value=False)
        self.var_quick_ramfunc = tk.BooleanVar(value=False)
        self.var_quick_cla = tk.BooleanVar(value=False)
        self.var_quick_zynq_core = tk.StringVar(value="CPU0")
        self.var_quick_cm_core = tk.StringVar(value=CORTEX_M_LABEL_BY_SYM["CORTEX_M_M4F"])

        self.var_export_format = tk.StringVar()
        self.var_project_name = tk.StringVar(value=DEFAULT_PROJECT_NAMES["f2837xs"])
        self.var_project_name_hint = tk.StringVar(value="✓ 名称有效")
        self.var_export_parent = tk.StringVar(value=default_out)
        self.var_final_path_preview = tk.StringVar(value="")
        self.var_include_starter = tk.BooleanVar(value=True)
        self.var_example_label = tk.StringVar(value="")
        self.var_example_desc = tk.StringVar(value="")
        self.var_example_deps = tk.StringVar(value="")
        self.current_examples: list[ExampleEntry] = []
        self.var_overwrite = tk.BooleanVar(value=False)

        # CCS options
        self.var_ccs_verify = tk.BooleanVar(value=False)
        self.var_ti_cgt = tk.StringVar(value=detected_cgt)

        # Vitis options
        self.var_xsa_path = tk.StringVar(value=self.prefs.get("xsa_path", ""))
        self.var_xsct_path = tk.StringVar(value=detected_xsct)
        self.var_vitis_auto_build = tk.BooleanVar(value=True)

        # STM32 / Cortex-M options
        self.var_stm32_verify = tk.BooleanVar(value=False)
        self.var_arm_gcc = tk.StringVar(value=detected_arm_gcc)

        # Host options
        self.var_host_verify = tk.BooleanVar(value=False)

        # Recent export path
        self.last_export_dir: Path | None = (
            Path(self.prefs["last_export_dir"])
            if self.prefs.get("last_export_dir")
            else None
        )

        # Status
        self.var_status = tk.StringVar(value="就绪：可直接使用推荐模板导出，或点击「打开图形化配置窗口」自定义模块。")

        self.var_export_format.trace_add("write", lambda *_: self._update_final_path_preview())
        self.var_project_name.trace_add("write", lambda *_: self._on_project_name_changed())
        self.var_export_parent.trace_add("write", lambda *_: self._update_final_path_preview())

    def _make_card(self, parent: tk.Widget, step_num: str, title: str, subtitle: str) -> tk.Frame:
        outer = tk.Frame(parent, bg=self.BORDER, padx=1, pady=1)
        outer.pack(fill="x", pady=(0, 10))
        card = tk.Frame(outer, bg=self.BG_CARD, padx=14, pady=12)
        card.pack(fill="both", expand=True)

        hdr = tk.Frame(card, bg=self.BG_CARD)
        hdr.pack(fill="x", pady=(0, 8))

        badge = tk.Label(
            hdr,
            text=step_num,
            bg=self.ACCENT,
            fg="#FFFFFF",
            font=(self.font_family, 9, "bold"),
            width=3,
            pady=1,
        )
        badge.pack(side="left", padx=(0, 8))

        tk.Label(
            hdr,
            text=title,
            bg=self.BG_CARD,
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 10, "bold"),
        ).pack(side="left")

        tk.Label(
            hdr,
            text=subtitle,
            bg=self.BG_CARD,
            fg=self.TEXT_MUTED,
            font=(self.font_family, 8),
        ).pack(side="left", padx=(10, 0))

        return card

    def _make_primary_button(
        self, parent: tk.Widget, text: str, command, *, font_size: int = 10, pady: int = 8
    ) -> tk.Button:
        btn = tk.Button(
            parent,
            text=text,
            command=command,
            bg=self.ACCENT,
            fg="#FFFFFF",
            activebackground=self.ACCENT_HOVER,
            activeforeground="#FFFFFF",
            disabledforeground="#DCE6F5",
            relief="flat",
            bd=0,
            cursor="hand2",
            font=(self.font_family, font_size, "bold"),
            padx=14,
            pady=pady,
        )
        return btn

    def _make_secondary_button(self, parent: tk.Widget, text: str, command) -> tk.Button:
        btn = tk.Button(
            parent,
            text=text,
            command=command,
            bg="#EEF2F7",
            fg=self.TEXT_PRIMARY,
            activebackground="#DFE7F2",
            activeforeground=self.TEXT_PRIMARY,
            relief="flat",
            bd=0,
            cursor="hand2",
            font=(self.font_family, 9),
            padx=10,
            pady=5,
        )
        return btn

    def _build_ui(self) -> None:
        # Header banner
        banner = tk.Frame(self.root, bg="#16325C", padx=18, pady=11)
        banner.pack(fill="x")
        tk.Label(
            banner,
            text=f"DPCK Studio  v{STUDIO_VERSION}",
            bg="#16325C",
            fg="#FFFFFF",
            font=(self.font_family, 14, "bold"),
        ).pack(side="left")
        tk.Label(
            banner,
            text="可视化 Kconfig 裁剪  ·  一键导出 CCS / Vitis / STM32 / CMake",
            bg="#16325C",
            fg="#C8DCF8",
            font=(self.font_family, 9),
        ).pack(side="left", padx=(14, 0), pady=(3, 0))

        banner_tools = tk.Frame(banner, bg="#16325C")
        banner_tools.pack(side="right")
        for txt, cmd in (
            ("🔧 工具链检测", self._on_show_toolchain_dialog),
            ("👁 预览 autoconf.h", self._on_show_autoconf_dialog),
            ("📂 上次导出", self._on_open_last_export),
        ):
            tk.Button(
                banner_tools,
                text=txt,
                command=cmd,
                bg="#23477B",
                fg="#EEF5FF",
                activebackground="#2E5B9A",
                activeforeground="#FFFFFF",
                relief="flat",
                bd=0,
                cursor="hand2",
                font=(self.font_family, 8),
                padx=9,
                pady=4,
            ).pack(side="left", padx=(6, 0))

        # Scrollable-friendly main body
        body = tk.Frame(self.root, bg=self.BG_MAIN, padx=16, pady=10)
        body.pack(fill="both", expand=True)

        # ---- Step 1: Platform & Preset ----
        c1 = self._make_card(body, "1", "选择目标平台与起步模板", "先选芯片，自动匹配官方推荐配置")

        plat_row = tk.Frame(c1, bg=self.BG_CARD)
        plat_row.pack(fill="x", pady=(0, 10))
        self.platform_buttons: dict[str, tk.Button] = {}
        plat_specs = [
            ("f2837xs", "TI F28377S (CCS)\nC28x + FPU32 + TMU0 + CLA1"),
            ("zynq7000", "Xilinx Zynq-7000 (Vitis)\nCortex-A9 裸机 CPU0 / CPU1"),
            ("cortex_m", "STM32 / Cortex-M (CubeIDE)\nG4 / F4 (M4F) · H7 (M7F)"),
            ("host", "PC 主机仿真 (CMake)\nWindows / Linux C99 仿真"),
        ]
        for idx, (pid, label) in enumerate(plat_specs):
            btn = tk.Button(
                plat_row,
                text=label,
                command=lambda p=pid: self._on_platform_click(p),
                relief="solid",
                bd=1,
                cursor="hand2",
                font=(self.font_family, 9, "bold"),
                pady=7,
                padx=8,
            )
            btn.pack(side="left", fill="x", expand=True, padx=(0 if idx == 0 else 8, 0))
            self.platform_buttons[pid] = btn

        preset_row = tk.Frame(c1, bg=self.BG_CARD)
        preset_row.pack(fill="x")
        tk.Label(preset_row, text="起步模板：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY).pack(side="left")
        self.combo_preset = ttk.Combobox(preset_row, textvariable=self.var_preset, state="readonly")
        self.combo_preset.pack(side="left", fill="x", expand=True, padx=(4, 8))
        self.combo_preset.bind("<<ComboboxSelected>>", self._on_preset_selected)

        self.btn_import_cfg = self._make_secondary_button(preset_row, "导入已有 .config...", self._on_import_config)
        self.btn_import_cfg.pack(side="right")

        tk.Label(
            c1,
            textvariable=self.var_preset_desc,
            bg=self.BG_CARD,
            fg=self.TEXT_MUTED,
            font=(self.font_family, 8),
            anchor="w",
            justify="left",
        ).pack(fill="x", pady=(6, 0))

        # ---- Step 2: Visual Kconfig ----
        c2 = self._make_card(body, "2", "可视化裁剪配置", "点按钮弹出官方 guiconfig，勾选保存后本界面自动刷新")

        c2_grid = tk.Frame(c2, bg=self.BG_CARD)
        c2_grid.pack(fill="x")

        left_col = tk.Frame(c2_grid, bg=self.BG_CARD)
        left_col.pack(side="left", fill="y", padx=(0, 14))

        self.btn_guiconfig = self._make_primary_button(
            left_col,
            "⚙  打开图形化配置窗口 (guiconfig)",
            self._on_launch_guiconfig,
            font_size=10,
            pady=10,
        )
        self.btn_guiconfig.pack(fill="x")

        sub_btns = tk.Frame(left_col, bg=self.BG_CARD)
        sub_btns.pack(fill="x", pady=(8, 0))
        self.btn_save_def = self._make_secondary_button(sub_btns, "另存为 defconfig...", self._on_save_defconfig)
        self.btn_save_def.pack(side="left", fill="x", expand=True, padx=(0, 6))
        self.btn_reset_tpl = self._make_secondary_button(sub_btns, "重置当前模板", self._on_reset_preset)
        self.btn_reset_tpl.pack(side="left", fill="x", expand=True)

        right_col = tk.Frame(c2_grid, bg="#F8FAFD", highlightbackground="#E1E8F2", highlightthickness=1, padx=10, pady=8)
        right_col.pack(side="left", fill="both", expand=True)

        self.lbl_sum_platform = tk.Label(
            right_col, text="平台：-", bg="#F8FAFD", fg=self.TEXT_PRIMARY, font=(self.font_family, 9, "bold"), anchor="w"
        )
        self.lbl_sum_platform.pack(fill="x")

        self.lbl_sum_details = tk.Label(
            right_col, text="后端：-  |  精度：-  |  CLA：-", bg="#F8FAFD", fg=self.TEXT_MUTED, font=(self.font_family, 8), anchor="w"
        )
        self.lbl_sum_details.pack(fill="x", pady=(3, 0))

        mod_row = tk.Frame(right_col, bg="#F8FAFD")
        mod_row.pack(fill="x", pady=(4, 0))
        self.lbl_sum_mods = tk.Label(
            mod_row, text="已选模块：-", bg="#F8FAFD", fg=self.ACCENT, font=(self.font_family, 9, "bold"), anchor="w"
        )
        self.lbl_sum_mods.pack(side="left")

        self.btn_view_mods = tk.Button(
            mod_row,
            text="查看已选模块清单 >",
            command=self._on_show_modules_dialog,
            bg="#F8FAFD",
            fg=self.ACCENT,
            activebackground="#EAF2FD",
            relief="flat",
            bd=0,
            cursor="hand2",
            font=(self.font_family, 8, "underline"),
        )
        self.btn_view_mods.pack(side="right")

        self.lbl_sum_warn = tk.Label(
            right_col, text="", bg="#F8FAFD", fg=self.WARN, font=(self.font_family, 8), anchor="w", wraplength=540, justify="left"
        )
        self.lbl_sum_warn.pack(fill="x", pady=(2, 0))

        # Quick-toggle strip inside Step 2 for instant common tweaks without opening guiconfig
        self.quick_bar = tk.Frame(c2, bg="#F3F7FC", highlightbackground="#E1E8F2", highlightthickness=1, padx=10, pady=6)
        self.quick_bar.pack(fill="x", pady=(8, 0))

        # ---- Step 3: Turnkey Export ----
        c3 = self._make_card(body, "3", "一键导出可直接使用的工程", "自动生成头文件、裁剪源码与 IDE 工程配置")

        form = tk.Frame(c3, bg=self.BG_CARD)
        form.pack(fill="x")
        form.columnconfigure(1, weight=1)

        # Row 0: Export format
        tk.Label(form, text="导出格式：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY).grid(row=0, column=0, sticky="w", pady=4)
        self.combo_format = ttk.Combobox(
            form,
            textvariable=self.var_export_format,
            values=[label for _, label in EXPORT_FORMATS],
            state="readonly",
        )
        self.combo_format.grid(row=0, column=1, columnspan=2, sticky="ew", pady=4, padx=(6, 0))
        self.combo_format.bind("<<ComboboxSelected>>", lambda *_: self._refresh_dynamic_options())

        # Row 1: Project name
        tk.Label(form, text="工程名称：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY).grid(row=1, column=0, sticky="w", pady=4)
        name_wrap = tk.Frame(form, bg=self.BG_CARD)
        name_wrap.grid(row=1, column=1, columnspan=2, sticky="ew", pady=4, padx=(6, 0))
        self.entry_project_name = ttk.Entry(name_wrap, textvariable=self.var_project_name, width=30)
        self.entry_project_name.pack(side="left", fill="x", expand=True)
        self.entry_project_name.bind("<KeyRelease>", self._on_project_name_typed)
        self.lbl_project_name_hint = tk.Label(
            name_wrap,
            textvariable=self.var_project_name_hint,
            bg=self.BG_CARD,
            fg=self.SUCCESS,
            font=(self.font_family, 8),
        )
        self.lbl_project_name_hint.pack(side="left", padx=(8, 0))

        # Row 2: Parent output folder
        tk.Label(form, text="保存位置：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY).grid(row=2, column=0, sticky="w", pady=4)
        self.entry_export_parent = ttk.Entry(form, textvariable=self.var_export_parent)
        self.entry_export_parent.grid(row=2, column=1, sticky="ew", pady=4, padx=(6, 6))
        self.btn_browse_out = self._make_secondary_button(form, "浏览...", self._on_browse_export_dir)
        self.btn_browse_out.grid(row=2, column=2, sticky="e", pady=4)

        # Row 3: Final path preview
        tk.Label(
            form,
            textvariable=self.var_final_path_preview,
            bg=self.BG_CARD,
            fg=self.TEXT_MUTED,
            font=(self.font_family, 8),
            anchor="w",
        ).grid(row=3, column=1, columnspan=2, sticky="ew", padx=(6, 0), pady=(0, 4))

        # Row 4: Framework Example Selector (from examples/catalog.json)
        tk.Label(form, text="工程示例：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY).grid(row=4, column=0, sticky="w", pady=4)
        self.combo_example = ttk.Combobox(
            form,
            textvariable=self.var_example_label,
            values=[],
            state="readonly",
        )
        self.combo_example.grid(row=4, column=1, columnspan=2, sticky="ew", pady=4, padx=(6, 0))
        self.combo_example.bind("<<ComboboxSelected>>", self._on_example_selected)

        # Row 5: Selected example description
        self.lbl_example_desc = tk.Label(
            form,
            textvariable=self.var_example_desc,
            bg=self.BG_CARD,
            fg=self.TEXT_MUTED,
            font=(self.font_family, 8),
            anchor="w",
            wraplength=700,
            justify="left",
        )
        self.lbl_example_desc.grid(row=5, column=1, columnspan=2, sticky="ew", padx=(6, 0), pady=(0, 2))

        # Row 6: Dependency status + one-click auto-fill + overwrite checkbox
        dep_row = tk.Frame(c3, bg=self.BG_CARD)
        dep_row.pack(fill="x", pady=(2, 4))
        self.lbl_example_deps = tk.Label(
            dep_row,
            textvariable=self.var_example_deps,
            bg=self.BG_CARD,
            fg=self.SUCCESS,
            font=(self.font_family, 8),
            anchor="w",
        )
        self.lbl_example_deps.pack(side="left", fill="x", expand=True)
        self.btn_autofill_deps = self._make_secondary_button(
            dep_row,
            "一键补齐依赖",
            self._on_autofill_example_deps,
        )
        self.btn_autofill_deps.pack(side="left", padx=(6, 12))
        self.chk_overwrite = ttk.Checkbutton(
            dep_row,
            text="目标目录已存在时直接覆盖",
            variable=self.var_overwrite,
        )
        self.chk_overwrite.pack(side="right")

        # Dynamic target-specific options panel
        self.dynamic_frame = tk.Frame(c3, bg="#F8FAFD", highlightbackground="#E1E8F2", highlightthickness=1, padx=10, pady=8)
        self.dynamic_frame.pack(fill="x", pady=(4, 10))

        # Export primary button
        self.btn_export = self._make_primary_button(
            c3,
            "🚀  一键导出工程",
            self._on_export_click,
            font_size=11,
            pady=10,
        )
        self.btn_export.pack(fill="x")

        # Progress & collapsible log area
        foot = tk.Frame(body, bg=self.BG_MAIN)
        foot.pack(fill="x", pady=(2, 0))

        bar_row = tk.Frame(foot, bg=self.BG_MAIN)
        bar_row.pack(fill="x")
        self.progress = ttk.Progressbar(bar_row, mode="indeterminate", length=140)
        self.progress.pack(side="left", padx=(0, 10))
        self.lbl_status = tk.Label(
            bar_row,
            textvariable=self.var_status,
            bg=self.BG_MAIN,
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 8),
            anchor="w",
        )
        self.lbl_status.pack(side="left", fill="x", expand=True)

        self.btn_toggle_log = tk.Button(
            bar_row,
            text="▸ 展开详细日志",
            command=self._toggle_log_panel,
            bg=self.BG_MAIN,
            fg=self.ACCENT,
            relief="flat",
            bd=0,
            cursor="hand2",
            font=(self.font_family, 8),
        )
        self.btn_toggle_log.pack(side="right")

        self.log_container = tk.Frame(body, bg=self.BG_MAIN, pady=6)
        self.log_text = scrolledtext.ScrolledText(
            self.log_container,
            height=9,
            font=("Consolas", 9),
            bg="#141922",
            fg="#E4ECF7",
            insertbackground="#FFFFFF",
            relief="flat",
            state="disabled",
        )
        self.log_text.pack(fill="both", expand=True)

        self._update_final_path_preview()

    # ---------------- UI State & Dynamic Options ----------------

    def _style_platform_buttons(self, active_platform: str) -> None:
        for pid, btn in self.platform_buttons.items():
            if pid == active_platform:
                btn.configure(
                    bg=self.ACCENT_SOFT,
                    fg=self.ACCENT,
                    highlightbackground=self.ACCENT,
                    bd=2,
                )
            else:
                btn.configure(
                    bg="#F8FAFC",
                    fg=self.TEXT_PRIMARY,
                    highlightbackground=self.BORDER,
                    bd=1,
                )

    def _select_platform(self, platform: str, *, load_default: bool) -> None:
        self.var_platform.set(platform)
        self._style_platform_buttons(platform)

        self.current_presets = discover_presets(platform)
        labels = [p.display_label for p in self.current_presets]
        self.combo_preset.configure(values=labels)

        if load_default and self.current_presets:
            default_preset = default_preset_for_platform(platform)
            self.var_preset.set(default_preset.display_label)
            self.var_preset_desc.set(default_preset.description)
            self._load_config_into_session(default_preset.path)

        if not self._custom_project_name:
            self.var_project_name.set(DEFAULT_PROJECT_NAMES.get(platform, "dpck_app"))

        default_fmt = DEFAULT_EXPORT_FOR_PLATFORM.get(platform, "generic")
        self.var_export_format.set(EXPORT_LABEL_BY_KIND[default_fmt])
        self._refresh_dynamic_options()

    def _load_config_into_session(self, path: Path) -> None:
        try:
            summary = self.session.load_config_file(path)
        except Exception as exc:
            messagebox.showerror("加载配置失败", f"无法加载配置文件：\n{path}\n\n原因：{exc}")
            return
        self._apply_summary(summary)
        self._append_log(f"已加载配置：{path.name} -> {summary.platform_label} (SHA256={summary.config_hash[:12]})")

    def _apply_summary(self, summary: ConfigSummary) -> None:
        # Sync platform button & recommended export format if user changed platform inside guiconfig!
        if summary.platform != self.var_platform.get():
            self.var_platform.set(summary.platform)
            self._style_platform_buttons(summary.platform)
            self.current_presets = discover_presets(summary.platform)
            self.combo_preset.configure(values=[p.display_label for p in self.current_presets])
            if not self._custom_project_name:
                self.var_project_name.set(DEFAULT_PROJECT_NAMES.get(summary.platform, "dpck_app"))
            default_fmt = DEFAULT_EXPORT_FOR_PLATFORM.get(summary.platform, "generic")
            self.var_export_format.set(EXPORT_LABEL_BY_KIND[default_fmt])
            self._refresh_dynamic_options()

        self.lbl_sum_platform.configure(text=f"当前平台：{summary.platform_label}")
        prec = "f32 + f64 双精度" if summary.enable_f64 else "f32 单精度"
        if summary.platform == "f2837xs":
            accel = f"CLA1：{'已开启 (' + str(len(summary.cla_sources)) + ' 个任务核)' if summary.enable_cla else '未开启'}"
        else:
            ram_sec = summary.values.get("SECT_RAMFUNC_NAME") or ".RamFunc"
            accel = f"快速代码段：{'已开启 (' + str(ram_sec) + ')' if summary.ramfunc_enabled else '关闭'}"
        self.lbl_sum_details.configure(
            text=f"三角后端：{summary.trig_backend_label}  |  精度：{prec}  |  {accel}"
        )
        c = summary.layer_counts
        self.lbl_sum_mods.configure(
            text=(
                f"已选模块：L1({c.get('L1', 0)})  ·  L2({c.get('L2', 0)})  ·  "
                f"L3({c.get('L3', 0)})  ·  CLA({c.get('CLA', 0)})   [哈希 {summary.config_hash[:8]}]"
            )
        )
        if summary.warnings:
            self.lbl_sum_warn.configure(text="提示：" + "；".join(summary.warnings), fg=self.WARN)
        else:
            self.lbl_sum_warn.configure(
                text=f"共 {len(summary.cpu_sources)} 个 CPU 源文件 + {len(summary.cla_sources)} 个 CLA 源文件，配置校验通过 ✓",
                fg=self.SUCCESS,
            )
        self._rebuild_quick_bar(summary)
        self._refresh_example_picker()

    def _rebuild_quick_bar(self, summary: ConfigSummary) -> None:
        self._syncing_quick = True
        try:
            for child in self.quick_bar.winfo_children():
                child.destroy()

            tk.Label(
                self.quick_bar,
                text="快捷开关：",
                bg="#F3F7FC",
                fg=self.TEXT_PRIMARY,
                font=(self.font_family, 8, "bold"),
            ).pack(side="left", padx=(0, 8))

            self.var_quick_f64.set(summary.enable_f64)
            tk.Checkbutton(
                self.quick_bar,
                text="双精度 f64",
                variable=self.var_quick_f64,
                command=self._on_quick_toggle_f64,
                bg="#F3F7FC",
                activebackground="#F3F7FC",
                font=(self.font_family, 8),
            ).pack(side="left", padx=(0, 10))

            if summary.platform != "host":
                self.var_quick_ramfunc.set(summary.ramfunc_enabled)
                ram_sec = summary.values.get("SECT_RAMFUNC_NAME") or (
                    ".TI.ramfunc" if summary.platform == "f2837xs" else (
                        ".RamFunc" if summary.platform == "cortex_m" else ".dpc_fast_text"
                    )
                )
                tk.Checkbutton(
                    self.quick_bar,
                    text=f"快速代码段 ({ram_sec})",
                    variable=self.var_quick_ramfunc,
                    command=self._on_quick_toggle_ramfunc,
                    bg="#F3F7FC",
                    activebackground="#F3F7FC",
                    font=(self.font_family, 8),
                ).pack(side="left", padx=(0, 10))

            if summary.platform == "cortex_m":
                tk.Label(
                    self.quick_bar,
                    text="MCU 内核：",
                    bg="#F3F7FC",
                    fg=self.TEXT_MUTED,
                    font=(self.font_family, 8),
                ).pack(side="left", padx=(6, 4))
                sym_key = (
                    "CORTEX_M_M7F_DP"
                    if summary.cortex_m_core == "M7F_DP"
                    else ("CORTEX_M_M7F_SP" if summary.cortex_m_core == "M7F_SP" else "CORTEX_M_M4F")
                )
                self.var_quick_cm_core.set(CORTEX_M_LABEL_BY_SYM[sym_key])
                cm_combo = ttk.Combobox(
                    self.quick_bar,
                    textvariable=self.var_quick_cm_core,
                    values=[lbl for _, lbl in CORTEX_M_CORE_OPTIONS],
                    state="readonly",
                    width=26,
                )
                cm_combo.pack(side="left")
                cm_combo.bind("<<ComboboxSelected>>", self._on_quick_cm_core)
            elif summary.platform == "zynq7000":
                tk.Label(
                    self.quick_bar,
                    text="Zynq 运行核：",
                    bg="#F3F7FC",
                    fg=self.TEXT_MUTED,
                    font=(self.font_family, 8),
                ).pack(side="left", padx=(6, 4))
                self.var_quick_zynq_core.set(summary.zynq_core or "CPU0")
                for core_name in ("CPU0", "CPU1"):
                    tk.Radiobutton(
                        self.quick_bar,
                        text=core_name,
                        value=core_name,
                        variable=self.var_quick_zynq_core,
                        command=self._on_quick_zynq_core,
                        bg="#F3F7FC",
                        activebackground="#F3F7FC",
                        font=(self.font_family, 8),
                    ).pack(side="left", padx=(0, 6))
            elif summary.platform == "f2837xs":
                self.var_quick_cla.set(summary.enable_cla)
                tk.Checkbutton(
                    self.quick_bar,
                    text="启用 CLA1 协处理器",
                    variable=self.var_quick_cla,
                    command=self._on_quick_toggle_cla,
                    bg="#F3F7FC",
                    activebackground="#F3F7FC",
                    font=(self.font_family, 8),
                ).pack(side="left", padx=(6, 0))
        finally:
            self._syncing_quick = False

    def _apply_quick_override(self, overrides: dict[str, str], msg: str) -> None:
        if self._syncing_quick or self.busy:
            return
        try:
            summary = self.session.apply_symbol_overrides(overrides)
        except Exception as exc:
            messagebox.showerror("快捷切换失败", str(exc))
            if self.session.summary is not None:
                self._rebuild_quick_bar(self.session.summary)
            return
        self._apply_summary(summary)
        self._refresh_dynamic_options()
        self.var_status.set(msg)
        self._append_log(f"快捷配置已更新：{overrides} -> SHA256={summary.config_hash[:12]}")

    def _on_quick_toggle_f64(self) -> None:
        val = "y" if self.var_quick_f64.get() else "n"
        self._apply_quick_override({"ENABLE_F64": val}, f"已{'开启' if val == 'y' else '关闭'}双精度 f64 支持。")

    def _on_quick_toggle_ramfunc(self) -> None:
        val = "y" if self.var_quick_ramfunc.get() else "n"
        self._apply_quick_override({"SECT_RAMFUNC_ENABLE": val}, f"已{'开启' if val == 'y' else '关闭'}快速代码段 DPC_RAMFUNC。")

    def _on_quick_toggle_cla(self) -> None:
        val = "y" if self.var_quick_cla.get() else "n"
        overrides = {"ENABLE_CLA": val}
        if val == "n":
            overrides["CLA_MOD_PI"] = "n"
            overrides["CLA_MOD_FOC_CURRENT"] = "n"
        self._apply_quick_override(overrides, f"已{'开启' if val == 'y' else '关闭'} F28377S CLA1 协处理器。")

    def _on_quick_zynq_core(self) -> None:
        core = self.var_quick_zynq_core.get()
        sym = "CORE_CPU1" if core == "CPU1" else "CORE_CPU0"
        self._apply_quick_override({sym: "y"}, f"已切换 Zynq-7000 目标核为 {core}。")

    def _on_quick_cm_core(self, _event=None) -> None:
        sym = CORTEX_M_SYM_BY_LABEL.get(self.var_quick_cm_core.get(), "CORTEX_M_M4F")
        overrides = {sym: "y", "ENABLE_F64": "y" if sym == "CORTEX_M_M7F_DP" else "n"}
        self._apply_quick_override(overrides, f"已切换 Cortex-M 内核为 {self.var_quick_cm_core.get()}。")

    def _current_export_kind(self) -> str:
        return EXPORT_KIND_BY_LABEL.get(self.var_export_format.get(), "generic")

    def _selected_example(self) -> ExampleEntry | None:
        label = self.var_example_label.get()
        if label == NO_STARTER_LABEL:
            return None
        for entry in self.current_examples:
            if entry.display_label == label:
                return entry
        return self.current_examples[0] if self.current_examples else None

    def _refresh_example_picker(self) -> None:
        summary = self.session.summary
        platform = summary.platform if summary is not None else self.var_platform.get()
        prev = self._selected_example()
        prev_id = NO_STARTER_ID if self.var_example_label.get() == NO_STARTER_LABEL else (prev.id if prev else "minimal")

        self.current_examples = list_examples_for_platform(platform)
        labels = [e.display_label for e in self.current_examples] + [NO_STARTER_LABEL]
        self.combo_example.configure(values=labels)

        if prev_id == NO_STARTER_ID:
            self.var_example_label.set(NO_STARTER_LABEL)
        else:
            matched = next((e.display_label for e in self.current_examples if e.id == prev_id), None)
            self.var_example_label.set(matched or (labels[0] if labels else NO_STARTER_LABEL))
        self._update_example_status()

    def _update_example_status(self) -> None:
        kind = self._current_export_kind()
        if kind == "generic":
            self.var_include_starter.set(False)
            self.var_example_desc.set("通用源码包仅导出裁剪后的 include/、src/ 与编译清单，不生成示例主程序。")
            self.var_example_deps.set("")
            self.btn_autofill_deps.configure(state="disabled")
            return

        example = self._selected_example()
        if example is None:
            self.var_include_starter.set(False)
            self.var_example_desc.set("仅导出裁剪算法库与 IDE 工程配置，不生成示例 main.c。")
            self.var_example_deps.set("✓ 纯库模式（无额外示例依赖）")
            self.lbl_example_deps.configure(fg=self.TEXT_MUTED)
            self.btn_autofill_deps.configure(state="disabled")
            return

        self.var_include_starter.set(True)
        self.var_example_desc.set(example.description)
        summary = self.session.summary
        if summary is None:
            self.var_example_deps.set("")
            self.btn_autofill_deps.configure(state="disabled")
            return
        missing = missing_symbols(example, summary)
        if not missing:
            self.var_example_deps.set(f"✓ 当前 Kconfig 配置已满足示例「{example.id}」所需全部模块")
            self.lbl_example_deps.configure(fg=self.SUCCESS)
            self.btn_autofill_deps.configure(state="disabled")
        else:
            shown = ", ".join(missing[:4]) + (f" 等 {len(missing)} 项" if len(missing) > 4 else "")
            self.var_example_deps.set(f"⚠ 缺少模块：{shown}")
            self.lbl_example_deps.configure(fg=self.WARN)
            self.btn_autofill_deps.configure(state="normal")

    def _on_example_selected(self, _event=None) -> None:
        self._update_example_status()
        self._refresh_dynamic_options()

    def _on_autofill_example_deps(self) -> None:
        if self.busy:
            return
        example = self._selected_example()
        if example is None:
            return
        self._apply_quick_override(
            compute_dependency_overrides(example),
            f"已自动勾选示例「{example.id}」所需全部依赖模块。",
        )

    def _refresh_dynamic_options(self) -> None:
        for child in self.dynamic_frame.winfo_children():
            child.destroy()

        kind = self._current_export_kind()
        self.dynamic_frame.columnconfigure(1, weight=1)

        summary = self.session.summary
        mismatch_msg = ""
        if summary is not None:
            if kind == "ccs" and summary.platform != "f2837xs":
                mismatch_msg = f"⚠ 当前配置为「{summary.platform_label}」，导出 CCS 工程需在第 1 步切换到 TI F28377S。"
            elif kind in ("vitis_ws", "vitis_portable") and summary.platform != "zynq7000":
                mismatch_msg = f"⚠ 当前配置为「{summary.platform_label}」，导出 Vitis 工程需在第 1 步切换到 Xilinx Zynq-7000。"
            elif kind == "stm32_cmake" and summary.platform != "cortex_m":
                mismatch_msg = f"⚠ 当前配置为「{summary.platform_label}」，导出 STM32 / Cortex-M 工程需在第 1 步切换到 STM32 / Cortex-M。"
            elif kind == "host_cmake" and summary.platform != "host":
                mismatch_msg = f"⚠ 当前配置为「{summary.platform_label}」，导出 PC CMake 工程需在第 1 步切换到 PC 主机。"

        if mismatch_msg:
            tk.Label(
                self.dynamic_frame,
                text=mismatch_msg,
                bg="#FFF8E6",
                fg=self.WARN,
                font=(self.font_family, 8, "bold"),
                padx=8,
                pady=4,
                anchor="w",
            ).grid(row=99, column=0, columnspan=3, sticky="ew", pady=(6, 0))

        if kind == "generic":
            self.combo_example.configure(state="disabled")
            self._update_example_status()
            tk.Label(
                self.dynamic_frame,
                text="将导出干净的 include/（含自动生成的 dpc_autoconf.h）、裁剪后的 src/ 与 port/、源文件清单与导入说明。",
                bg="#F8FAFD",
                fg=self.TEXT_MUTED,
                font=(self.font_family, 8),
                anchor="w",
            ).grid(row=0, column=0, columnspan=3, sticky="w")
            return

        self.combo_example.configure(state="readonly")
        self._update_example_status()

        if kind == "ccs":
            ttk.Checkbutton(
                self.dynamic_frame,
                text="导出后自动调用本机 TI cl2000 隔离试编译验证（确保 0 警告 0 错误）",
                variable=self.var_ccs_verify,
            ).grid(row=0, column=0, columnspan=3, sticky="w", pady=(0, 4))

            tk.Label(self.dynamic_frame, text="TI CGT 目录：", bg="#F8FAFD", fg=self.TEXT_PRIMARY).grid(
                row=1, column=0, sticky="w"
            )
            ttk.Entry(self.dynamic_frame, textvariable=self.var_ti_cgt).grid(
                row=1, column=1, sticky="ew", padx=(6, 6)
            )
            self._make_secondary_button(self.dynamic_frame, "浏览...", self._on_browse_ti_cgt).grid(
                row=1, column=2, sticky="e"
            )
            hint = (
                "已自动检测到 TI 编译器，可直接勾选验证。"
                if self.var_ti_cgt.get()
                else "未自动检测到 TI C2000 CGT，不影响导出 CCS 工程；如需试编译请手动指定目录。"
            )
            tk.Label(self.dynamic_frame, text=hint, bg="#F8FAFD", fg=self.TEXT_MUTED, font=(self.font_family, 8)).grid(
                row=2, column=1, columnspan=2, sticky="w", padx=(6, 0), pady=(3, 0)
            )

        elif kind == "vitis_ws":
            tk.Label(self.dynamic_frame, text="硬件 .xsa 文件：", bg="#F8FAFD", fg=self.TEXT_PRIMARY).grid(
                row=0, column=0, sticky="w", pady=2
            )
            ttk.Entry(self.dynamic_frame, textvariable=self.var_xsa_path).grid(
                row=0, column=1, sticky="ew", padx=(6, 6), pady=2
            )
            self._make_secondary_button(self.dynamic_frame, "选择 .xsa...", self._on_browse_xsa).grid(
                row=0, column=2, sticky="e", pady=2
            )

            tk.Label(self.dynamic_frame, text="Vitis xsct 工具：", bg="#F8FAFD", fg=self.TEXT_PRIMARY).grid(
                row=1, column=0, sticky="w", pady=2
            )
            ttk.Entry(self.dynamic_frame, textvariable=self.var_xsct_path).grid(
                row=1, column=1, sticky="ew", padx=(6, 6), pady=2
            )
            self._make_secondary_button(self.dynamic_frame, "浏览...", self._on_browse_xsct).grid(
                row=1, column=2, sticky="e", pady=2
            )

            auto_chk = ttk.Checkbutton(
                self.dynamic_frame,
                text="生成工作空间后自动编译生成 ELF（需勾选上方 main.c 模板）",
                variable=self.var_vitis_auto_build,
            )
            auto_chk.grid(row=2, column=0, columnspan=3, sticky="w", pady=(4, 0))
            if not self.var_include_starter.get():
                auto_chk.configure(state="disabled")

        elif kind == "vitis_portable":
            tk.Label(
                self.dynamic_frame,
                text="无需本机安装 Vitis 或准备 .xsa：导出目录包含 src/dpck、main.c、create_vitis_workspace.tcl 及双击版「一键生成Vitis工程.bat」。",
                bg="#F8FAFD",
                fg=self.TEXT_MUTED,
                font=(self.font_family, 8),
                wraplength=760,
                justify="left",
                anchor="w",
            ).grid(row=0, column=0, columnspan=3, sticky="w")

        elif kind == "stm32_cmake":
            ttk.Checkbutton(
                self.dynamic_frame,
                text="导出后自动调用本机 arm-none-eabi-gcc + CMake 交叉试编译验证 libdpck.a",
                variable=self.var_stm32_verify,
            ).grid(row=0, column=0, columnspan=3, sticky="w", pady=(0, 4))

            tk.Label(self.dynamic_frame, text="arm-none-eabi-gcc：", bg="#F8FAFD", fg=self.TEXT_PRIMARY).grid(
                row=1, column=0, sticky="w"
            )
            ttk.Entry(self.dynamic_frame, textvariable=self.var_arm_gcc).grid(
                row=1, column=1, sticky="ew", padx=(6, 6)
            )
            self._make_secondary_button(self.dynamic_frame, "浏览...", self._on_browse_arm_gcc).grid(
                row=1, column=2, sticky="e"
            )
            hint = (
                "已自动检测到 arm-none-eabi-gcc（含 STM32CubeIDE 内置工具链），可直接勾选交叉验证。"
                if self.var_arm_gcc.get()
                else "未自动检测到 arm-none-eabi-gcc，不影响导出工程包（含 CubeIDE UTF-8 配置、CMake、Keil/IAR 清单）。"
            )
            tk.Label(self.dynamic_frame, text=hint, bg="#F8FAFD", fg=self.TEXT_MUTED, font=(self.font_family, 8)).grid(
                row=2, column=1, columnspan=2, sticky="w", padx=(6, 0), pady=(3, 0)
            )

        elif kind == "host_cmake":
            cmake_found = detect_cmake() is not None
            ttk.Checkbutton(
                self.dynamic_frame,
                text="导出后自动使用本机 CMake 试编译并运行验证"
                + ("（已检测到 CMake）" if cmake_found else "（未检测到 CMake）"),
                variable=self.var_host_verify,
            ).grid(row=0, column=0, columnspan=3, sticky="w")

    def _compute_export_dest(self, parent_str: str, proj_name: str, kind: str) -> Path:
        folder_name = proj_name
        if kind == "vitis_ws" and proj_name and not proj_name.endswith("_ws"):
            folder_name = f"{proj_name}_ws"
        return Path(parent_str) / folder_name if parent_str else Path(folder_name)

    def _update_final_path_preview(self) -> None:
        parent = self.var_export_parent.get().strip()
        name = self.var_project_name.get().strip() or "<工程名>"
        kind = self._current_export_kind()
        preview = str(self._compute_export_dest(parent, name, kind))
        if kind == "vitis_ws":
            self.var_final_path_preview.set(f"最终 Vitis 工作空间路径：{preview}（打开 Vitis 请选此目录，而非内部子目录）")
        else:
            self.var_final_path_preview.set(f"最终导出路径：{preview}")

    def _set_busy(self, busy: bool, status_msg: str) -> None:
        self.busy = busy
        state = "disabled" if busy else "normal"
        readonly_state = "disabled" if busy else "readonly"

        for btn in self.platform_buttons.values():
            btn.configure(state=state)
        self.combo_preset.configure(state=readonly_state)
        self.combo_format.configure(state=readonly_state)
        self.combo_example.configure(
            state="disabled" if (busy or self._current_export_kind() == "generic") else "readonly"
        )
        for widget in (
            self.btn_import_cfg,
            self.btn_guiconfig,
            self.btn_save_def,
            self.btn_reset_tpl,
            self.btn_view_mods,
            self.btn_browse_out,
            self.btn_export,
            self.entry_project_name,
            self.entry_export_parent,
        ):
            widget.configure(state=state)
        if busy:
            self.btn_autofill_deps.configure(state="disabled")
        else:
            self._update_example_status()

        self.var_status.set(status_msg)
        if busy:
            self.progress.start(12)
        else:
            self.progress.stop()

    def _append_log(self, msg: str) -> None:
        self.log_text.configure(state="normal")
        self.log_text.insert("end", msg + "\n")
        self.log_text.see("end")
        self.log_text.configure(state="disabled")

    def _toggle_log_panel(self, force_show: bool | None = None) -> None:
        want_show = (not self._log_visible) if force_show is None else force_show
        if want_show == self._log_visible:
            return
        self._log_visible = want_show
        if want_show:
            self.log_container.pack(fill="both", expand=True)
            self.btn_toggle_log.configure(text="▾ 隐藏详细日志")
        else:
            self.log_container.pack_forget()
            self.btn_toggle_log.configure(text="▸ 展开详细日志")

    # ---------------- Event Handlers ----------------

    def _on_platform_click(self, platform: str) -> None:
        if self.busy:
            return
        self._select_platform(platform, load_default=True)
        self.var_status.set(f"已切换到 {platform} 推荐模板，可直接导出或打开 guiconfig 精细裁剪。")

    def _on_preset_selected(self, _event=None) -> None:
        if self.busy:
            return
        label = self.var_preset.get()
        for preset in self.current_presets:
            if preset.display_label == label:
                self.var_preset_desc.set(preset.description)
                self._load_config_into_session(preset.path)
                self.var_status.set(f"已加载预设：{preset.name}")
                return

    def _on_project_name_typed(self, _event=None) -> None:
        self._custom_project_name = True

    def _on_project_name_changed(self) -> None:
        self._update_final_path_preview()
        raw = self.var_project_name.get()
        try:
            sanitize_project_name(raw)
            self.var_project_name_hint.set("✓ 名称有效")
            if hasattr(self, "lbl_project_name_hint"):
                self.lbl_project_name_hint.configure(fg=self.SUCCESS)
        except ValueError as exc:
            self.var_project_name_hint.set(f"✕ {exc}")
            if hasattr(self, "lbl_project_name_hint"):
                self.lbl_project_name_hint.configure(fg=self.DANGER)

    def _on_import_config(self) -> None:
        if self.busy:
            return
        chosen = filedialog.askopenfilename(
            title="选择已有的 .config 或 defconfig 配置文件",
            initialdir=str(ROOT / "configs"),
            filetypes=[("Kconfig 配置文件", "*defconfig *.config .config"), ("所有文件", "*.*")],
        )
        if not chosen:
            return
        path = Path(chosen)
        self._load_config_into_session(path)
        self.var_preset_desc.set(f"当前已导入外部配置：{path}")
        self.var_status.set(f"已导入外部配置：{path.name}")

    def _on_save_defconfig(self) -> None:
        if self.busy:
            return
        chosen = filedialog.asksaveasfilename(
            title="将当前裁剪配置另存为 defconfig",
            initialdir=str(ROOT / "build"),
            initialfile=f"{self.var_project_name.get().strip() or 'custom'}_defconfig",
            filetypes=[("defconfig 文件", "*_defconfig"), ("所有文件", "*.*")],
        )
        if not chosen:
            return
        try:
            saved = self.session.save_defconfig(Path(chosen))
            self._append_log(f"已保存精简预设：{saved}")
            messagebox.showinfo("保存成功", f"已将当前配置保存为精简 defconfig：\n{saved}")
        except Exception as exc:
            messagebox.showerror("保存失败", str(exc))

    def _on_reset_preset(self) -> None:
        if self.busy or self.session.seed_path is None:
            return
        self._load_config_into_session(self.session.seed_path)
        self.var_status.set(f"已重置为模板：{self.session.seed_path.name}")

    def _on_launch_guiconfig(self) -> None:
        if self.busy:
            return
        self._set_busy(True, "已弹出图形化配置窗口 (guiconfig)，请勾选完成后点 Save 并关闭窗口...")
        self._append_log("正在启动官方 Kconfig guiconfig 窗口...")

        def worker() -> None:
            try:
                summary = self.session.launch_guiconfig()
                self.events.put(("guiconfig_ok", summary))
            except Exception as exc:
                self.events.put(("guiconfig_err", str(exc)))

        threading.Thread(target=worker, daemon=True).start()

    def _on_browse_export_dir(self) -> None:
        initial = self.var_export_parent.get().strip() or str(ROOT / "build")
        chosen = filedialog.askdirectory(title="选择工程保存位置（父目录）", initialdir=initial)
        if chosen:
            self.var_export_parent.set(chosen)

    def _on_browse_xsa(self) -> None:
        initial = str(Path(self.var_xsa_path.get()).parent) if self.var_xsa_path.get().strip() else str(ROOT)
        chosen = filedialog.askopenfilename(
            title="选择 Vivado 导出的 Zynq 硬件文件 (.xsa)",
            initialdir=initial,
            filetypes=[("Xilinx Hardware Archive (*.xsa)", "*.xsa"), ("所有文件", "*.*")],
        )
        if chosen:
            self.var_xsa_path.set(chosen)

    def _on_browse_xsct(self) -> None:
        initial = str(Path(self.var_xsct_path.get()).parent) if self.var_xsct_path.get().strip() else "D:\\Xilinx"
        chosen = filedialog.askopenfilename(
            title="选择 Vitis 的 xsct.bat（通常在 Vitis/<版本>/bin/xsct.bat）",
            initialdir=initial,
            filetypes=[("XSCT 脚本工具", "xsct.bat xsct"), ("所有文件", "*.*")],
        )
        if chosen:
            self.var_xsct_path.set(chosen)

    def _on_browse_ti_cgt(self) -> None:
        initial = self.var_ti_cgt.get().strip() or "C:\\ti"
        chosen = filedialog.askdirectory(
            title="选择 TI C2000 编译器根目录（含 bin/cl2000.exe）",
            initialdir=initial,
        )
        if chosen:
            self.var_ti_cgt.set(chosen)

    def _on_browse_arm_gcc(self) -> None:
        initial = str(Path(self.var_arm_gcc.get()).parent) if self.var_arm_gcc.get().strip() else "C:\\ST"
        chosen = filedialog.askopenfilename(
            title="选择 arm-none-eabi-gcc 编译器",
            initialdir=initial,
            filetypes=[("ARM GCC", "arm-none-eabi-gcc.exe arm-none-eabi-gcc"), ("所有文件", "*.*")],
        )
        if chosen:
            self.var_arm_gcc.set(chosen)

    def _on_export_click(self) -> None:
        if self.busy:
            return
        parent_str = self.var_export_parent.get().strip()
        proj_name = self.var_project_name.get().strip()
        if not parent_str:
            messagebox.showwarning("请填写保存位置", "请先选择一个工程保存位置。")
            return
        if not proj_name:
            messagebox.showwarning("请填写工程名称", "请先填写工程名称（例如 dpck_f28377s_app）。")
            return

        kind = self._current_export_kind()
        selected_example = None if kind == "generic" else self._selected_example()
        example_id = selected_example.id if selected_example is not None else NO_STARTER_ID
        if selected_example is not None and self.session.summary is not None:
            missing = missing_symbols(selected_example, self.session.summary)
            if missing:
                confirm_deps = messagebox.askyesno(
                    "自动补齐示例依赖模块",
                    f"所选示例「{selected_example.name}」依赖以下尚未启用的模块：\n"
                    f"  {', '.join(missing)}\n\n"
                    "是否自动勾选这些模块并继续导出工程？",
                )
                if not confirm_deps:
                    return
                self._apply_quick_override(
                    compute_dependency_overrides(selected_example),
                    f"已自动勾选示例「{selected_example.id}」所需依赖模块。",
                )

        dest = self._compute_export_dest(parent_str, proj_name, kind)
        overwrite = self.var_overwrite.get()
        if dest.exists() and not overwrite:
            confirm = messagebox.askyesno(
                "目标目录已存在",
                f"目录已存在：\n{dest}\n\n是否清空并覆盖该目录？",
            )
            if not confirm:
                return
            overwrite = True

        verify_build = (
            self.var_ccs_verify.get()
            if kind == "ccs"
            else (
                self.var_stm32_verify.get()
                if kind == "stm32_cmake"
                else (self.var_host_verify.get() if kind == "host_cmake" else False)
            )
        )

        request = ExportRequest(
            export_kind=kind,
            project_name=proj_name,
            output_dir=dest,
            include_starter=(selected_example is not None),
            example_id=example_id,
            overwrite=overwrite,
            verify_build=verify_build,
            xsa_path=Path(self.var_xsa_path.get().strip()) if self.var_xsa_path.get().strip() else None,
            xsct_path=Path(self.var_xsct_path.get().strip()) if self.var_xsct_path.get().strip() else None,
            vitis_auto_build=self.var_vitis_auto_build.get(),
            ti_cgt_root=Path(self.var_ti_cgt.get().strip()) if self.var_ti_cgt.get().strip() else None,
            arm_gcc_path=Path(self.var_arm_gcc.get().strip()) if self.var_arm_gcc.get().strip() else None,
        )

        self._persist_preferences()
        if kind == "vitis_ws" or verify_build:
            self._toggle_log_panel(force_show=True)

        self._set_busy(True, f"正在导出工程「{proj_name}」，请稍候...")
        self._append_log("------------------------------------------------------------")

        def worker() -> None:
            try:
                res = export_project(
                    self.session,
                    request,
                    log=lambda line: self.events.put(("log", line)),
                )
                self.events.put(("export_ok", res))
            except Exception as exc:
                self.events.put(("export_err", str(exc)))

        threading.Thread(target=worker, daemon=True).start()

    def _poll_events(self) -> None:
        try:
            while True:
                kind, payload = self.events.get_nowait()
                if kind == "log":
                    self._append_log(payload)
                elif kind == "guiconfig_ok":
                    self._apply_summary(payload)
                    self._set_busy(False, "配置已同步更新！现在可以点击「一键导出工程」。")
                    self._append_log(f"guiconfig 配置已回读：哈希 {payload.config_hash[:12]}")
                elif kind == "guiconfig_err":
                    self._set_busy(False, "图形化配置窗口异常退出，请查看日志。")
                    self._toggle_log_panel(force_show=True)
                    self._append_log(payload)
                    messagebox.showerror("配置窗口异常", payload)
                elif kind == "export_ok":
                    self.last_export_dir = payload.output_dir
                    self._persist_preferences()
                    self._set_busy(False, f"导出成功：{payload.output_dir}")
                    self._show_export_success_dialog(payload)
                elif kind == "export_err":
                    self._set_busy(False, "导出未完成，请查看错误提示。")
                    self._toggle_log_panel(force_show=True)
                    self._append_log("ERROR: " + payload)
                    messagebox.showerror("导出失败", payload)
        except queue.Empty:
            pass
        self.root.after(80, self._poll_events)

    # ---------------- Helper Dialogs ----------------

    def _on_show_modules_dialog(self) -> None:
        summary = self.session.summary
        if summary is None:
            return
        dlg = tk.Toplevel(self.root)
        dlg.title(f"已选模块清单（共 {len(summary.enabled_modules)} 项）")
        dlg.geometry("760x480")
        dlg.configure(bg=self.BG_MAIN)
        dlg.transient(self.root)

        top = tk.Frame(dlg, bg=self.BG_MAIN, padx=12, pady=10)
        top.pack(fill="x")
        tk.Label(top, text="搜索过滤：", bg=self.BG_MAIN).pack(side="left")
        search_var = tk.StringVar()
        ttk.Entry(top, textvariable=search_var, width=32).pack(side="left", padx=(4, 12))

        layer_var = tk.StringVar(value="全部")
        for lyr in ("全部", "L1", "L2", "L3", "CLA"):
            ttk.Radiobutton(top, text=lyr, value=lyr, variable=layer_var).pack(side="left", padx=4)

        def copy_includes() -> None:
            incs = [f'#include "{m.header}"' for m in summary.enabled_modules if m.header]
            text = '#include "dpck.h"\n\n/* 或者按需单独包含以下已选头文件： */\n' + "\n".join(incs) + "\n"
            dlg.clipboard_clear()
            dlg.clipboard_append(text)
            messagebox.showinfo("已复制", f"已复制 {len(incs)} 个模块头文件 #include 清单到剪贴板。", parent=dlg)

        self._make_secondary_button(top, "📋 复制 #include", copy_includes).pack(side="right")

        frame = tk.Frame(dlg, bg=self.BG_MAIN, padx=12, pady=(0, 12))
        frame.pack(fill="both", expand=True)

        cols = ("layer", "symbol", "dtype", "header", "brief")
        tree = ttk.Treeview(frame, columns=cols, show="headings")
        tree.heading("layer", text="层级")
        tree.heading("symbol", text="Kconfig 符号")
        tree.heading("dtype", text="精度")
        tree.heading("header", text="头文件")
        tree.heading("brief", text="功能说明")
        tree.column("layer", width=55, anchor="center")
        tree.column("symbol", width=165)
        tree.column("dtype", width=65, anchor="center")
        tree.column("header", width=215)
        tree.column("brief", width=230)

        ysb = ttk.Scrollbar(frame, orient="vertical", command=tree.yview)
        tree.configure(yscrollcommand=ysb.set)
        tree.pack(side="left", fill="both", expand=True)
        ysb.pack(side="right", fill="y")

        def refresh(*_) -> None:
            q = search_var.get().strip().lower()
            lyr_filter = layer_var.get()
            tree.delete(*tree.get_children())
            for mod in summary.enabled_modules:
                if lyr_filter != "全部" and mod.layer != lyr_filter:
                    continue
                hay = f"{mod.symbol} {mod.header} {mod.brief} {mod.category}".lower()
                if q and q not in hay:
                    continue
                tree.insert("", "end", values=(mod.layer, mod.symbol, mod.dtype, mod.header, mod.brief))

        search_var.trace_add("write", refresh)
        layer_var.trace_add("write", refresh)
        refresh()

    def _show_export_success_dialog(self, result: ExportResult) -> None:
        dlg = tk.Toplevel(self.root)
        dlg.title("工程导出成功")
        dlg.geometry("580x320")
        dlg.configure(bg=self.BG_CARD)
        dlg.transient(self.root)
        dlg.grab_set()

        wrap = tk.Frame(dlg, bg=self.BG_CARD, padx=20, pady=16)
        wrap.pack(fill="both", expand=True)

        tk.Label(
            wrap,
            text="✓  工程导出成功！",
            bg=self.BG_CARD,
            fg=self.SUCCESS,
            font=(self.font_family, 13, "bold"),
            anchor="w",
        ).pack(fill="x")

        info_lines = [
            f"工程名称：{result.project_name}",
            f"导出目录：{result.output_dir}",
            f"包含文件：{result.cpu_source_count} 个 CPU 源文件，{result.cla_source_count} 个 CLA 源文件，{result.header_count} 个头文件",
            "已自动在导出目录内生成《如何打开本工程.txt》。",
        ]
        if result.verify_detail:
            info_lines.append(f"验证结果：{result.verify_detail}")

        tk.Label(
            wrap,
            text="\n".join(info_lines),
            bg="#F5F9F6",
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 9),
            justify="left",
            anchor="w",
            padx=12,
            pady=10,
            wraplength=520,
        ).pack(fill="x", pady=(12, 16))

        btn_row = tk.Frame(wrap, bg=self.BG_CARD)
        btn_row.pack(fill="x", side="bottom")

        if result.export_kind == "vitis_ws" and result.vitis_exe is not None:
            def _launch_vitis() -> None:
                if sys.platform == "win32":
                    subprocess.Popen(
                        ["cmd", "/c", "call", str(result.vitis_exe), "-workspace", str(result.output_dir)],
                        creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
                    )
                else:
                    subprocess.Popen([str(result.vitis_exe), "-workspace", str(result.output_dir)])

            self._make_primary_button(
                btn_row,
                "🚀  直接在 Vitis 中打开",
                _launch_vitis,
                font_size=9,
                pady=7,
            ).pack(side="left", padx=(0, 8))
            self._make_secondary_button(
                btn_row,
                "📂  打开目录",
                lambda: _open_in_file_manager(result.output_dir),
            ).pack(side="left", padx=(0, 8))
        else:
            self._make_primary_button(
                btn_row,
                "📂  打开导出文件夹",
                lambda: _open_in_file_manager(result.output_dir),
                font_size=9,
                pady=7,
            ).pack(side="left", padx=(0, 8))

        self._make_secondary_button(
            btn_row,
            "📖  查看如何导入 IDE",
            lambda: self._show_guide_viewer(result.guide_text),
        ).pack(side="left", padx=(0, 8))

        self._make_secondary_button(btn_row, "完成", dlg.destroy).pack(side="right")

    def _show_guide_viewer(self, guide_text: str) -> None:
        dlg = tk.Toplevel(self.root)
        dlg.title("如何打开与导入本工程")
        dlg.geometry("680x440")
        dlg.transient(self.root)
        txt = scrolledtext.ScrolledText(dlg, font=(self.font_family, 9), padx=12, pady=10, wrap="word")
        txt.pack(fill="both", expand=True)
        txt.insert("1.0", guide_text)
        txt.configure(state="disabled")

    def _on_show_toolchain_dialog(self) -> None:
        rows = detect_environment_report()
        dlg = tk.Toplevel(self.root)
        dlg.title("本机工具链检测")
        dlg.geometry("680x280")
        dlg.configure(bg=self.BG_CARD)
        dlg.transient(self.root)

        wrap = tk.Frame(dlg, bg=self.BG_CARD, padx=16, pady=14)
        wrap.pack(fill="both", expand=True)
        tk.Label(
            wrap,
            text="本机编译器与 IDE 工具链自动扫描结果（未检测到不影响源码包导出）",
            bg=self.BG_CARD,
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 10, "bold"),
            anchor="w",
        ).pack(fill="x", pady=(0, 10))

        for name, detail, ok in rows:
            row = tk.Frame(wrap, bg="#F8FAFD", highlightbackground="#E1E8F2", highlightthickness=1, padx=10, pady=6)
            row.pack(fill="x", pady=(0, 6))
            tk.Label(
                row,
                text="● 已就绪" if ok else "○ 未发现",
                bg="#F8FAFD",
                fg=self.SUCCESS if ok else self.TEXT_MUTED,
                font=(self.font_family, 8, "bold"),
                width=9,
                anchor="w",
            ).pack(side="left")
            tk.Label(
                row,
                text=name,
                bg="#F8FAFD",
                fg=self.TEXT_PRIMARY,
                font=(self.font_family, 9, "bold"),
                width=26,
                anchor="w",
            ).pack(side="left")
            tk.Label(
                row,
                text=detail,
                bg="#F8FAFD",
                fg=self.TEXT_MUTED,
                font=("Consolas" if ok else self.font_family, 8),
                anchor="w",
            ).pack(side="left", fill="x", expand=True)

    def _on_show_autoconf_dialog(self) -> None:
        text = self.session.read_autoconf_text()
        dlg = tk.Toplevel(self.root)
        dlg.title("当前生成的 L0/core/dpc_autoconf.h 预览")
        dlg.geometry("720x500")
        dlg.transient(self.root)

        top = tk.Frame(dlg, bg=self.BG_MAIN, padx=10, pady=6)
        top.pack(fill="x")
        tk.Label(top, text="以下内容将在导出工程时自动写入 dpck/include/L0/core/dpc_autoconf.h", bg=self.BG_MAIN, fg=self.TEXT_MUTED).pack(side="left")

        def copy_all() -> None:
            dlg.clipboard_clear()
            dlg.clipboard_append(text)
            messagebox.showinfo("已复制", "已复制 dpc_autoconf.h 全文到剪贴板。", parent=dlg)

        self._make_secondary_button(top, "📋 复制全文", copy_all).pack(side="right")

        box = scrolledtext.ScrolledText(dlg, font=("Consolas", 9), padx=10, pady=8, wrap="none")
        box.pack(fill="both", expand=True)
        box.insert("1.0", text)
        box.configure(state="disabled")

    def _on_open_last_export(self) -> None:
        if self.last_export_dir is not None and self.last_export_dir.exists():
            _open_in_file_manager(self.last_export_dir)
        else:
            messagebox.showinfo("暂无记录", "尚未导出过工程，或上次导出目录已不存在。")

    def _persist_preferences(self) -> None:
        self.prefs.update(
            {
                "last_platform": self.var_platform.get(),
                "export_parent_dir": self.var_export_parent.get().strip(),
                "xsa_path": self.var_xsa_path.get().strip(),
                "xsct_path": self.var_xsct_path.get().strip(),
                "ti_cgt_root": self.var_ti_cgt.get().strip(),
                "arm_gcc_path": self.var_arm_gcc.get().strip(),
                "last_export_dir": str(self.last_export_dir) if self.last_export_dir else "",
            }
        )
        save_preferences(self.prefs)

    def _on_close(self) -> None:
        self._persist_preferences()
        self.session.cleanup()
        self.root.destroy()


def run_studio() -> int:
    """Launch the DPCK Studio desktop application."""
    _enable_hidpi()
    root = tk.Tk()
    DPCKStudioApp(root)
    root.mainloop()
    return 0
