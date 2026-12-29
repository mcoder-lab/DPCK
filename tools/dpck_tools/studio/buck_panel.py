# SPDX-License-Identifier: Apache-2.0
"""Studio Buck laboratory. Keep optional scientific imports off the startup path."""

from datetime import datetime
from pathlib import Path
import queue
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from . import stress_view, robust_view

FIELDS = (
    ("vin", "输入 V", 48), ("vout", "输出 V", 12), ("load", "负载 Ω", 2), ("step", "阶跃 V", .1),
    ("l_uh", "电感 µH", 47), ("c_uf", "电容 µF", 100), ("dcr", "电感 DCR Ω", .15), ("fs", "采样 Hz", 100000),
    ("fc", "交越 Hz", 4000), ("pm", "相位 °", 55), ("overshoot", "超调 %", 30), ("settle_ms", "收敛 ms", 10),
)
NAMES = {"matched": "模型 2P2Z", "type2": "Type II", "type3": "Type III"}


def reason(item):
    text = item.get("reason", "")
    if not text:
        return "通过"
    if text == "Loop margins":
        return "裕度不足 · " + ", ".join(item["margin_failures"])
    if text == "Transient limits":
        return f"扰动 · {item['stress_failed']} 项超限"
    if text == "Reference only":
        return f"基准 · {item['unstable']} 组越界"
    for start, label in (("Required", "相位提升不可达"), ("Expected", "交点不唯一或方向异常"),
                         ("Auxiliary", "辅助极点超界"), ("Overshoot", "超调过大"), ("Settling", "收敛过慢"),
                         ("Pole", "极点超界"), ("Clipping", "限幅或未收敛"), ("Quantized", "量化误差")):
        if text.startswith(start):
            return label
    return text


class BuckPanel:
    def __init__(self, app, parent):
        self.app = app
        self.settings = self.robust_settings = None
        self.result = None
        self.running = False
        self.cancel = threading.Event()
        self.events = queue.Queue()
        self.fields = {}
        self.entries = []
        self.panel = tk.Frame(parent, bg=app.BG_CARD, padx=12, pady=9)
        self.panel.pack(fill="both", expand=True)
        self.panel.columnconfigure(0, weight=1)
        self.panel.rowconfigure(5, weight=1, minsize=7 * app.cell_gap)
        self.panel.rowconfigure(6, weight=2)
        title = tk.Frame(self.panel, bg=app.BG_CARD)
        title.grid(row=0, column=0, sticky="ew")
        tk.Label(title, text="Buck   /   虚拟数字电源实验室", font=(app.font_family, 12, "bold"),
                 bg=app.BG_CARD, fg=app.BG_NAVY).pack(side="left")
        self.advanced = app._make_primary_button(title, "多目标整定…", lambda: stress_view.configure(self, True),
                                                 font_size=9, pady=5)
        self.advanced.pack(side="right")
        self.bode = app._make_secondary_button(title, "波特图与裕度", lambda: robust_view.show(self))
        self.bode.pack(side="right", padx=8)
        self.bode.configure(state="disabled")
        self.help = tk.Label(self.panel, bg=app.BG_CARD, fg=app.TEXT_PRIMARY, justify="left", anchor="w",
                             font=(app.font_family, 8),
                             text="自动整定以交越频率为上限、标称相位裕度为目标下限。复核使用指定值。\n"
                                  "81 组工况 × 欧拉与零阶保持 × 1 / 2 拍延迟。仅做主机仿真，不修改工程。")
        self.help.grid(row=1, column=0, sticky="ew", pady=(4, 6))
        inputs = self.inputs = tk.Frame(self.panel, bg=app.BG_SUBTLE, padx=6, pady=5)
        inputs.grid(row=2, column=0, sticky="ew")
        for i, (name, label, default) in enumerate(FIELDS):
            row, col = divmod(i, 4)
            value = tk.StringVar(value=str(default))
            self.fields[name] = value
            value.trace_add("write", self.invalidate)
            tk.Label(inputs, text=label, bg=app.BG_SUBTLE, fg=app.TEXT_PRIMARY,
                     font=(app.font_family, 8)).grid(row=row, column=2*col, sticky="w", padx=(6, 3))
            entry = ttk.Entry(inputs, textvariable=value, width=7)
            entry.grid(row=row, column=2*col+1, sticky="ew", pady=2, padx=(0, 6))
            inputs.columnconfigure(2*col+1, weight=1)
            self.entries.append(entry)

        actions = self.actions = tk.Frame(self.panel, bg=app.BG_CARD)
        actions.grid(row=3, column=0, sticky="ew", pady=8)
        self.run = app._make_primary_button(actions, "自动整定", lambda: self.start("tune"), font_size=9, pady=5)
        self.stress = app._make_primary_button(actions, "扰动整定…", lambda: stress_view.configure(self),
                                               bg=app.BG_NAVY_PILL, font_size=9, pady=5)
        self.check = app._make_secondary_button(actions, "指定点复核", lambda: self.start("check"))
        self.replay = app._make_secondary_button(actions, "复现固定基准", lambda: self.start("reference"))
        self.stop = app._make_secondary_button(actions, "取消", self.cancel.set)
        self.stop.configure(state="disabled")
        self.export = app._make_secondary_button(actions, "保存结果…", self._save)
        self.export.configure(state="disabled")
        for button in (self.run, self.stress, self.check, self.replay, self.stop):
            button.pack(side="left", padx=(0, 5))
        self.export.pack(side="right")
        self.view = ttk.Combobox(actions, width=9, state="readonly")
        self.view.bind("<<ComboboxSelected>>", self._draw)
        self.details = app._make_secondary_button(actions, "容差明细", lambda: stress_view.details(self))
        self.status = tk.StringVar(value="需要 NumPy、CMake 和主机 C 编译器。推荐方案可导出系数、阶跃波形与逐工况明细。")
        self.banner = tk.Label(self.panel, bg=app.ACCENT_SOFT, fg=app.ACCENT, anchor="w", justify="left",
                               font=(app.font_family, 9, "bold"), textvariable=self.status, padx=8, pady=6)
        self.banner.grid(row=4, column=0, sticky="ew")
        self.panel.bind("<Configure>", self._resize)
        plot = self.plot = tk.Canvas(self.panel, bg=app.BG_CARD, height=6 * app.cell_gap, width=10, highlightthickness=0)
        plot.grid(row=5, column=0, sticky="nsew", pady=4)
        plot.bind("<Configure>", self._draw)
        table = tk.Frame(self.panel)
        table.grid(row=6, column=0, sticky="nsew")
        self.tree = ttk.Treeview(table, show="headings", height=4,
                                 columns=("name", "fc", "pm", "rho", "peak", "time", "dev", "recovery", "result"))
        self.standard = ("name", "fc", "pm", "rho", "peak", "time", "result")
        self.tree.configure(displaycolumns=self.standard)
        labels = ("设计", "目标 Hz", "目标 °", "最大极点模", "阶跃超调 %", "收敛 ms", "扰动偏差 %", "恢复 ms", "结果")
        for col, label in zip(self.tree["columns"], labels):
            self.tree.heading(col, text=label, anchor="w" if col == "result" else "center")
            self.tree.column(col, anchor="w" if col == "result" else "center")
        self.tree.tag_configure("best", foreground=app.SUCCESS, background=app.SUCCESS_SOFT)
        app._mount_table(self.tree)

    def _resize(self, event):
        for label in (self.help, self.banner):
            label.configure(wraplength=max(300, event.width - 48))

    def invalidate(self, *_):
        if self.running:
            return
        self.result = None
        self.export.configure(state="disabled")
        self.view.pack_forget()
        self.details.pack_forget()
        self.bode.configure(state="disabled")
        self.tree.configure(displaycolumns=self.standard)
        self.tree.delete(*self.tree.get_children())
        self.status.set("参数已更改，请重新计算。")
        self.banner.configure(fg=self.app.ACCENT, bg=self.app.ACCENT_SOFT)
        self._draw()

    def start(self, mode, stress=None, robust=None):
        if self.running or self.app.busy:
            return
        self.invalidate()
        values = {key: value.get().strip() for key, value in self.fields.items()}
        self.running = True
        self.cancel.clear()
        self.stop.configure(state="normal")
        for widget in [self.run, self.stress, self.advanced, self.check, self.replay, *self.entries]:
            widget.configure(state="disabled")
        self.status.set("正在编译主机 C 补偿器…")
        self.app._set_busy(True, "Buck 实验室正在计算，可取消。")
        threading.Thread(target=self._worker, args=(values, mode, stress, robust), daemon=True).start()
        self.panel.after(60, self._poll)

    def _worker(self, values, mode, stress, robust):
        try:
            from ..lab.study import Buck, analyze
            params = Buck() if mode == "reference" else Buck(**{k: float(v) for k, v in values.items()})
            result = analyze(params, mode, stress=stress, robust=robust, cancel=self.cancel.is_set,
                             progress=lambda n, kind, fc: self.events.put(("progress", f"{n} · {NAMES[kind]} · {fc:g} Hz")))
            self.events.put(("done", result))
        except InterruptedError:
            self.events.put(("error", "已取消本次计算。"))
        except ImportError as exc:
            self.events.put(("error", f"{exc}。请运行 python -m pip install -r tools/requirements-lab.txt"))
        except Exception as exc:
            self.events.put(("error", str(exc)))

    def _poll(self):
        while True:
            try:
                kind, payload = self.events.get_nowait()
            except queue.Empty:
                self.panel.after(60, self._poll)
                return
            if kind == "progress":
                self.status.set("正在扫描方案 " + payload)
                continue
            self.running = False
            self.stop.configure(state="disabled")
            for widget in [self.run, self.stress, self.advanced, self.check, self.replay, *self.entries]:
                widget.configure(state="normal")
            self.app._set_busy(False, "Buck 实验室计算结束。")
            if self.cancel.is_set() or kind == "error":
                msg = "本次计算已取消。" if self.cancel.is_set() else payload
                self.app._append_log(msg)
                self._warn(msg[:160])
            else:
                self._show(payload)
            return

    def _warn(self, msg):
        self.status.set(msg)
        self.banner.configure(fg=self.app.WARN, bg=self.app.WARN_SOFT)

    def _show(self, result):
        self.result = result
        self.export.configure(state="normal")
        summary = result[0]
        best = summary["winner"]
        data = summary.get("stress")
        if summary.get("robust", {}).get("bode"):
            self.bode.configure(state="normal")
        if data:
            self.tree.configure(displaycolumns="#all")
            if data["traces"]:
                views = list(stress_view.VIEWS)
                self.view.configure(values=views if best else views[:-1])
                self.view.current(0)
                self.view.pack(side="left", padx=4)
                self.details.pack(side="left", padx=4)
        for item in sorted(summary["designs"], key=lambda x: (x["id"] != best, "reason" in x, x["id"])):
            winner = item["id"] == best
            def metric(key, places):
                return f"{item[key]:.{places}f}" if key in item and item[key] >= 0 else "—"
            self.tree.insert("", "end", tags=("best",) if winner else (),
                             values=(NAMES[item["kind"]], f"{item['fc']:g}", f"{item['pm']:g}", metric("rho", 6),
                                     metric("worst_overshoot", 2), metric("worst_ms", 3), metric("peak_pct", 2),
                                     metric("recovery_ms", 3), "推荐" if winner else reason(item)))
        self.app._fit_table(self.tree)
        self.tree.yview_moveto(0)
        if best:
            item = summary["designs"][best - 1]
            self.status.set(f"推荐 {NAMES[item['kind']]}   ·   {item['actual_fc']:.2f} Hz   ·   {item['actual_pm']:.2f}°"
                            f"   |   最慢 {item['worst_ms']:.3f} ms   ·   最大超调 {item['worst_overshoot']:.2f}%"
                            f"   |   {summary['accepted']} / {len(summary['designs'])} 组通过")
            if data:
                self.status.set(f"推荐 {NAMES[item['kind']]}   ·   {item['actual_fc']:.1f} Hz   ·   {item['actual_pm']:.1f}°"
                                f"   |   最大偏差 {item['peak_pct']:.2f}%   ·   最慢恢复 {item['recovery_ms']:.3f} ms"
                                f"   |   {summary['accepted']} / {len(summary['designs'])} 组通过")
            if summary.get("robust"):
                self.status.set(f"多目标推荐 {item['actual_fc']:.0f} Hz   |   偏差 {item['peak_pct']:.2f}%   ·   "
                                f"恢复 {item['recovery_ms']:.3f} ms   |   最小相位裕度 {item['pm_deg']:.1f}°   ·   "
                                f"Ms {item['ms']:.3f}   |   {summary['accepted']} 组通过")
            self.banner.configure(bg=self.app.SUCCESS_SOFT, fg=self.app.SUCCESS)
        elif summary["mode"] == "reference":
            self._warn(f"固定基准 48 V → 12 V · 100 kHz，忽略输入框。{summary['pole_cases']} 组极点，"
                       f"{summary['c_steps']} 组 C 阶跃。基准包含预期失稳反例。")
        else:
            if data and data["traces"]:
                self._warn(f"无合格方案。显示方案 {data['inspected']} 的失败诊断，不导出系数。")
            else:
                self._warn("未找到满足全部约束的方案。下表列出原因，本次不导出系数。")
        self._draw()

    def _draw(self, _event=None):
        canvas = self.plot
        canvas.delete("all")
        w, h = canvas.winfo_width(), canvas.winfo_height()
        font = (self.app.font_family, 8)
        if self.result and self.result[0].get("stress", {}).get("traces"):
            name = stress_view.VIEWS.get(self.view.get())
            if name and name != "step":
                stress_view.draw(self, name)
                return
        if not self.result or not self.result[2]:
            text = "计算通过后显示标称工况的 C 阶跃响应"
            if self.result:
                text = "本次无推荐波形。可保存报告查看各工况的极点与阶跃指标。"
            canvas.create_text(w/2, h/2, text=text, font=font, fill=self.app.TEXT_PRIMARY, width=max(1, w-18))
            return
        p = self.result[0]["parameters"]
        trace = self.result[2]
        summary = self.result[0]
        winner = summary["designs"][summary["winner"] - 1]
        peak = winner["peak_case"]
        end = min(100, max(2, 1.5 * winner["worst_ms"]))
        subset = trace[:max(1, round(end * p["fs"] / 1000))]
        samples = [(0, p["vout"])] + [(s["time_ms"], s["vout_v"]) for s in subset]
        corner = [(0, p["vout"])] + [(s["time_ms"], s["corner_vout_v"]) for s in subset]
        target = p["vout"] + p["step"]
        lo = min(v for _, v in samples + corner) - .05*p["step"]
        hi = max(target, max(v for _, v in samples + corner)) + .1*p["step"]
        line = self.app.table_font.metrics("linespace")
        left = self.app.table_font.measure(f"{target:.4f} V") + 14
        top, bottom = line*1.6, h-line
        if bottom - top < line*1.5 or w <= left + 20:
            return
        def y(v):
            return bottom - (v-lo)/(hi-lo)*(bottom-top)
        legend = canvas.create_text(3, 0, text="━ 标称 ZOH · 1 拍", anchor="nw", font=font, fill=self.app.ACCENT)
        desc = (f"┄ 最大超调   {peak['method']} · {peak['delay_samples']} 拍   {peak['vin_v']:g} V   "
                f"{peak['load_ohm']:g} Ω   L × {peak['l_factor']:g}   C × {peak['c_factor']:g}")
        canvas.create_text(canvas.bbox(legend)[2]+18, 0, text=desc, anchor="nw", font=font, fill=self.app.WARN)
        for v in (p["vout"], target):
            canvas.create_line(left, y(v), w-8, y(v), fill=self.app.SUCCESS, dash=(4, 4))
            canvas.create_text(left-7, y(v), text=f"{v:.5g} V", anchor="e", font=font, fill=self.app.TEXT_PRIMARY)
        canvas.create_line(*[(left + t / end * (w-left-8), y(v)) for t, v in samples], width=2, fill=self.app.ACCENT)
        canvas.create_line(*[(left + t / end * (w-left-8), y(v)) for t, v in corner],
                           width=2, fill=self.app.WARN, dash=(6, 3))
        canvas.create_text(left, h, text="0 ms", anchor="sw", font=font, fill=self.app.TEXT_PRIMARY)
        canvas.create_text(w-8, h, text=f"{end:.2f} ms", anchor="se", font=font, fill=self.app.TEXT_PRIMARY)

    def _save(self):
        folder = filedialog.askdirectory(parent=self.panel, title="选择结果保存位置")
        if not folder or not self.result:
            return
        from ..lab.study import save
        path = Path(folder) / datetime.now().strftime("buck-%Y%m%d-%H%M%S-%f")
        try:
            save(self.result, path)
        except OSError as exc:
            messagebox.showerror("保存失败", str(exc), parent=self.panel)
        else:
            messagebox.showinfo("已保存实验结果", str(path), parent=self.panel)
