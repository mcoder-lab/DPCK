# SPDX-License-Identifier: Apache-2.0
"""Modern dual-pane Workbench GUI for DPCK Studio (pure Python stdlib tkinter/ttk)."""

from __future__ import annotations

import ctypes
import os
from pathlib import Path
import queue
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import font as tkfont
from tkinter import filedialog, messagebox, scrolledtext, ttk
from typing import Any

from dpck_tools.studio import STUDIO_VERSION
from dpck_tools.studio.buck_panel import BuckPanel
from dpck_tools.studio.power_panel import PowerPanel
from dpck_tools.studio.catalog import (
    ExampleEntry,
    NO_STARTER_ID,
    compute_dependency_overrides,
    list_examples_for_platform,
    missing_symbols,
    resolve_full_dependency_tree,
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
    ROOT,
    StudioSession,
    load_preferences,
    save_preferences,
)
from dpck_tools.studio.templates import sanitize_project_name
from dpck_tools.studio.updater import (
    ExistingProjectInfo,
    UpdateResult,
    inspect_existing_project,
    update_existing_project,
)


EXPORT_FORMATS: list[tuple[str, str]] = [
    ("ccs", "TI CCS 12.x 自包含工程 (.projectspec)"),
    ("vitis_ws", "Xilinx Vitis 完整工作空间 (xsct + .xsa)"),
    ("vitis_portable", "Xilinx Vitis 便携源码包 (无 .xsa)"),
    ("stm32_cmake", "STM32 / Cortex-M 工程包 (CubeIDE/CMake/Keil)"),
    ("host_cmake", "PC 主机独立 CMake 工程 (VS Code / CLion)"),
    ("generic", "通用纯裁剪源码包 (include + src + 清单)"),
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

EXAMPLE_CATEGORIES: list[str] = [
    "全部",
    "上板实战",
    "DC-DC 电源",
    "PFC / 整流",
    "DC-AC 逆变/并网",
    "新能源/储能",
    "电机/伺服",
    "公共运行框架",
    "基础模板",
    "综合仿真套件",
]

DEP_LAYER_TITLES: dict[str, str] = {
    "L3": "L3 应用与运行框架",
    "L2": "L2 控制 / 调制 / 观测 / 保护",
    "L1": "L1 基础数学与数字信号处理",
    "CLA": "CLA1 协处理器加速",
}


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
    """Modern dual-pane Workbench controller for DPCK Studio."""

    BG_NAVY = "#0F2442"
    BG_NAVY_PILL = "#1E3D6B"
    BG_NAVY_HOVER = "#2A5088"
    BG_MAIN = "#EEF2F7"
    BG_CARD = "#FFFFFF"
    BG_SUBTLE = "#F6F8FC"
    BORDER = "#D4DEE9"
    TEXT_PRIMARY = "#17212E"
    TEXT_MUTED = "#5A687B"
    ACCENT = "#1A66CC"
    ACCENT_HOVER = "#1452A6"
    ACCENT_SOFT = "#E9F2FE"
    SUCCESS = "#15803D"
    SUCCESS_HOVER = "#116931"
    SUCCESS_SOFT = "#ECFDF3"
    WARN = "#B45309"
    WARN_SOFT = "#FFFBEB"
    DANGER = "#B91C1C"

    def __init__(self, root: tk.Tk) -> None:
        self.root = root
        self.session = StudioSession()
        self.prefs = load_preferences()
        self.events: queue.Queue[tuple[str, Any]] = queue.Queue()
        self.busy = False
        self.mode = "create"  # "create" | "update"
        self.current_examples: list[ExampleEntry] = []
        self.filtered_examples: list[ExampleEntry] = []
        self.selected_example_id: str = "board_f28377s_buck_cvcc"
        self.loaded_existing: ExistingProjectInfo | None = None
        self._custom_project_name = False
        self._syncing_quick = False
        self._syncing_example_list = False

        self.font_family = "Microsoft YaHei UI" if sys.platform == "win32" else "TkDefaultFont"

        self._setup_window()
        self._setup_styles()
        self._init_vars()
        self._build_ui()

        initial_platform = self.prefs.get("last_platform", "f2837xs")
        if initial_platform not in ("f2837xs", "zynq7000", "cortex_m", "host"):
            initial_platform = "f2837xs"
        self._select_platform(initial_platform, load_default=True)

        self.root.protocol("WM_DELETE_WINDOW", self._on_close)
        self.root.bind("<Destroy>", self._stop_polling, add="+")
        self._poll_id = self.root.after(80, self._poll_events)

    # ---------------- Window & Styling ----------------

    def _setup_window(self) -> None:
        self.root.title(f"DPCK Studio v{STUDIO_VERSION} — 跨平台实时控制算法配置与工程工作台")
        self.root.configure(bg=self.BG_MAIN)
        self.root.minsize(1000, 650)
        screen_w = self.root.winfo_screenwidth()
        screen_h = self.root.winfo_screenheight()
        scale = max(1.0, self.root.winfo_fpixels("1i") / 96)
        win_w = int(1420 * scale)
        win_h = int(870 * scale)
        win_w = min(win_w, max(980, screen_w - 40))
        win_h = min(win_h, max(640, screen_h - 60))
        pos_x = max(16, (screen_w - win_w) // 2)
        pos_y = max(12, (screen_h - win_h) // 2)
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
        style.configure("Subtle.TCheckbutton", background=self.BG_SUBTLE, font=(self.font_family, 8))
        style.configure("TRadiobutton", background=self.BG_CARD, font=(self.font_family, 9))
        style.configure("TNotebook", background=self.BG_MAIN, borderwidth=0)
        style.configure("TNotebook.Tab", padding=(14, 7), font=(self.font_family, 9, "bold"))
        self.table_font = tkfont.Font(self.root, family=self.font_family, size=9)
        self.heading_font = tkfont.Font(self.root, family=self.font_family, size=9, weight="bold")
        line = max(f.metrics("linespace") for f in (self.table_font, self.heading_font))
        self.cell_gap = max(12, line)
        style.configure("Treeview", font=self.table_font, rowheight=max(25, line + line // 2),
                        fieldbackground="#FFFFFF")
        style.configure("Treeview.Heading", font=self.heading_font)

    def _mount_table(self, tree: ttk.Treeview) -> None:
        frame = tree.master
        frame.columnconfigure(0, weight=1)
        frame.rowconfigure(0, weight=1)
        vertical = ttk.Scrollbar(frame, orient="vertical", command=tree.yview)
        horizontal = ttk.Scrollbar(frame, orient="horizontal", command=tree.xview)
        tree.configure(yscrollcommand=vertical.set, xscrollcommand=horizontal.set)
        tree.grid(row=0, column=0, sticky="nsew")
        vertical.grid(row=0, column=1, sticky="ns")
        horizontal.grid(row=1, column=0, sticky="ew")
        self._fit_table(tree)

    def _fit_table(self, tree: ttk.Treeview) -> None:
        """Keep every cell readable, including the disclosure icon and child indent."""
        columns = list(tree["columns"])
        nested = tree is getattr(self, "dep_tree", None)
        if nested:
            columns.insert(0, "#0")
        widths = [self.heading_font.measure(tree.heading(c, "text")) for c in columns]
        indent = max(24, self.cell_gap)
        for parent in tree.get_children():
            children = tree.get_children(parent) if nested else ()
            for item in (parent, *children):
                values = list(tree.item(item, "values"))
                if nested:
                    values.insert(0, tree.item(item, "text"))
                font = self.heading_font if children and item == parent else self.table_font
                for i, value in enumerate(values):
                    extra = indent * (1 if item == parent else 2) if nested and i == 0 else 0
                    widths[i] = max(widths[i], font.measure(str(value)) + extra)
        for c, width in zip(columns, widths):
            size = width + self.cell_gap
            tree.column(c, minwidth=size, width=size, stretch=c == columns[-1])
        tree.xview_moveto(0)

    def _init_vars(self) -> None:
        default_out = self.prefs.get("export_parent_dir") or str(ROOT / "build" / "studio_exports")
        detected_xsct = self.prefs.get("xsct_path") or (str(detect_xsct()) if detect_xsct() else "")
        detected_cgt = self.prefs.get("ti_cgt_root") or (str(detect_ti_cgt()) if detect_ti_cgt() else "")
        detected_arm_gcc = self.prefs.get("arm_gcc_path") or (str(detect_arm_gcc()) if detect_arm_gcc() else "")

        self.var_platform = tk.StringVar(value="f2837xs")

        self.var_quick_f64 = tk.BooleanVar(value=False)
        self.var_quick_ramfunc = tk.BooleanVar(value=False)
        self.var_quick_cla = tk.BooleanVar(value=False)
        self.var_quick_zynq_core = tk.StringVar(value="CPU0")
        self.var_quick_cm_core = tk.StringVar(value=CORTEX_M_LABEL_BY_SYM["CORTEX_M_M4F"])

        self.var_export_format = tk.StringVar()
        self.var_project_name = tk.StringVar(value=DEFAULT_PROJECT_NAMES["f2837xs"])
        self.var_project_name_hint = tk.StringVar(value="✓ 有效")
        self.var_export_parent = tk.StringVar(value=default_out)
        self.var_final_path_preview = tk.StringVar(value="")
        self.var_pure_lib_only = tk.BooleanVar(value=False)
        self.var_overwrite = tk.BooleanVar(value=False)

        # Target-specific options
        self.var_ccs_verify = tk.BooleanVar(value=False)
        self.var_ti_cgt = tk.StringVar(value=detected_cgt)
        self.var_xsa_path = tk.StringVar(value=self.prefs.get("xsa_path", ""))
        self.var_xsct_path = tk.StringVar(value=detected_xsct)
        self.var_vitis_auto_build = tk.BooleanVar(value=True)
        self.var_stm32_verify = tk.BooleanVar(value=False)
        self.var_arm_gcc = tk.StringVar(value=detected_arm_gcc)
        self.var_host_verify = tk.BooleanVar(value=False)

        # Existing project update mode vars
        self.last_export_dir: Path | None = (
            Path(self.prefs["last_export_dir"]) if self.prefs.get("last_export_dir") else None
        )
        initial_upd = str(self.last_export_dir) if (self.last_export_dir and self.last_export_dir.is_dir()) else ""
        self.var_update_dir = tk.StringVar(value=initial_upd)
        self.var_update_verify = tk.BooleanVar(value=False)

        # Right Workbench filters
        self.var_ex_category = tk.StringVar(value="全部")
        self.var_ex_search = tk.StringVar(value="")
        self.var_mod_search = tk.StringVar(value="")
        self.var_mod_layer = tk.StringVar(value="全部")

        # Bottom summary & status
        self.var_bottom_summary = tk.StringVar(value="正在初始化配置会话...")
        self.var_status = tk.StringVar(value="就绪：选择目标芯片与示例模板，或切换到「无损更新已有工程」模式。")

        self.var_export_format.trace_add("write", lambda *_: self._on_export_format_changed())
        self.var_project_name.trace_add("write", lambda *_: self._on_project_name_changed())
        self.var_export_parent.trace_add("write", lambda *_: self._update_final_path_preview())
        self.var_ex_search.trace_add("write", lambda *_: self._populate_example_tree())
        self.var_mod_search.trace_add("write", lambda *_: self._refresh_modules_tab())
        self.var_mod_layer.trace_add("write", lambda *_: self._refresh_modules_tab())

    # ---------------- UI Primitives ----------------

    def _make_card(self, parent: tk.Widget, step_num: str, title: str, subtitle: str = "") -> tk.Frame:
        outer = tk.Frame(parent, bg=self.BORDER, padx=1, pady=1)
        outer.pack(fill="x", pady=(0, 8))
        card = tk.Frame(outer, bg=self.BG_CARD, padx=12, pady=10)
        card.pack(fill="both", expand=True)

        hdr = tk.Frame(card, bg=self.BG_CARD)
        hdr.pack(fill="x", pady=(0, 7))
        tk.Label(
            hdr,
            text=step_num,
            bg=self.ACCENT,
            fg="#FFFFFF",
            font=(self.font_family, 8, "bold"),
            width=2,
            padx=3,
            pady=1,
        ).pack(side="left", padx=(0, 7))
        tk.Label(
            hdr,
            text=title,
            bg=self.BG_CARD,
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 9, "bold"),
        ).pack(side="left")
        if subtitle:
            tk.Label(
                hdr,
                text=subtitle,
                bg=self.BG_CARD,
                fg=self.TEXT_MUTED,
                font=(self.font_family, 8),
            ).pack(side="right")
        return card

    def _make_primary_button(
        self,
        parent: tk.Widget,
        text: str,
        command,
        *,
        bg: str | None = None,
        hover: str | None = None,
        font_size: int = 10,
        padx: int = 16,
        pady: int = 8,
    ) -> tk.Button:
        fill_bg = bg or self.ACCENT
        fill_hover = hover or self.ACCENT_HOVER
        return tk.Button(
            parent,
            text=text,
            command=command,
            bg=fill_bg,
            fg="#FFFFFF",
            activebackground=fill_hover,
            activeforeground="#FFFFFF",
            disabledforeground="#DCE6F5",
            relief="flat",
            bd=0,
            cursor="hand2",
            font=(self.font_family, font_size, "bold"),
            padx=padx,
            pady=pady,
        )

    def _make_secondary_button(self, parent: tk.Widget, text: str, command, *, padx: int = 9, pady: int = 4) -> tk.Button:
        return tk.Button(
            parent,
            text=text,
            command=command,
            bg="#EDF2F8",
            fg=self.TEXT_PRIMARY,
            activebackground="#DCE6F2",
            activeforeground=self.TEXT_PRIMARY,
            relief="flat",
            bd=0,
            cursor="hand2",
            font=(self.font_family, 8),
            padx=padx,
            pady=pady,
        )

    # ---------------- Main Layout Construction ----------------

    def _build_ui(self) -> None:
        # 1. Top Navy App Bar with Mode Switcher
        banner = tk.Frame(self.root, bg=self.BG_NAVY, padx=16, pady=10)
        banner.pack(fill="x", side="top")

        brand = tk.Frame(banner, bg=self.BG_NAVY)
        brand.pack(side="left")
        tk.Label(
            brand,
            text="DPCK Studio",
            bg=self.BG_NAVY,
            fg="#FFFFFF",
            font=(self.font_family, 13, "bold"),
        ).pack(side="left")
        tk.Label(
            brand,
            text=f"v{STUDIO_VERSION}",
            bg=self.BG_NAVY_PILL,
            fg="#C5DEFF",
            font=(self.font_family, 8, "bold"),
            padx=6,
            pady=2,
        ).pack(side="left", padx=(8, 16))

        # Segmented Mode Switcher: Create vs Lossless Update
        mode_wrap = tk.Frame(banner, bg="#0A1930", padx=3, pady=3)
        mode_wrap.pack(side="left")
        self.btn_mode_create = tk.Button(
            mode_wrap,
            text="✦  新建工程",
            command=lambda: self._switch_mode("create"),
            relief="flat",
            bd=0,
            cursor="hand2",
            font=(self.font_family, 9, "bold"),
            padx=12,
            pady=4,
        )
        self.btn_mode_create.pack(side="left")
        self.btn_mode_update = tk.Button(
            mode_wrap,
            text="🔄  无损更新已有工程",
            command=lambda: self._switch_mode("update"),
            relief="flat",
            bd=0,
            cursor="hand2",
            font=(self.font_family, 9, "bold"),
            padx=12,
            pady=4,
        )
        self.btn_mode_update.pack(side="left", padx=(3, 0))

        # Right utility buttons
        tools = tk.Frame(banner, bg=self.BG_NAVY)
        tools.pack(side="right")
        for txt, cmd in (
            ("🔧 工具链检测", self._on_show_toolchain_dialog),
            ("📂 上次导出目录", self._on_open_last_export),
        ):
            tk.Button(
                tools,
                text=txt,
                command=cmd,
                bg=self.BG_NAVY_PILL,
                fg="#E8F1FF",
                activebackground=self.BG_NAVY_HOVER,
                activeforeground="#FFFFFF",
                relief="flat",
                bd=0,
                cursor="hand2",
                font=(self.font_family, 8),
                padx=10,
                pady=4,
            ).pack(side="left", padx=(6, 0))

        # 2. Bottom Docked Action & Status Bar (packed before main workspace so it never clips!)
        bottom_outer = tk.Frame(self.root, bg=self.BORDER, pady=1)
        bottom_outer.pack(fill="x", side="bottom")
        bottom = tk.Frame(bottom_outer, bg=self.BG_CARD, padx=16, pady=9)
        bottom.pack(fill="x")

        bottom_left = tk.Frame(bottom, bg=self.BG_CARD)
        bottom_left.pack(side="left", fill="x", expand=True)

        self.lbl_bottom_summary = tk.Label(
            bottom_left,
            textvariable=self.var_bottom_summary,
            bg=self.BG_CARD,
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 8, "bold"),
            anchor="w",
        )
        self.lbl_bottom_summary.pack(fill="x")

        status_row = tk.Frame(bottom_left, bg=self.BG_CARD)
        status_row.pack(fill="x", pady=(3, 0))
        self.progress = ttk.Progressbar(status_row, mode="indeterminate", length=110)
        self.progress.pack(side="left", padx=(0, 8))
        self.lbl_status = tk.Label(
            status_row,
            textvariable=self.var_status,
            bg=self.BG_CARD,
            fg=self.TEXT_MUTED,
            font=(self.font_family, 8),
            anchor="w",
        )
        self.lbl_status.pack(side="left", fill="x", expand=True)

        self.btn_primary_action = self._make_primary_button(
            bottom,
            "🚀  一键导出工程",
            self._on_primary_action_click,
            font_size=10,
            padx=20,
            pady=9,
        )
        self.btn_primary_action.pack(side="right", padx=(14, 0), before=bottom_left)

        # 3. Main Two-Column Workbench Body
        viewport = tk.Frame(self.root, bg=self.BG_MAIN)
        viewport.pack(fill="both", expand=True)
        viewport.grid_propagate(False)
        viewport.columnconfigure(0, weight=1)
        viewport.rowconfigure(0, weight=1)
        canvas = tk.Canvas(viewport, highlightthickness=0, bg=self.BG_MAIN)
        canvas.grid(row=0, column=0, sticky="nsew")
        xbar = ttk.Scrollbar(viewport, orient="horizontal", command=canvas.xview)
        ybar = ttk.Scrollbar(viewport, orient="vertical", command=canvas.yview)
        canvas.configure(xscrollcommand=xbar.set, yscrollcommand=ybar.set)
        workspace = tk.Frame(canvas, bg=self.BG_MAIN, padx=12, pady=10)
        window = canvas.create_window(0, 0, anchor="nw", window=workspace)
        workspace.columnconfigure(0, weight=0, minsize=455)
        workspace.columnconfigure(1, weight=1)
        workspace.rowconfigure(0, weight=1)

        # ---- Left Column: Configuration & Output ----
        left_pane = tk.Frame(workspace, bg=self.BG_MAIN, width=465)
        left_pane.grid(row=0, column=0, sticky="nsew", padx=(0, 10))
        left_pane.grid_propagate(False)

        self._build_left_platform_card(left_pane)
        self._build_left_kconfig_card(left_pane)
        self._build_left_output_card(left_pane)

        # ---- Right Column: Live Workbench ----
        right_pane = tk.Frame(workspace, bg=self.BG_MAIN)
        right_pane.grid(row=0, column=1, sticky="nsew")

        self.notebook = ttk.Notebook(right_pane)
        self.notebook.pack(fill="both", expand=True)

        self.tab_examples = tk.Frame(self.notebook, bg=self.BG_CARD)
        self.tab_modules = tk.Frame(self.notebook, bg=self.BG_CARD)
        self.tab_autoconf = tk.Frame(self.notebook, bg=self.BG_CARD)
        self.tab_log = tk.Frame(self.notebook, bg=self.BG_CARD)
        self.tab_lab = tk.Frame(self.notebook, bg=self.BG_CARD)

        self.notebook.add(self.tab_examples, text="📦 工程示例")
        self.notebook.add(self.tab_lab, text="Buck 实验室")
        self.tab_power = tk.Frame(self.notebook, bg=self.BG_CARD)
        self.notebook.add(self.tab_power, text="多拓扑实验室")
        self.notebook.add(self.tab_modules, text="📋 已选模块")
        self.notebook.add(self.tab_autoconf, text="📄 autoconf.h")
        self.notebook.add(self.tab_log, text="🖥 构建日志")

        self._build_examples_tab(self.tab_examples)
        self._build_modules_tab(self.tab_modules)
        self._build_autoconf_tab(self.tab_autoconf)
        self._build_log_tab(self.tab_log)
        self.lab = BuckPanel(self, self.tab_lab)
        self.power = PowerPanel(self, self.tab_power)

        def resize_workspace(_event=None) -> None:
            # A small display must still expose both sets of scrollbars and actions.
            if self.notebook.select() == str(self.tab_lab):
                min_w = max(self.lab.inputs.winfo_reqwidth(), self.lab.actions.winfo_reqwidth()) + 64
                min_h = 150 + 23 * self.cell_gap
            elif self.notebook.select() == str(self.tab_power):
                min_w = max(self.power.form.winfo_reqwidth()+64, self.table_font.measure('模'*48))
                min_h = 180 + 23 * self.cell_gap
            else:
                min_w = max(455, left_pane.winfo_reqwidth() + 10) + 80 + self.table_font.measure("模" * 59)
                min_h = max(left_pane.winfo_reqheight() + 20, 300 + 17 * self.cell_gap)
            w, h = viewport.winfo_width(), viewport.winfo_height()
            # Either scrollbar can reduce the other axis enough to require both.
            need_y = h < min_h or (w < min_w and h - xbar.winfo_reqheight() < min_h)
            if need_y:
                w -= ybar.winfo_reqwidth()
                ybar.grid(row=0, column=1, sticky="ns")
            else:
                ybar.grid_remove()
            if w < min_w:
                h -= xbar.winfo_reqheight()
                xbar.grid(row=1, column=0, sticky="ew")
            else:
                xbar.grid_remove()
            width, height = max(w, min_w), max(h, min_h)
            canvas.itemconfigure(window, width=width, height=height)
            canvas.configure(scrollregion=(0, 0, width, height))

        self._style_mode_buttons()
        self._update_final_path_preview()

        def switch_workspace(_event) -> None:
            # The lab is independent of the export target and needs the full width for traces.
            if self.notebook.select() in (str(self.tab_lab), str(self.tab_power)):
                left_pane.grid_remove()
                workspace.columnconfigure(0, minsize=0)
                bottom_outer.pack_forget()
            else:
                left_pane.grid()
                workspace.columnconfigure(0, minsize=455)
                bottom_outer.pack(fill="x", side="bottom", before=viewport)
            canvas.xview_moveto(0)
            canvas.yview_moveto(0)
            resize_workspace()

        self.notebook.bind("<<NotebookTabChanged>>", switch_workspace)
        viewport.bind("<Configure>", resize_workspace)
        self.ex_tree.bind("<Map>", self._reveal_example)

    def _reveal_example(self, _event=None) -> None:
        if self.ex_tree.exists(self.selected_example_id):
            self.ex_tree.see(self.selected_example_id)

    # ---------------- Left Column Cards ----------------

    def _build_left_platform_card(self, parent: tk.Widget) -> None:
        c1 = self._make_card(parent, "1", "目标芯片与平台", "自动匹配推荐配置与工具链")
        self.lbl_plat_lock = tk.Label(
            c1, text="", bg=self.WARN_SOFT, fg=self.WARN, font=(self.font_family, 8), anchor="w", padx=6, pady=2
        )

        grid = tk.Frame(c1, bg=self.BG_CARD)
        grid.pack(fill="x")
        grid.columnconfigure(0, weight=1, uniform="plat")
        grid.columnconfigure(1, weight=1, uniform="plat")

        self.platform_buttons: dict[str, tk.Button] = {}
        plat_specs = [
            ("f2837xs", "TI F28377S (CCS)\nC28x · FPU32 · TMU0 · CLA1"),
            ("zynq7000", "Xilinx Zynq-7000 (Vitis)\nCortex-A9 裸机 CPU0 / CPU1"),
            ("cortex_m", "STM32 / Cortex-M\nG4 / F4 (M4F) · H7 (M7F)"),
            ("host", "PC 主机仿真 (CMake)\nWindows / Linux 闭环仿真"),
        ]
        for idx, (pid, label) in enumerate(plat_specs):
            r, col = divmod(idx, 2)
            btn = tk.Button(
                grid,
                text=label,
                command=lambda p=pid: self._on_platform_click(p),
                relief="solid",
                bd=1,
                cursor="hand2",
                font=(self.font_family, 8, "bold"),
                pady=6,
                padx=6,
            )
            btn.grid(row=r, column=col, sticky="ew", padx=(0 if col == 0 else 6, 0), pady=(0 if r == 0 else 6, 0))
            self.platform_buttons[pid] = btn

    def _build_left_kconfig_card(self, parent: tk.Widget) -> None:
        c2 = self._make_card(parent, "2", "Kconfig 模块配置", "干净起步 · 可按示例补齐或自由增删")

        row_cfg = tk.Frame(c2, bg=self.BG_CARD)
        row_cfg.pack(fill="x")
        self.btn_clear_cfg = self._make_secondary_button(row_cfg, "🧹 清空配置", self._on_clear_config, padx=10, pady=5)
        self.btn_clear_cfg.pack(side="left")
        self.btn_import_cfg = self._make_secondary_button(row_cfg, "📂 导入 .config", self._on_import_config, padx=10, pady=5)
        self.btn_import_cfg.pack(side="left", padx=(6, 0))
        self.btn_save_def = self._make_secondary_button(row_cfg, "💾 另存配置", self._on_save_defconfig, padx=10, pady=5)
        self.btn_save_def.pack(side="right")

        self.quick_bar = tk.Frame(c2, bg=self.BG_SUBTLE, highlightbackground="#E1E8F2", highlightthickness=1, padx=8, pady=5)
        self.quick_bar.pack(fill="x", pady=(7, 7))

        btn_row = tk.Frame(c2, bg=self.BG_CARD)
        btn_row.pack(fill="x")
        self.btn_guiconfig = self._make_primary_button(
            btn_row,
            "⚙  打开 guiconfig 自由增删模块",
            self._on_launch_guiconfig,
            font_size=9,
            padx=12,
            pady=6,
        )
        self.btn_guiconfig.pack(side="left", fill="x", expand=True)

        self.lbl_sum_warn = tk.Label(
            c2, text="", bg=self.BG_CARD, fg=self.WARN, font=(self.font_family, 8), anchor="w", wraplength=420, justify="left"
        )
        self.lbl_sum_warn.pack(fill="x", pady=(5, 0))

    def _build_left_output_card(self, parent: tk.Widget) -> None:
        self.output_card_outer = tk.Frame(parent, bg=self.BORDER, padx=1, pady=1)
        self.output_card_outer.pack(fill="both", expand=True)
        self.output_card = tk.Frame(self.output_card_outer, bg=self.BG_CARD, padx=12, pady=10)
        self.output_card.pack(fill="both", expand=True)

        hdr = tk.Frame(self.output_card, bg=self.BG_CARD)
        hdr.pack(fill="x", pady=(0, 7))
        self.lbl_step3_badge = tk.Label(
            hdr, text="3", bg=self.ACCENT, fg="#FFFFFF", font=(self.font_family, 8, "bold"), width=2, padx=3, pady=1
        )
        self.lbl_step3_badge.pack(side="left", padx=(0, 7))
        self.lbl_step3_title = tk.Label(
            hdr, text="新建工程输出设置", bg=self.BG_CARD, fg=self.TEXT_PRIMARY, font=(self.font_family, 9, "bold")
        )
        self.lbl_step3_title.pack(side="left")

        # --- Sub-panel A: Create New Project ---
        self.create_panel = tk.Frame(self.output_card, bg=self.BG_CARD)
        self.create_panel.columnconfigure(1, weight=1)

        tk.Label(self.create_panel, text="格式：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).grid(
            row=0, column=0, sticky="w", pady=3
        )
        self.combo_format = ttk.Combobox(
            self.create_panel,
            textvariable=self.var_export_format,
            values=[label for _, label in EXPORT_FORMATS],
            state="readonly",
        )
        self.combo_format.grid(row=0, column=1, columnspan=2, sticky="ew", pady=3, padx=(4, 0))

        tk.Label(self.create_panel, text="名称：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).grid(
            row=1, column=0, sticky="w", pady=3
        )
        name_wrap = tk.Frame(self.create_panel, bg=self.BG_CARD)
        name_wrap.grid(row=1, column=1, columnspan=2, sticky="ew", pady=3, padx=(4, 0))
        self.entry_project_name = ttk.Entry(name_wrap, textvariable=self.var_project_name)
        self.entry_project_name.pack(side="left", fill="x", expand=True)
        self.entry_project_name.bind("<KeyRelease>", self._on_project_name_typed)
        self.lbl_project_name_hint = tk.Label(
            name_wrap, textvariable=self.var_project_name_hint, bg=self.BG_CARD, fg=self.SUCCESS, font=(self.font_family, 8)
        )
        self.lbl_project_name_hint.pack(side="left", padx=(6, 0))

        tk.Label(self.create_panel, text="位置：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).grid(
            row=2, column=0, sticky="w", pady=3
        )
        self.entry_export_parent = ttk.Entry(self.create_panel, textvariable=self.var_export_parent)
        self.entry_export_parent.grid(row=2, column=1, sticky="ew", pady=3, padx=(4, 5))
        self.btn_browse_out = self._make_secondary_button(self.create_panel, "浏览", self._on_browse_export_dir)
        self.btn_browse_out.grid(row=2, column=2, sticky="e", pady=3)

        tk.Label(
            self.create_panel,
            textvariable=self.var_final_path_preview,
            bg=self.BG_CARD,
            fg=self.TEXT_MUTED,
            font=(self.font_family, 7),
            anchor="w",
            wraplength=410,
            justify="left",
        ).grid(row=3, column=0, columnspan=3, sticky="ew", pady=(1, 4))

        self.dynamic_frame = tk.Frame(
            self.create_panel, bg=self.BG_SUBTLE, highlightbackground="#E1E8F2", highlightthickness=1, padx=8, pady=6
        )
        self.dynamic_frame.grid(row=4, column=0, columnspan=3, sticky="ew", pady=(2, 4))

        self.chk_overwrite = ttk.Checkbutton(
            self.create_panel, text="目标目录已存在时直接覆盖（新建模式）", variable=self.var_overwrite
        )
        self.chk_overwrite.grid(row=5, column=0, columnspan=3, sticky="w", pady=(2, 0))

        # --- Sub-panel B: Lossless Update Existing Project ---
        self.update_panel = tk.Frame(self.output_card, bg=self.BG_CARD)
        self.update_panel.columnconfigure(1, weight=1)

        tk.Label(self.update_panel, text="已有工程：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).grid(
            row=0, column=0, sticky="w", pady=3
        )
        self.entry_update_dir = ttk.Entry(self.update_panel, textvariable=self.var_update_dir)
        self.entry_update_dir.grid(row=0, column=1, sticky="ew", pady=3, padx=(4, 5))
        self.btn_browse_upd = self._make_secondary_button(self.update_panel, "浏览", self._on_browse_update_dir)
        self.btn_browse_upd.grid(row=0, column=2, sticky="e", pady=3)

        upd_btn_row = tk.Frame(self.update_panel, bg=self.BG_CARD)
        upd_btn_row.grid(row=1, column=0, columnspan=3, sticky="ew", pady=(3, 6))
        self.btn_load_existing = self._make_secondary_button(
            upd_btn_row, "📂 扫描并加载该工程原 .config", self._on_load_existing_project, padx=10, pady=5
        )
        self.btn_load_existing.pack(side="left", fill="x", expand=True)

        self.upd_info_box = tk.Label(
            self.update_panel,
            text="请选择之前通过 DPCK Studio 导出的工程根目录。\n更新时只刷新 dpck/ 与构建源文件列表，绝不覆盖您的 src/ 业务代码。",
            bg=self.SUCCESS_SOFT,
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 8),
            anchor="w",
            justify="left",
            wraplength=410,
            padx=9,
            pady=7,
            highlightbackground="#B7E4C7",
            highlightthickness=1,
        )
        self.upd_info_box.grid(row=2, column=0, columnspan=3, sticky="ew", pady=(0, 6))

        self.chk_update_verify = ttk.Checkbutton(
            self.update_panel,
            text="无损更新完成后调用本机工具链执行试编译验证",
            variable=self.var_update_verify,
        )
        self.chk_update_verify.grid(row=3, column=0, columnspan=3, sticky="w")

        self.create_panel.pack(fill="both", expand=True)

    # ---------------- Right Workbench Tabs ----------------

    def _build_examples_tab(self, parent: tk.Widget) -> None:
        wrap = tk.Frame(parent, bg=self.BG_CARD, padx=12, pady=10)
        wrap.pack(fill="both", expand=True)

        # Top filter bar: Search + Pure library checkbox
        top_bar = tk.Frame(wrap, bg=self.BG_CARD)
        top_bar.pack(fill="x", pady=(0, 6))
        tk.Label(top_bar, text="搜索拓扑：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).pack(side="left")
        ttk.Entry(top_bar, textvariable=self.var_ex_search, width=26).pack(side="left", padx=(4, 12))
        self.chk_pure_lib = ttk.Checkbutton(
            top_bar,
            text="仅导出裁剪算法库（不生成示例主程序）",
            variable=self.var_pure_lib_only,
            command=self._on_pure_lib_toggled,
        )
        self.chk_pure_lib.pack(side="right")

        # Category filter chips (2 crisp balanced rows so nothing ever clips at min width)
        chip_wrap = tk.Frame(wrap, bg=self.BG_CARD)
        chip_wrap.pack(fill="x", pady=(0, 8))
        chip_row1 = tk.Frame(chip_wrap, bg=self.BG_CARD)
        chip_row1.pack(fill="x", pady=(0, 3))
        chip_row2 = tk.Frame(chip_wrap, bg=self.BG_CARD)
        chip_row2.pack(fill="x")
        self.cat_buttons: dict[str, tk.Button] = {}
        for idx, cat in enumerate(EXAMPLE_CATEGORIES):
            row_parent = chip_row1 if idx < 5 else chip_row2
            btn = tk.Button(
                row_parent,
                text=cat,
                command=lambda c=cat: self._on_select_category(c),
                relief="flat",
                bd=0,
                cursor="hand2",
                font=(self.font_family, 8),
                padx=8,
                pady=3,
            )
            btn.pack(side="left", padx=(0, 5))
            self.cat_buttons[cat] = btn

        # Split pane: Left Example Tree + Right Full-Layer Dependency Detail Card
        split = tk.Frame(wrap, bg=self.BG_CARD)
        split.pack(fill="both", expand=True)
        split.grid_propagate(False)
        split.columnconfigure(0, weight=43, uniform="ex")
        split.columnconfigure(1, weight=57, uniform="ex")
        split.rowconfigure(0, weight=1)

        list_wrap = tk.Frame(split, bg=self.BORDER, padx=1, pady=1)
        list_wrap.grid(row=0, column=0, sticky="nsew", padx=(0, 10))
        list_inner = tk.Frame(list_wrap, bg="#FFFFFF")
        list_inner.pack(fill="both", expand=True)

        self.ex_tree = ttk.Treeview(list_inner, columns=("cat", "name"), show="headings", selectmode="browse")
        self.ex_tree.heading("cat", text="分类", anchor="w")
        self.ex_tree.heading("name", text="可选框架示例（点击查看全层依赖）", anchor="w")
        self.ex_tree.column("cat", anchor="w")
        self.ex_tree.column("name", anchor="w")
        self.ex_tree.tag_configure("odd", background="#F8FAFD")
        self.ex_tree.tag_configure("even", background="#FFFFFF")
        self.ex_tree.tag_configure("board", background="#EFF6FF", foreground="#1E3A8A")
        self._mount_table(self.ex_tree)

        self.ex_tree.bind("<<TreeviewSelect>>", self._on_example_tree_select)

        # Right Detail Card with Full-Layer Dependency Tree
        detail_outer = tk.Frame(split, bg=self.BORDER, padx=1, pady=1)
        detail_outer.grid(row=0, column=1, sticky="nsew")
        detail = tk.Frame(detail_outer, bg=self.BG_SUBTLE, padx=12, pady=10)
        detail.pack(fill="both", expand=True)

        self.lbl_ex_title = tk.Label(
            detail,
            text="请选择一个工程示例",
            bg=self.BG_SUBTLE,
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 10, "bold"),
            anchor="w",
            wraplength=330,
            justify="left",
        )
        self.lbl_ex_title.pack(fill="x")

        self.lbl_ex_meta = tk.Label(
            detail,
            text="",
            bg=self.BG_SUBTLE,
            fg=self.ACCENT,
            font=(self.font_family, 8, "bold"),
            anchor="w",
            pady=3,
        )
        self.lbl_ex_meta.pack(fill="x")

        self.lbl_ex_desc = tk.Label(
            detail,
            text="",
            bg=self.BG_SUBTLE,
            fg=self.TEXT_MUTED,
            font=(self.font_family, 8),
            anchor="w",
            wraplength=330,
            justify="left",
        )
        self.lbl_ex_desc.pack(fill="x", pady=(1, 8))

        dep_hdr = tk.Frame(detail, bg=self.BG_SUBTLE)
        dep_hdr.pack(fill="x")
        tk.Label(
            dep_hdr,
            text="全层依赖树（L3 → L2 → L1 自动递归解析）",
            bg=self.BG_SUBTLE,
            fg=self.TEXT_PRIMARY,
            font=(self.font_family, 8, "bold"),
            anchor="w",
        ).pack(side="left")

        dep_wrap = tk.Frame(detail, bg=self.BORDER, padx=1, pady=1)
        dep_inner = tk.Frame(dep_wrap, bg="#FFFFFF")
        dep_inner.pack(fill="both", expand=True)

        self.dep_tree = ttk.Treeview(dep_inner, columns=("status", "note"), show="tree headings", selectmode="none")
        self.dep_tree.heading("#0", text="层级 / 模块符号", anchor="w")
        self.dep_tree.heading("status", text="状态", anchor="w")
        self.dep_tree.heading("note", text="来源与说明", anchor="w")
        self.dep_tree.column("status", anchor="w")
        self.dep_tree.column("note", anchor="w")
        self.dep_tree.tag_configure("group", background="#F1F5F9", foreground=self.TEXT_PRIMARY, font=(self.font_family, 8, "bold"))
        self.dep_tree.tag_configure("ok", background="#FFFFFF", foreground=self.SUCCESS)
        self.dep_tree.tag_configure("miss", background="#FFFBEB", foreground=self.WARN)
        self._mount_table(self.dep_tree)

        self.lbl_ex_dep_summary = tk.Label(
            detail,
            text="",
            bg=self.BG_SUBTLE,
            fg=self.SUCCESS,
            font=(self.font_family, 8, "bold"),
            anchor="w",
            wraplength=330,
            justify="left",
        )

        self.btn_clean_apply_deps = self._make_primary_button(
            detail,
            "✨  仅按此示例配置（清冗余 + 补齐全部依赖）",
            self._on_clean_apply_example_deps,
            font_size=9,
            pady=6,
        )

        self.btn_autofill_deps = self._make_secondary_button(
            detail,
            "➕  补齐缺失依赖（保留当前已选附加模块）",
            self._on_autofill_example_deps,
            pady=5,
        )
        self.btn_autofill_deps.pack(side="bottom", fill="x")
        self.btn_clean_apply_deps.pack(side="bottom", fill="x", pady=(0, 5))
        self.lbl_ex_dep_summary.pack(side="bottom", fill="x", pady=(0, 6))
        dep_wrap.pack(fill="both", expand=True, pady=(4, 8))
        detail.bind("<Configure>", self._wrap_detail)
        self._style_category_buttons()

    def _wrap_detail(self, event: tk.Event) -> None:
        width = max(100, event.width - 32)
        for label in (self.lbl_ex_title, self.lbl_ex_meta, self.lbl_ex_desc, self.lbl_ex_dep_summary):
            if label.winfo_pixels(label.cget("wraplength")) != width:
                label.configure(wraplength=width, justify="left")

    def _build_modules_tab(self, parent: tk.Widget) -> None:
        # Properly apply padding via .pack() (NEVER tuple pady on tk.Frame constructor!)
        wrap = tk.Frame(parent, bg=self.BG_CARD)
        wrap.pack(fill="both", expand=True, padx=12, pady=10)

        top = tk.Frame(wrap, bg=self.BG_CARD)
        top.pack(fill="x", pady=(0, 8))
        tk.Label(top, text="搜索：", bg=self.BG_CARD, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).pack(side="left")
        ttk.Entry(top, textvariable=self.var_mod_search, width=24).pack(side="left", padx=(4, 10))
        for lyr in ("全部", "L1", "L2", "L3", "CLA"):
            ttk.Radiobutton(top, text=lyr, value=lyr, variable=self.var_mod_layer).pack(side="left", padx=3)
        self._make_secondary_button(top, "📋 复制 #include", self._on_copy_includes).pack(side="right")

        tree_outer = tk.Frame(wrap, bg=self.BORDER, padx=1, pady=1)
        tree_outer.pack(fill="both", expand=True)
        tree_inner = tk.Frame(tree_outer, bg="#FFFFFF")
        tree_inner.pack(fill="both", expand=True)

        cols = ("layer", "symbol", "dtype", "header", "brief")
        self.mod_tree = ttk.Treeview(tree_inner, columns=cols, show="headings")
        self.mod_tree.heading("layer", text="层级")
        self.mod_tree.heading("symbol", text="Kconfig 符号")
        self.mod_tree.heading("dtype", text="精度")
        self.mod_tree.heading("header", text="头文件")
        self.mod_tree.heading("brief", text="功能说明")
        self.mod_tree.column("layer", anchor="center")
        self.mod_tree.column("symbol", anchor="w")
        self.mod_tree.column("dtype", anchor="center")
        self.mod_tree.column("header", anchor="w")
        self.mod_tree.column("brief", anchor="w")
        self.mod_tree.tag_configure("odd", background="#F8FAFD")
        self.mod_tree.tag_configure("even", background="#FFFFFF")

        self._mount_table(self.mod_tree)

    def _build_autoconf_tab(self, parent: tk.Widget) -> None:
        wrap = tk.Frame(parent, bg=self.BG_CARD)
        wrap.pack(fill="both", expand=True, padx=12, pady=10)

        top = tk.Frame(wrap, bg=self.BG_CARD)
        top.pack(fill="x", pady=(0, 6))
        self.lbl_autoconf_meta = tk.Label(
            top, text="generated/L0/core/dpc_autoconf.h（随 Kconfig 修改实时同步）", bg=self.BG_CARD, fg=self.TEXT_MUTED, font=(self.font_family, 8)
        )
        self.lbl_autoconf_meta.pack(side="left")
        self._make_secondary_button(top, "📋 复制头文件内容", self._on_copy_autoconf).pack(side="right")

        self.txt_autoconf = scrolledtext.ScrolledText(
            wrap,
            font=("Consolas", 9),
            bg="#F8FAFC",
            fg=self.TEXT_PRIMARY,
            relief="solid",
            bd=1,
            state="disabled",
        )
        self.txt_autoconf.pack(fill="both", expand=True)

    def _build_log_tab(self, parent: tk.Widget) -> None:
        wrap = tk.Frame(parent, bg=self.BG_CARD)
        wrap.pack(fill="both", expand=True, padx=12, pady=10)

        top = tk.Frame(wrap, bg=self.BG_CARD)
        top.pack(fill="x", pady=(0, 6))
        tk.Label(top, text="导出 / 无损更新 / 编译器试编输出日志", bg=self.BG_CARD, fg=self.TEXT_MUTED, font=(self.font_family, 8)).pack(
            side="left"
        )
        self._make_secondary_button(top, "清空日志", self._on_clear_log).pack(side="right")

        self.log_text = scrolledtext.ScrolledText(
            wrap,
            font=("Consolas", 9),
            bg="#111827",
            fg="#E5EDF7",
            insertbackground="#FFFFFF",
            relief="flat",
            state="disabled",
        )
        self.log_text.pack(fill="both", expand=True)

    # ---------------- Mode Switching & Styling ----------------

    def _style_mode_buttons(self) -> None:
        if self.mode == "create":
            self.btn_mode_create.configure(bg="#FFFFFF", fg=self.BG_NAVY)
            self.btn_mode_update.configure(bg="#0A1930", fg="#AFC9EE")
        else:
            self.btn_mode_create.configure(bg="#0A1930", fg="#AFC9EE")
            self.btn_mode_update.configure(bg="#FFFFFF", fg=self.SUCCESS)

    def _switch_mode(self, new_mode: str) -> None:
        if self.busy or new_mode == self.mode:
            return
        self.mode = new_mode
        self._style_mode_buttons()
        if new_mode == "create":
            self.loaded_existing = None
            self.lbl_plat_lock.pack_forget()
            self.update_panel.pack_forget()
            self.create_panel.pack(fill="both", expand=True)
            self.lbl_step3_badge.configure(bg=self.ACCENT)
            self.lbl_step3_title.configure(text="新建工程输出设置")
            self.btn_primary_action.configure(
                text="🚀  一键导出工程", bg=self.ACCENT, activebackground=self.ACCENT_HOVER
            )
            self._style_platform_buttons(self.var_platform.get())
            self.notebook.select(self.tab_examples)
            self.var_status.set("新建模式：选择目标平台、裁剪模块与示例模板，点击右下角「一键导出工程」。")
        else:
            self.create_panel.pack_forget()
            self.update_panel.pack(fill="both", expand=True)
            self.lbl_step3_badge.configure(bg=self.SUCCESS)
            self.lbl_step3_title.configure(text="无损更新已有工程（保留用户代码）")
            self.btn_primary_action.configure(
                text="🔄  无损更新工程", bg=self.SUCCESS, activebackground=self.SUCCESS_HOVER
            )
            self.notebook.select(self.tab_modules)
            if self.var_update_dir.get().strip():
                self._try_inspect_update_dir(auto_load=True)
            else:
                self.var_status.set("更新模式：请选择之前导出的工程目录，自动回读 .config 后修改并无损更新。")
        self._update_bottom_preview()

    def _style_platform_buttons(self, active_platform: str) -> None:
        locked = self.mode == "update" and self.loaded_existing is not None
        for pid, btn in self.platform_buttons.items():
            if pid == active_platform:
                btn.configure(
                    bg=self.ACCENT_SOFT,
                    fg=self.ACCENT,
                    highlightbackground=self.ACCENT,
                    bd=2,
                    state="normal",
                )
            else:
                btn.configure(
                    bg="#F6F8FB",
                    fg=self.TEXT_MUTED if locked else self.TEXT_PRIMARY,
                    highlightbackground=self.BORDER,
                    bd=1,
                    state="disabled" if locked else "normal",
                )

    def _style_category_buttons(self) -> None:
        active = self.var_ex_category.get()
        for cat, btn in self.cat_buttons.items():
            if cat == active:
                btn.configure(bg=self.ACCENT, fg="#FFFFFF", activebackground=self.ACCENT_HOVER, activeforeground="#FFFFFF")
            else:
                btn.configure(bg="#EDF2F8", fg=self.TEXT_PRIMARY, activebackground="#DCE6F2", activeforeground=self.TEXT_PRIMARY)

    # ---------------- Platform & Summary Sync ----------------

    def _select_platform(self, platform: str, *, load_default: bool) -> None:
        self.var_platform.set(platform)
        self._style_platform_buttons(platform)

        if load_default:
            summary = self.session.reset_to_clean_platform(platform)
            self._apply_summary(summary)
            self._append_log(f"已初始化干净基线：{summary.platform_label}（0 模块，SHA256={summary.config_hash[:12]}）")

        if not self._custom_project_name:
            self.var_project_name.set(DEFAULT_PROJECT_NAMES.get(platform, "dpck_app"))

        default_fmt = DEFAULT_EXPORT_FOR_PLATFORM.get(platform, "generic")
        self.var_export_format.set(EXPORT_LABEL_BY_KIND[default_fmt])
        self._refresh_dynamic_options()
        self._update_bottom_preview()

    def _load_config_into_session(self, path: Path) -> None:
        try:
            summary = self.session.load_config_file(path)
        except Exception as exc:
            messagebox.showerror("加载配置失败", f"无法加载配置文件：\n{path}\n\n原因：{exc}")
            return
        self._apply_summary(summary)
        self._append_log(f"已加载配置：{path} -> {summary.platform_label} (SHA256={summary.config_hash[:12]})")

    def _update_bottom_preview(self) -> None:
        summary = self.session.summary
        if summary is None:
            return
        prec = "f32+f64" if summary.enable_f64 else "f32"
        c = summary.layer_counts
        if self.mode == "update" and self.loaded_existing is not None:
            target_desc = f"待更新：{self.loaded_existing.project_name}"
        elif self._current_export_kind() == "generic" or self.var_pure_lib_only.get():
            target_desc = "待导出：仅裁剪算法库（无示例主程序）"
        else:
            ex = self._selected_example()
            target_desc = f"待导出：{ex.name}" if ex is not None else "待导出：未选择示例"
        self.var_bottom_summary.set(
            f"{target_desc}  |  {summary.platform_label} ({summary.trig_backend}/{prec})  ·  "
            f"L3:{c.get('L3', 0)}  L2:{c.get('L2', 0)}  L1:{c.get('L1', 0)}  CLA:{c.get('CLA', 0)}  ·  "
            f"{len(summary.cpu_sources)} 个 .c  [#{summary.config_hash[:8]}]"
        )

    def _apply_summary(self, summary: ConfigSummary) -> None:
        if summary.platform != self.var_platform.get():
            self.var_platform.set(summary.platform)
            self._style_platform_buttons(summary.platform)
            if not self._custom_project_name:
                self.var_project_name.set(DEFAULT_PROJECT_NAMES.get(summary.platform, "dpck_app"))
            default_fmt = DEFAULT_EXPORT_FOR_PLATFORM.get(summary.platform, "generic")
            self.var_export_format.set(EXPORT_LABEL_BY_KIND[default_fmt])
            self._refresh_dynamic_options()

        total_mods = len(summary.enabled_modules)
        if summary.warnings:
            self.lbl_sum_warn.configure(text="⚠ " + "；".join(summary.warnings), fg=self.WARN)
        elif total_mods == 0:
            self.lbl_sum_warn.configure(
                text="○ 当前为干净空配置（0 模块）：请在右侧选示例点「仅按此示例配置」，或点上方 guiconfig 自由勾选。",
                fg=self.TEXT_MUTED,
            )
        else:
            self.lbl_sum_warn.configure(
                text=f"✓ 已选 {total_mods} 个模块（{len(summary.cpu_sources)} CPU + {len(summary.cla_sources)} CLA 源文件）",
                fg=self.SUCCESS,
            )

        self._rebuild_quick_bar(summary)
        self._refresh_examples_tab()
        self._refresh_modules_tab()
        self._refresh_autoconf_tab(summary)
        self._update_bottom_preview()

    def _rebuild_quick_bar(self, summary: ConfigSummary) -> None:
        self._syncing_quick = True
        try:
            for child in self.quick_bar.winfo_children():
                child.destroy()

            tk.Label(
                self.quick_bar,
                text="快捷开关：",
                bg=self.BG_SUBTLE,
                fg=self.TEXT_PRIMARY,
                font=(self.font_family, 8, "bold"),
            ).pack(side="left", padx=(0, 6))

            self.var_quick_f64.set(summary.enable_f64)
            tk.Checkbutton(
                self.quick_bar,
                text="f64",
                variable=self.var_quick_f64,
                command=self._on_quick_toggle_f64,
                bg=self.BG_SUBTLE,
                activebackground=self.BG_SUBTLE,
                font=(self.font_family, 8),
            ).pack(side="left", padx=(0, 6))

            if summary.platform != "host":
                self.var_quick_ramfunc.set(summary.ramfunc_enabled)
                tk.Checkbutton(
                    self.quick_bar,
                    text="RAMFUNC",
                    variable=self.var_quick_ramfunc,
                    command=self._on_quick_toggle_ramfunc,
                    bg=self.BG_SUBTLE,
                    activebackground=self.BG_SUBTLE,
                    font=(self.font_family, 8),
                ).pack(side="left", padx=(0, 6))

            if summary.platform == "cortex_m":
                cur_sym = (
                    "CORTEX_M_M7F_DP"
                    if summary.cortex_m_core == "M7F_DP"
                    else ("CORTEX_M_M7F_SP" if summary.cortex_m_core == "M7F_SP" else "CORTEX_M_M4F")
                )
                self.var_quick_cm_core.set(CORTEX_M_LABEL_BY_SYM[cur_sym])
                cmb = ttk.Combobox(
                    self.quick_bar,
                    textvariable=self.var_quick_cm_core,
                    values=[lbl for _, lbl in CORTEX_M_CORE_OPTIONS],
                    state="readonly",
                    width=21,
                )
                cmb.pack(side="left", padx=(4, 0))
                cmb.bind("<<ComboboxSelected>>", self._on_quick_cm_core)
            elif summary.platform == "f2837xs":
                self.var_quick_cla.set(summary.enable_cla)
                tk.Checkbutton(
                    self.quick_bar,
                    text="CLA1 协处理器",
                    variable=self.var_quick_cla,
                    command=self._on_quick_toggle_cla,
                    bg=self.BG_SUBTLE,
                    activebackground=self.BG_SUBTLE,
                    font=(self.font_family, 8),
                ).pack(side="left")
            elif summary.platform == "zynq7000":
                self.var_quick_zynq_core.set(summary.zynq_core or "CPU0")
                for core in ("CPU0", "CPU1"):
                    tk.Radiobutton(
                        self.quick_bar,
                        text=core,
                        value=core,
                        variable=self.var_quick_zynq_core,
                        command=self._on_quick_zynq_core,
                        bg=self.BG_SUBTLE,
                        activebackground=self.BG_SUBTLE,
                        font=(self.font_family, 8),
                    ).pack(side="left", padx=(2, 0))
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
        self._append_log(f"配置已更新：{overrides} -> SHA256={summary.config_hash[:12]}")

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

    # ---------------- Right Tabs Refresh Logic ----------------

    def _refresh_examples_tab(self) -> None:
        summary = self.session.summary
        platform = summary.platform if summary is not None else self.var_platform.get()
        self.current_examples = list_examples_for_platform(platform)
        self.notebook.tab(self.tab_examples, text=f"📦 工程示例 ({len(self.current_examples)})")
        if self.selected_example_id not in {e.id for e in self.current_examples} and self.current_examples:
            self.selected_example_id = self.current_examples[0].id
        self._populate_example_tree()

    def _populate_example_tree(self) -> None:
        self._syncing_example_list = True
        try:
            cat = self.var_ex_category.get()
            q = self.var_ex_search.get().strip().lower()
            self.ex_tree.delete(*self.ex_tree.get_children())
            self.filtered_examples = []
            for entry in self.current_examples:
                if cat != "全部" and entry.category != cat:
                    continue
                hay = f"{entry.id} {entry.name} {entry.category} {entry.description} {' '.join(entry.required_symbols)}".lower()
                if q and q not in hay:
                    continue
                self.filtered_examples.append(entry)
                if entry.is_board_ready:
                    tag = "board"
                else:
                    tag = "odd" if len(self.filtered_examples) % 2 else "even"
                self.ex_tree.insert("", "end", iid=entry.id, values=(entry.category, entry.name), tags=(tag,))

            self._fit_table(self.ex_tree)
            if self.selected_example_id in {e.id for e in self.filtered_examples}:
                self.ex_tree.selection_set(self.selected_example_id)
                self.ex_tree.see(self.selected_example_id)
            elif self.filtered_examples:
                first_id = self.filtered_examples[0].id
                self.selected_example_id = first_id
                self.ex_tree.selection_set(first_id)
        finally:
            self._syncing_example_list = False
        self._refresh_example_detail()

    def _selected_example(self) -> ExampleEntry | None:
        if self.var_pure_lib_only.get() or self._current_export_kind() == "generic":
            return None
        for entry in self.current_examples:
            if entry.id == self.selected_example_id:
                return entry
        return self.current_examples[0] if self.current_examples else None

    def _refresh_example_detail(self) -> None:
        self.dep_tree.delete(*self.dep_tree.get_children())

        if self._current_export_kind() == "generic" or self.var_pure_lib_only.get():
            self.lbl_ex_title.configure(text="仅导出裁剪算法库（无示例主程序）")
            self.lbl_ex_meta.configure(text="纯库模式 · 按当前 Kconfig 配置导出")
            self.lbl_ex_desc.configure(
                text="仅导出当前 Kconfig 选中的头文件、源文件、dpc_autoconf.h 与构建清单，适合直接集成进已有固件工程。"
            )
            self.dep_tree.insert("", "end", text="纯库模式", values=("✓ 就绪", "无额外示例依赖"), tags=("ok",))
            self.lbl_ex_dep_summary.configure(text="✓ 已就绪（自由通过 guiconfig 勾选所需模块）", fg=self.SUCCESS)
            self.btn_clean_apply_deps.configure(state="disabled")
            self.btn_autofill_deps.configure(state="disabled")
            self._fit_table(self.dep_tree)
            self._update_bottom_preview()
            return

        example = self._selected_example()
        if example is None:
            self.lbl_ex_title.configure(text="没有匹配的示例")
            self.lbl_ex_meta.configure(text="")
            self.lbl_ex_desc.configure(text="请尝试清空搜索关键词或切换到「全部」分类。")
            self.lbl_ex_dep_summary.configure(text="")
            self.btn_clean_apply_deps.configure(state="disabled")
            self.btn_autofill_deps.configure(state="disabled")
            self._fit_table(self.dep_tree)
            self._update_bottom_preview()
            return

        self.lbl_ex_title.configure(text=example.name)
        plats = " · ".join(example.platforms)
        src_tag = example.board_source or example.app_source or example.host_source or ""
        self.lbl_ex_meta.configure(text=f"源码: {src_tag}  |  支持: {plats}")
        self.lbl_ex_desc.configure(text=example.description)

        summary = self.session.summary
        tree = resolve_full_dependency_tree(example, summary)
        all_nodes = [n for lyr in ("L3", "L2", "L1", "CLA") for n in tree.get(lyr, [])]

        if not all_nodes:
            self.dep_tree.insert(
                "", "end", text="零强制模块依赖", values=("✓ 兼容", "适用于任意 Kconfig 裁剪组合"), tags=("ok",)
            )
            self.lbl_ex_dep_summary.configure(text="✓ 零强制依赖，可直接导出或在 guiconfig 中按需添加模块", fg=self.SUCCESS)
            self.btn_clean_apply_deps.configure(state="normal")
            self.btn_autofill_deps.configure(state="disabled")
            self._fit_table(self.dep_tree)
            self._update_bottom_preview()
            return

        total_cnt = 0
        miss_cnt = 0
        layer_parts: list[str] = []
        for lyr in ("L3", "L2", "L1", "CLA"):
            nodes = tree.get(lyr, [])
            if not nodes:
                continue
            ok_in_layer = sum(1 for n in nodes if n.enabled)
            total_cnt += len(nodes)
            miss_cnt += len(nodes) - ok_in_layer
            layer_parts.append(f"{lyr}:{len(nodes)}")
            grp_id = self.dep_tree.insert(
                "",
                "end",
                text=f"{DEP_LAYER_TITLES.get(lyr, lyr)} ({ok_in_layer}/{len(nodes)})",
                values=("✓ 齐备" if ok_in_layer == len(nodes) else f"缺 {len(nodes) - ok_in_layer}", ""),
                open=True,
                tags=("group",),
            )
            for node in nodes:
                st_txt = "✓ 已启用" if node.enabled else "○ 缺失"
                if node.direct:
                    src_note = "直接需求"
                else:
                    src_note = "由 " + ",".join(node.required_by[:2]) + " 依赖"
                note_txt = f"{src_note} · {node.brief}" if node.brief else src_note
                self.dep_tree.insert(
                    grp_id,
                    "end",
                    text=node.symbol,
                    values=(st_txt, note_txt),
                    tags=("ok" if node.enabled else "miss",),
                )

        self._fit_table(self.dep_tree)
        # Count extra user modules beyond this example's closure
        req_set = {n.symbol for n in all_nodes}
        extra_cnt = (
            sum(1 for m in summary.enabled_modules if m.symbol not in req_set)
            if summary is not None
            else 0
        )

        if miss_cnt == 0:
            extra_hint = f"（另含您额外选中的 {extra_cnt} 个模块）" if extra_cnt else "（纯净零冗余）"
            self.lbl_ex_dep_summary.configure(
                text=f"✓ 全层 {total_cnt} 项依赖已齐备（{' · '.join(layer_parts)}）{extra_hint}",
                fg=self.SUCCESS,
            )
            self.btn_clean_apply_deps.configure(state="normal" if extra_cnt > 0 else "disabled")
            self.btn_autofill_deps.configure(state="disabled")
        else:
            self.lbl_ex_dep_summary.configure(
                text=f"⚠ 全层共 {total_cnt} 项依赖（{' · '.join(layer_parts)}），当前缺失 {miss_cnt} 项：",
                fg=self.WARN,
            )
            self.btn_clean_apply_deps.configure(state="normal")
            self.btn_autofill_deps.configure(state="normal")
        self._update_bottom_preview()

    def _refresh_modules_tab(self) -> None:
        summary = self.session.summary
        if summary is None:
            return
        self.notebook.tab(self.tab_modules, text=f"📋 已选模块 ({len(summary.enabled_modules)})")
        q = self.var_mod_search.get().strip().lower()
        lyr_filter = self.var_mod_layer.get()
        self.mod_tree.delete(*self.mod_tree.get_children())
        row_idx = 0
        for mod in summary.enabled_modules:
            if lyr_filter != "全部" and mod.layer != lyr_filter:
                continue
            hay = f"{mod.symbol} {mod.header} {mod.brief} {mod.category}".lower()
            if q and q not in hay:
                continue
            row_idx += 1
            tag = "odd" if row_idx % 2 else "even"
            self.mod_tree.insert("", "end", values=(mod.layer, mod.symbol, mod.dtype, mod.header, mod.brief), tags=(tag,))

        self._fit_table(self.mod_tree)

    def _refresh_autoconf_tab(self, summary: ConfigSummary) -> None:
        self.lbl_autoconf_meta.configure(
            text=f"generated/L0/core/dpc_autoconf.h  |  SHA-256: {summary.config_hash[:16]}..."
        )
        text = self.session.read_autoconf_text()
        self.txt_autoconf.configure(state="normal")
        self.txt_autoconf.delete("1.0", "end")
        self.txt_autoconf.insert("1.0", text)
        self.txt_autoconf.configure(state="disabled")

    # ---------------- Export Dynamic Options ----------------

    def _current_export_kind(self) -> str:
        return EXPORT_KIND_BY_LABEL.get(self.var_export_format.get(), "generic")

    def _on_export_format_changed(self) -> None:
        self._update_final_path_preview()
        self._refresh_dynamic_options()
        self._refresh_example_detail()

    def _refresh_dynamic_options(self) -> None:
        for child in self.dynamic_frame.winfo_children():
            child.destroy()

        kind = self._current_export_kind()
        self.dynamic_frame.columnconfigure(1, weight=1)

        summary = self.session.summary
        mismatch = ""
        if summary is not None:
            if kind == "ccs" and summary.platform != "f2837xs":
                mismatch = f"⚠ 当前配置为「{summary.platform_label}」，导出 CCS 需选 TI F28377S。"
            elif kind in ("vitis_ws", "vitis_portable") and summary.platform != "zynq7000":
                mismatch = f"⚠ 当前配置为「{summary.platform_label}」，导出 Vitis 需选 Zynq-7000。"
            elif kind == "stm32_cmake" and summary.platform != "cortex_m":
                mismatch = f"⚠ 当前配置为「{summary.platform_label}」，导出 STM32 需选 Cortex-M。"
            elif kind == "host_cmake" and summary.platform != "host":
                mismatch = f"⚠ 当前配置为「{summary.platform_label}」，导出 PC CMake 需选 PC 主机。"

        if mismatch:
            tk.Label(
                self.dynamic_frame,
                text=mismatch,
                bg=self.WARN_SOFT,
                fg=self.WARN,
                font=(self.font_family, 8, "bold"),
                anchor="w",
                wraplength=390,
                justify="left",
            ).grid(row=99, column=0, columnspan=3, sticky="ew", pady=(4, 0))

        if kind == "generic":
            tk.Label(
                self.dynamic_frame,
                text="仅导出裁剪后的 include/（含 dpc_autoconf.h）、src/、port/ 与清单。",
                bg=self.BG_SUBTLE,
                fg=self.TEXT_MUTED,
                font=(self.font_family, 8),
                anchor="w",
                wraplength=390,
                justify="left",
            ).grid(row=0, column=0, columnspan=3, sticky="w")
            return

        if kind == "ccs":
            ttk.Checkbutton(
                self.dynamic_frame,
                text="导出后调用 TI cl2000 隔离试编译验证",
                variable=self.var_ccs_verify,
                style="Subtle.TCheckbutton",
            ).grid(row=0, column=0, columnspan=3, sticky="w", pady=(0, 3))
            tk.Label(self.dynamic_frame, text="CGT：", bg=self.BG_SUBTLE, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).grid(
                row=1, column=0, sticky="w"
            )
            ttk.Entry(self.dynamic_frame, textvariable=self.var_ti_cgt).grid(row=1, column=1, sticky="ew", padx=(4, 4))
            self._make_secondary_button(self.dynamic_frame, "浏览", self._on_browse_ti_cgt).grid(row=1, column=2, sticky="e")

        elif kind == "vitis_ws":
            tk.Label(self.dynamic_frame, text=".xsa：", bg=self.BG_SUBTLE, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).grid(
                row=0, column=0, sticky="w", pady=2
            )
            ttk.Entry(self.dynamic_frame, textvariable=self.var_xsa_path).grid(row=0, column=1, sticky="ew", padx=(4, 4), pady=2)
            self._make_secondary_button(self.dynamic_frame, "选择", self._on_browse_xsa).grid(row=0, column=2, sticky="e", pady=2)

            tk.Label(self.dynamic_frame, text="xsct：", bg=self.BG_SUBTLE, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).grid(
                row=1, column=0, sticky="w", pady=2
            )
            ttk.Entry(self.dynamic_frame, textvariable=self.var_xsct_path).grid(row=1, column=1, sticky="ew", padx=(4, 4), pady=2)
            self._make_secondary_button(self.dynamic_frame, "浏览", self._on_browse_xsct).grid(row=1, column=2, sticky="e", pady=2)

            ttk.Checkbutton(
                self.dynamic_frame,
                text="建工后自动编译生成 ELF",
                variable=self.var_vitis_auto_build,
                style="Subtle.TCheckbutton",
            ).grid(row=2, column=0, columnspan=3, sticky="w", pady=(2, 0))

        elif kind == "vitis_portable":
            tk.Label(
                self.dynamic_frame,
                text="无需本机安装 Vitis：包含 src/dpck、示例 main.c、Tcl 与双击建工脚本。",
                bg=self.BG_SUBTLE,
                fg=self.TEXT_MUTED,
                font=(self.font_family, 8),
                wraplength=390,
                justify="left",
                anchor="w",
            ).grid(row=0, column=0, columnspan=3, sticky="w")

        elif kind == "stm32_cmake":
            ttk.Checkbutton(
                self.dynamic_frame,
                text="导出后用 arm-none-eabi-gcc 交叉试编译验证",
                variable=self.var_stm32_verify,
                style="Subtle.TCheckbutton",
            ).grid(row=0, column=0, columnspan=3, sticky="w", pady=(0, 3))
            tk.Label(self.dynamic_frame, text="GCC：", bg=self.BG_SUBTLE, fg=self.TEXT_PRIMARY, font=(self.font_family, 8)).grid(
                row=1, column=0, sticky="w"
            )
            ttk.Entry(self.dynamic_frame, textvariable=self.var_arm_gcc).grid(row=1, column=1, sticky="ew", padx=(4, 4))
            self._make_secondary_button(self.dynamic_frame, "浏览", self._on_browse_arm_gcc).grid(row=1, column=2, sticky="e")

        elif kind == "host_cmake":
            cmake_found = detect_cmake() is not None
            ttk.Checkbutton(
                self.dynamic_frame,
                text="导出后自动 CMake 试编译并运行验证" + ("（已检测到 CMake）" if cmake_found else "（未检测到 CMake）"),
                variable=self.var_host_verify,
                style="Subtle.TCheckbutton",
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
        self.var_final_path_preview.set(f"输出目录：{preview}")

    # ---------------- Busy State & Logging ----------------

    def _set_busy(self, busy: bool, status_msg: str) -> None:
        self.busy = busy
        state = "disabled" if busy else "normal"
        ro = "disabled" if busy else "readonly"

        for btn in self.platform_buttons.values():
            btn.configure(state="disabled" if busy else "normal")
        if not busy:
            self._style_platform_buttons(self.var_platform.get())

        self.combo_format.configure(state=ro)
        for widget in (
            self.btn_mode_create,
            self.btn_mode_update,
            self.btn_clear_cfg,
            self.btn_import_cfg,
            self.btn_guiconfig,
            self.btn_save_def,
            self.btn_browse_out,
            self.btn_browse_upd,
            self.btn_load_existing,
            self.btn_primary_action,
            self.entry_project_name,
            self.entry_export_parent,
            self.entry_update_dir,
        ):
            widget.configure(state=state)
        if busy:
            self.btn_clean_apply_deps.configure(state="disabled")
            self.btn_autofill_deps.configure(state="disabled")
        else:
            self._refresh_example_detail()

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

    def _on_clear_log(self) -> None:
        self.log_text.configure(state="normal")
        self.log_text.delete("1.0", "end")
        self.log_text.configure(state="disabled")

    # ---------------- Event Handlers ----------------

    def _on_platform_click(self, platform: str) -> None:
        if self.busy:
            return
        if self.mode == "update" and self.loaded_existing is not None:
            return
        self._select_platform(platform, load_default=True)
        self.var_status.set(f"已切换目标平台：{platform}（已重置为干净基线，请选右侧示例或打开 guiconfig 配置）。")

    def _on_clear_config(self) -> None:
        if self.busy:
            return
        platform = self.var_platform.get()
        summary = self.session.reset_to_clean_platform(platform, preserve_platform_opts=True)
        self._apply_summary(summary)
        self._append_log(f"已清空配置：保留平台 {summary.platform_label}，全部算法模块已清零（SHA256={summary.config_hash[:12]}）")
        self.var_status.set("已清空全部已选算法模块（0 模块）。现在可在右侧选示例或打开 guiconfig 重新勾选。")

    def _on_select_category(self, category: str) -> None:
        self.var_ex_category.set(category)
        self._style_category_buttons()
        self._populate_example_tree()

    def _on_example_tree_select(self, _event=None) -> None:
        if self._syncing_example_list:
            return
        sel = self.ex_tree.selection()
        if not sel:
            return
        self.selected_example_id = sel[0]
        if self.var_pure_lib_only.get():
            self.var_pure_lib_only.set(False)
        self._refresh_example_detail()

    def _on_pure_lib_toggled(self) -> None:
        self._refresh_example_detail()

    def _on_clean_apply_example_deps(self) -> None:
        if self.busy:
            return
        example = self._selected_example()
        if example is None:
            return
        platform = self.var_platform.get()
        try:
            summary = self.session.apply_clean_example_config(platform, example.symbols_for_platform(platform))
        except Exception as exc:
            messagebox.showerror("应用示例配置失败", str(exc))
            return
        self._apply_summary(summary)
        self._append_log(
            f"已按示例「{example.id}」生成纯净配置：L3:{summary.layer_counts.get('L3', 0)} "
            f"L2:{summary.layer_counts.get('L2', 0)} L1:{summary.layer_counts.get('L1', 0)} "
            f"({len(summary.cpu_sources)} 个 .c)"
        )
        self.var_status.set(f"已清空冗余并仅启用「{example.name}」所需全层依赖！可继续打开 guiconfig 增删或直接导出。")

    def _on_autofill_example_deps(self) -> None:
        if self.busy:
            return
        example = self._selected_example()
        if example is None:
            return
        self._apply_quick_override(
            compute_dependency_overrides(example, self.var_platform.get()),
            f"已补齐示例「{example.id}」缺失的全层依赖模块（已保留您原有模块）。",
        )

    def _on_project_name_typed(self, _event=None) -> None:
        self._custom_project_name = True

    def _on_project_name_changed(self) -> None:
        self._update_final_path_preview()
        try:
            sanitize_project_name(self.var_project_name.get())
            self.var_project_name_hint.set("✓ 有效")
            if hasattr(self, "lbl_project_name_hint"):
                self.lbl_project_name_hint.configure(fg=self.SUCCESS)
        except ValueError:
            self.var_project_name_hint.set("✕ 仅限英文/数字/_/-")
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
        self._load_config_into_session(Path(chosen))
        self.var_status.set(f"已导入外部配置：{Path(chosen).name}")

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

    def _on_launch_guiconfig(self) -> None:
        if self.busy:
            return
        self._set_busy(True, "已弹出 Kconfig guiconfig 窗口，勾选保存并关闭后本工作台将自动同步...")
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

    def _on_browse_update_dir(self) -> None:
        initial = self.var_update_dir.get().strip() or self.var_export_parent.get().strip() or str(ROOT / "build")
        chosen = filedialog.askdirectory(title="选择之前通过 DPCK Studio 导出的工程根目录", initialdir=initial)
        if chosen:
            self.var_update_dir.set(chosen)
            self._try_inspect_update_dir(auto_load=True)

    def _on_load_existing_project(self) -> None:
        self._try_inspect_update_dir(auto_load=True, show_error=True)

    def _try_inspect_update_dir(self, *, auto_load: bool, show_error: bool = False) -> None:
        raw = self.var_update_dir.get().strip()
        if not raw:
            if show_error:
                messagebox.showwarning("请选择目录", "请先选择需要更新的已有 DPCK 工程目录。")
            return
        try:
            info = inspect_existing_project(Path(raw))
        except Exception as exc:
            self.loaded_existing = None
            self.lbl_plat_lock.pack_forget()
            self.upd_info_box.configure(
                text=f"⚠ 未识别为 DPCK 导出工程：\n{exc}",
                bg=self.WARN_SOFT,
                highlightbackground="#F5D08A",
            )
            if show_error:
                messagebox.showerror("无法识别已有工程", str(exc))
            return

        self.loaded_existing = info
        if auto_load:
            self._load_config_into_session(info.dotconfig_path)
        self._style_platform_buttons(info.platform)
        self.lbl_plat_lock.configure(text=f"🔒 已锁定为已有工程平台 ({info.platform})，防止跨芯片误覆盖")
        self.lbl_plat_lock.pack(fill="x", pady=(0, 6))

        preserved_txt = (
            ", ".join(info.preserved_user_files[:4])
            + (f" 等 {len(info.preserved_user_files)} 个文件" if len(info.preserved_user_files) > 4 else "")
            if info.preserved_user_files
            else "无独立 src/ 文件（纯库模式）"
        )
        self.upd_info_box.configure(
            text=(
                f"✓ 已识别工程：{info.project_name}  ({EXPORT_LABEL_BY_KIND.get(info.export_kind, info.export_kind)})\n"
                f"• 原配置哈希：{info.config_hash[:12] or '旧版导出（更新后自动写入元数据）'}\n"
                f"• 保护区（绝不覆盖）：{preserved_txt}\n"
                f"→ 现在可在上方打开 guiconfig 修改模块，然后点击右下角「无损更新工程」。"
            ),
            bg=self.SUCCESS_SOFT,
            highlightbackground="#B7E4C7",
        )
        self.var_status.set(f"已加载已有工程「{info.project_name}」原配置，修改模块后点击「无损更新工程」。")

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
            title="选择 Vitis 的 xsct.bat",
            initialdir=initial,
            filetypes=[("XSCT 脚本工具", "xsct.bat xsct"), ("所有文件", "*.*")],
        )
        if chosen:
            self.var_xsct_path.set(chosen)

    def _on_browse_ti_cgt(self) -> None:
        initial = self.var_ti_cgt.get().strip() or "C:\\ti"
        chosen = filedialog.askdirectory(title="选择 TI C2000 编译器根目录（含 bin/cl2000.exe）", initialdir=initial)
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

    def _on_copy_includes(self) -> None:
        summary = self.session.summary
        if summary is None:
            return
        incs = [f'#include "{m.header}"' for m in summary.enabled_modules if m.header]
        text = '#include "dpck.h"\n\n/* 或者按需单独包含以下已选头文件： */\n' + "\n".join(incs) + "\n"
        self.root.clipboard_clear()
        self.root.clipboard_append(text)
        self.var_status.set(f"已复制 {len(incs)} 个已选模块头文件 #include 清单到剪贴板。")

    def _on_copy_autoconf(self) -> None:
        self.root.clipboard_clear()
        self.root.clipboard_append(self.session.read_autoconf_text())
        self.var_status.set("已复制 dpc_autoconf.h 全部内容到剪贴板。")

    # ---------------- Primary Action (Create Export / Lossless Update) ----------------

    def _on_primary_action_click(self) -> None:
        if self.busy:
            return
        if self.mode == "update":
            self._execute_update_project()
        else:
            self._execute_create_export()

    def _execute_create_export(self) -> None:
        parent_str = self.var_export_parent.get().strip()
        proj_name = self.var_project_name.get().strip()
        if not parent_str:
            messagebox.showwarning("请填写保存位置", "请先选择一个工程保存位置。")
            return
        if not proj_name:
            messagebox.showwarning("请填写工程名称", "请先填写工程名称。")
            return

        kind = self._current_export_kind()
        selected_example = self._selected_example()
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
            # Smart hint: if dest is an existing DPCK project, remind user about Lossless Update!
            try:
                inspect_existing_project(dest)
                is_dpck_proj = True
            except Exception:
                is_dpck_proj = False
            extra_hint = (
                "\n\n提示：检测到这是一个已有 DPCK 工程！如需保留您改过的 src/ 业务代码，"
                "建议点「否」并切换到顶部「🔄 无损更新已有工程」模式。"
                if is_dpck_proj
                else ""
            )
            if not messagebox.askyesno("目标目录已存在", f"目录已存在：\n{dest}\n\n是否清空并覆盖该目录？{extra_hint}"):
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
        self.notebook.select(self.tab_log)
        self._set_busy(True, f"正在导出工程「{proj_name}」，请稍候...")
        self._append_log("============================================================")

        def worker() -> None:
            try:
                res = export_project(self.session, request, log=lambda line: self.events.put(("log", line)))
                self.events.put(("export_ok", res))
            except Exception as exc:
                self.events.put(("export_err", str(exc)))

        threading.Thread(target=worker, daemon=True).start()

    def _execute_update_project(self) -> None:
        raw_dir = self.var_update_dir.get().strip()
        if not raw_dir:
            messagebox.showwarning("请选择工程目录", "请先选择需要无损更新的已有 DPCK 工程目录。")
            return
        if self.loaded_existing is None:
            self._try_inspect_update_dir(auto_load=False, show_error=True)
            if self.loaded_existing is None:
                return

        proj_dir = Path(raw_dir).resolve()
        verify = self.var_update_verify.get()
        cgt = Path(self.var_ti_cgt.get().strip()) if self.var_ti_cgt.get().strip() else None
        arm_gcc = Path(self.var_arm_gcc.get().strip()) if self.var_arm_gcc.get().strip() else None

        self._persist_preferences()
        self.notebook.select(self.tab_log)
        self._set_busy(True, f"正在无损更新工程「{self.loaded_existing.project_name}」...")
        self._append_log("============================================================")

        def worker() -> None:
            try:
                res = update_existing_project(
                    self.session,
                    proj_dir,
                    verify_build=verify,
                    ti_cgt_root=cgt,
                    arm_gcc_path=arm_gcc,
                    log=lambda line: self.events.put(("log", line)),
                )
                self.events.put(("update_ok", res))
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
                    self._set_busy(False, "Kconfig 配置已同步！右侧模块清单与 autoconf.h 已实时更新。")
                    self._append_log(f"guiconfig 配置已回读：哈希 {payload.config_hash[:12]}")
                elif kind == "guiconfig_err":
                    self._set_busy(False, "图形化配置窗口异常退出，请查看日志。")
                    self.notebook.select(self.tab_log)
                    self._append_log(payload)
                    messagebox.showerror("配置窗口异常", payload)
                elif kind == "export_ok":
                    self.last_export_dir = payload.output_dir
                    self.var_update_dir.set(str(payload.output_dir))
                    self._persist_preferences()
                    self._set_busy(False, f"导出成功：{payload.output_dir}")
                    self._show_export_success_dialog(payload)
                elif kind == "update_ok":
                    self.last_export_dir = payload.project_dir
                    self._persist_preferences()
                    self._try_inspect_update_dir(auto_load=False)
                    self._set_busy(False, f"无损更新成功：{payload.project_dir}")
                    self._show_update_success_dialog(payload)
                elif kind == "export_err":
                    self._set_busy(False, "操作未完成，请查看构建日志。")
                    self.notebook.select(self.tab_log)
                    self._append_log("ERROR: " + payload)
                    messagebox.showerror("操作失败", payload)
        except queue.Empty:
            pass
        self._poll_id = self.root.after(80, self._poll_events)

    # ---------------- Helper Dialogs ----------------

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
            wrap, text="✓  工程导出成功！", bg=self.BG_CARD, fg=self.SUCCESS, font=(self.font_family, 13, "bold"), anchor="w"
        ).pack(fill="x")

        info_lines = [
            f"工程名称：{result.project_name}",
            f"导出目录：{result.output_dir}",
            f"包含文件：{result.cpu_source_count} CPU 源文件，{result.cla_source_count} CLA 源文件，{result.header_count} 头文件",
            "后续如修改 Kconfig 配置，可直接切到「🔄 无损更新已有工程」保留业务代码原地更新。",
        ]
        if result.verify_detail:
            info_lines.append(f"验证结果：{result.verify_detail}")

        tk.Label(
            wrap,
            text="\n".join(info_lines),
            bg=self.SUCCESS_SOFT,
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
        self._make_primary_button(btn_row, "📂 打开导出文件夹", lambda: _open_in_file_manager(result.output_dir), pady=6).pack(
            side="left", padx=(0, 8)
        )
        self._make_secondary_button(btn_row, "📖 打开导入说明", lambda: _open_in_file_manager(result.guide_path), pady=6).pack(
            side="left", padx=(0, 8)
        )
        self._make_secondary_button(btn_row, "完成", dlg.destroy, pady=6).pack(side="right")

    def _show_update_success_dialog(self, result: UpdateResult) -> None:
        dlg = tk.Toplevel(self.root)
        dlg.title("工程无损更新成功")
        dlg.geometry("620x380")
        dlg.configure(bg=self.BG_CARD)
        dlg.transient(self.root)
        dlg.grab_set()

        wrap = tk.Frame(dlg, bg=self.BG_CARD, padx=20, pady=16)
        wrap.pack(fill="both", expand=True)

        tk.Label(
            wrap,
            text="✓  工程无损更新完成（用户业务代码 0 改动）",
            bg=self.BG_CARD,
            fg=self.SUCCESS,
            font=(self.font_family, 12, "bold"),
            anchor="w",
        ).pack(fill="x")

        diff_lines = [
            f"工程目录：{result.project_dir}",
            f"配置哈希：{result.old_config_hash[:12] or '-'}  →  {result.new_config_hash[:12]}",
            f"源文件变更：+{len(result.added_sources)} 新增  /  -{len(result.removed_sources)} 移除"
            f"（当前共 {result.cpu_source_count} CPU + {result.cla_source_count} CLA 源文件）",
            f"已更新文件：{', '.join(result.updated_files)}",
            f"已完整保留用户文件（{len(result.preserved_user_files)} 个）："
            + (", ".join(result.preserved_user_files[:6]) if result.preserved_user_files else "无"),
        ]
        if result.added_sources:
            diff_lines.append("新增：" + ", ".join(Path(s).name for s in result.added_sources[:8]))
        if result.removed_sources:
            diff_lines.append("移除：" + ", ".join(Path(s).name for s in result.removed_sources[:8]))
        if result.verify_detail:
            diff_lines.append(f"试编译验证：{result.verify_detail}")

        txt = scrolledtext.ScrolledText(wrap, height=11, font=("Consolas", 9), bg=self.SUCCESS_SOFT, relief="solid", bd=1)
        txt.pack(fill="both", expand=True, pady=(10, 12))
        txt.insert("1.0", "\n".join(diff_lines))
        txt.configure(state="disabled")

        btn_row = tk.Frame(wrap, bg=self.BG_CARD)
        btn_row.pack(fill="x", side="bottom")
        self._make_primary_button(
            btn_row, "📂 打开工程目录", lambda: _open_in_file_manager(result.project_dir), bg=self.SUCCESS, hover=self.SUCCESS_HOVER, pady=6
        ).pack(side="left", padx=(0, 8))
        self._make_secondary_button(btn_row, "完成", dlg.destroy, pady=6).pack(side="right")

    def _on_show_toolchain_dialog(self) -> None:
        dlg = tk.Toplevel(self.root)
        dlg.title("本机工具链自动检测")
        dlg.geometry("680x270")
        dlg.configure(bg=self.BG_CARD)
        dlg.transient(self.root)

        wrap = tk.Frame(dlg, bg=self.BG_CARD, padx=16, pady=14)
        wrap.pack(fill="both", expand=True)
        tk.Label(
            wrap, text="DPCK Studio 本机工具链环境检测", bg=self.BG_CARD, fg=self.TEXT_PRIMARY, font=(self.font_family, 11, "bold"), anchor="w"
        ).pack(fill="x", pady=(0, 10))

        for name, detail, ok in detect_environment_report():
            row = tk.Frame(wrap, bg=self.BG_SUBTLE, padx=10, pady=7)
            row.pack(fill="x", pady=3)
            tk.Label(
                row, text="✓" if ok else "○", bg=self.BG_SUBTLE, fg=self.SUCCESS if ok else self.TEXT_MUTED, font=(self.font_family, 10, "bold"), width=2
            ).pack(side="left")
            tk.Label(row, text=name, bg=self.BG_SUBTLE, fg=self.TEXT_PRIMARY, font=(self.font_family, 9, "bold"), width=30, anchor="w").pack(
                side="left"
            )
            tk.Label(row, text=detail, bg=self.BG_SUBTLE, fg=self.TEXT_MUTED, font=(self.font_family, 8), anchor="w").pack(
                side="left", fill="x", expand=True
            )

        self._make_secondary_button(wrap, "关闭", dlg.destroy).pack(side="right", pady=(10, 0))

    def _on_open_last_export(self) -> None:
        if self.last_export_dir is None or not self.last_export_dir.exists():
            messagebox.showinfo("暂无记录", "当前还没有导出记录，请先导出一个工程。")
            return
        _open_in_file_manager(self.last_export_dir)

    def _persist_preferences(self) -> None:
        save_preferences(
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

    def _stop_polling(self, event) -> None:
        if event.widget is self.root:
            self.root.after_cancel(self._poll_id)

    def _on_close(self) -> None:
        if self.busy and not messagebox.askyesno("任务仍在运行", "当前有配置或导出任务正在运行，确认强制关闭？"):
            return
        self.lab.cancel.set()
        self._persist_preferences()
        self.session.cleanup()
        self.root.destroy()


def run_studio() -> int:
    _enable_hidpi()
    root = tk.Tk()
    DPCKStudioApp(root)
    root.mainloop()
    return 0
