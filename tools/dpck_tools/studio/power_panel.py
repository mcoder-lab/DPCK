# SPDX-License-Identifier: Apache-2.0
"""Closed-loop power lab. Import no optional scientific stack at Studio startup."""

from datetime import datetime
from pathlib import Path
import queue
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from ..lab import power
from .robust_view import graph, table


NAMES = {"boost": "同步 Boost", "bidir": "双向 Buck / Boost", "llc": "半桥 LLC"}
HINT = {"boost": "50 kHz 双环 · 外环 PI 整定 · 电导增加与输入跌落 · L / C 容差",
        "bidir": "20 kHz 电流环 · 正向充电 → 反向放电 → 恢复充电 · 双端恒压源 · L / DCR 容差",
        "llc": "20 kHz 调频环 · 谐振腔基波近似与一阶输出包络 · Lr / Cr 容差 · 不判定软开关"}
LABEL = dict(vin="输入 V", ref="目标 V", load="负载 Ω", lv="低压端 V", l_uh="电感 µH", c_uf="电容 µF",
             dcr="串联电阻 Ω", kp="Kp", ki="Ki", load_pct="电导增加 %", sag_pct="输入跌落 %",
             tol_pct="容差 ±%", limit_pct="偏差上限 %", turns="匝比 Np/Ns", cr_nf="Cr nF",
             lm_uh="Lm µH", tau_ms="包络 τ ms")


class PowerPanel:
    def __init__(self, app, panel):
        self.app, self.panel = app, panel
        self.result = None
        self.running = False
        self.cache = {k: power.defaults(k) for k in NAMES}
        self.fields = {}
        self.kind = None
        panel.columnconfigure(0, weight=1)
        panel.rowconfigure(5, weight=1)
        bar = tk.Frame(panel, bg=app.BG_CARD)
        bar.grid(row=0, sticky="ew", padx=12, pady=(10, 4))
        self.buttons = {k: app._make_secondary_button(bar, name, lambda k=k: self.select(k))
                        for k, name in NAMES.items()}
        for btn in self.buttons.values():
            btn.pack(side="left", padx=(0, 6))
        self.save = app._make_secondary_button(bar, "保存结果…", self.export)
        self.save.pack(side="right")
        self.hint = tk.Label(panel, anchor="w", font=(app.font_family, 9), fg=app.BG_NAVY, bg=app.BG_CARD)
        self.hint.grid(row=1, sticky="ew", padx=14, pady=5)
        self.form = tk.Frame(panel, bg=app.BG_SUBTLE, padx=6, pady=4)
        self.form.grid(row=2, sticky="ew", padx=12)
        self.actions = tk.Frame(panel, bg=app.BG_CARD)
        self.actions.grid(row=3, sticky="ew", padx=12, pady=7)
        self.tune = app._make_primary_button(self.actions, "自动整定 PI", lambda: self.start(True), font_size=9, pady=5)
        self.tune.pack(side="left")
        self.check = app._make_secondary_button(self.actions, "仅复核输入参数", lambda: self.start(False))
        self.check.pack(side="left", padx=5)
        tk.Label(self.actions, text="每段 50 ms    ·    50 ms 投入    ·    100 ms 恢复",
                 font=(app.font_family, 8), fg=app.TEXT_PRIMARY, bg=app.BG_CARD).pack(side="right")
        self.status = tk.Label(panel, anchor="w", font=(app.font_family, 9, "bold"), padx=8, pady=5)
        self.status.grid(row=4, sticky="ew", padx=12)
        self.tabs = ttk.Notebook(panel)
        self.tabs.grid(row=5, sticky="nsew", padx=12, pady=8)
        self.select("boost")

    def notice(self, text, warn=False):
        self.status.configure(text=text, fg=self.app.WARN if warn else self.app.ACCENT,
                              bg=self.app.WARN_SOFT if warn else self.app.ACCENT_SOFT)

    def invalidate(self, *_):
        self.result = None
        self.save.configure(state="disabled")
        for page in self.tabs.winfo_children():
            page.destroy()
        self.notice("整定比较 9 组 PI 增益，自动扫描器件容差。仅做主机仿真，不修改工程。")

    def select(self, kind):
        if self.running:
            return
        if self.kind:
            self.cache[self.kind] = {k: v.get() for k, v in self.fields.items()}
        self.kind = kind
        self.invalidate()
        self.hint.configure(text=HINT[kind])
        for k, btn in self.buttons.items():
            btn.configure(bg=self.app.ACCENT if k == kind else self.app.BG_SUBTLE,
                          fg="white" if k == kind else self.app.TEXT_PRIMARY)
        for w in self.form.winfo_children():
            w.destroy()
        self.fields = {}
        for j, (key, value) in enumerate(self.cache[kind].items()):
            r, c = divmod(j, 4)
            label = {"ref": "电流 A"} if kind == "bidir" else {"l_uh": "Lr µH"} if kind == "llc" else {}
            tk.Label(self.form, text=label.get(key, LABEL[key]), bg=self.app.BG_SUBTLE, fg=self.app.TEXT_PRIMARY,
                     font=(self.app.font_family, 8)).grid(row=r, column=2*c, sticky="w", padx=(6, 4))
            var = self.fields[key] = tk.StringVar(value=str(value))
            var.trace_add("write", self.invalidate)
            ttk.Entry(self.form, width=8, textvariable=var).grid(row=r, column=2*c+1, sticky="ew", padx=6, pady=2)
            self.form.columnconfigure(2*c+1, weight=1)

    def start(self, tune):
        if self.running or self.app.busy:
            return
        self.invalidate()
        try:
            values = {k: float(v.get()) for k, v in self.fields.items()}
            power.validate(self.kind, values)
        except ValueError as exc:
            self.notice(str(exc), True)
            return
        self.running = True
        self.notice("正在编译并运行主机快环…")
        self.app._set_busy(True, "多拓扑实验室正在计算。")
        controls = [*self.buttons.values(), self.tune, self.check,
                    *(w for w in self.form.winfo_children() if isinstance(w, ttk.Entry))]
        for w in controls:
            w.configure(state="disabled")
        events = queue.Queue()

        def run():
            try:
                events.put(power.run(self.kind, values, tune=tune))
            except Exception as exc:
                events.put(exc)

        def poll():
            try:
                result = events.get_nowait()
            except queue.Empty:
                self.panel.after(80, poll)
                return
            self.running = False
            self.app._set_busy(False, "多拓扑实验室计算结束。")
            for w in controls:
                w.configure(state="normal")
            if isinstance(result, Exception):
                self.app._append_log(str(result))
                self.notice(str(result)[:140], True)
            else:
                self.show(result)

        threading.Thread(target=run, daemon=True).start()
        self.panel.after(80, poll)

    def show(self, report):
        self.result = report
        self.save.configure(state="normal")
        best = report["winner"]
        if best:
            self.notice(f"推荐 Kp {best['kp']:.5g}   Ki {best['ki']:.5g}    |    最坏偏差 {best['peak_pct']:.3f}%"
                        f"    ·    恢复 {best['recovery_ms']:.3f} ms    ·    峰值 {best['peak_a']:.3f} A"
                        f"    |    共 {len(report['cases'])} 组工况")
            self.plots(report)
        else:
            self.notice("无合格方案。请查看工况明细中的故障、限幅和收敛结果。", True)
        table(self.tabs, self.app, "PI 方案", dict(kp="Kp", ki="Ki", failed="未通过", score="评分 ↓",
              peak_pct="偏差 %", mean_abs_pct="平均误差 %", recovery_ms="恢复 ms", peak_a="峰值 A"),
              sorted(report["designs"], key=lambda r: (r["failed"], r["score"] or 0)))
        side = {"boost": "C", "bidir": "DCR", "llc": "Cr"}[self.kind]
        table(self.tabs, self.app, "工况明细", dict(kp="Kp", ki="Ki", l_factor="L 倍率", secondary_factor=side+" 倍率",
              peak_pct="偏差 %", mean_abs_pct="平均误差 %", recovery_ms="恢复 ms", peak_a="峰值 A",
              tail_pct="尾段 %", clips="限幅", faults="故障位", stop="停止拍", failure="失败原因"), report["cases"])

    def plots(self, report):
        bidir, llc = self.kind == "bidir", self.kind == "llc"
        main = "current_a" if bidir else "vout_v"
        views = [(main, "充放电电流" if bidir else "输出电压", "A" if bidir else "V"),
                 ("command", "开关频率" if llc else "占空比", "Hz" if llc else "duty")]
        if not bidir:
            views.insert(1, ("current_a", "谐振电流峰值" if llc else "电感电流", "A"))
        for key, title, unit in views:
            cv = tk.Canvas(self.tabs, bg=self.app.BG_CARD, highlightthickness=0)
            self.tabs.add(cv, text=title)
            lines = []
            for name, label in (("nominal", "标称"), ("peak", "最大跟踪偏差工况")):
                samples = report["traces"][name]
                times = [r["time_ms"] for r in samples]
                lines.append((label, times, [r[key] for r in samples]))
            if key == main:
                lines.append(("参考", times, [r["reference"] for r in samples]))
            cv.bind("<Configure>", lambda _, c=cv, s=lines, u=unit: graph(c, self.app, s, "ms · "+u))

    def export(self):
        folder = filedialog.askdirectory(parent=self.panel, title="保存到新子目录")
        if folder and self.result:
            path = Path(folder) / datetime.now().strftime(self.kind+"-%Y%m%d-%H%M%S-%f")
            try:
                power.save(self.result, path)
                messagebox.showinfo("已保存实验结果", str(path), parent=self.panel)
            except OSError as exc:
                messagebox.showerror("保存失败", str(exc), parent=self.panel)
