# SPDX-License-Identifier: Apache-2.0
"""Buck design tradeoffs and multi-corner frequency response in Studio."""

import math
import tkinter as tk
from tkinter import ttk


LABELS = {
    "esr_mohm": "电容 ESR / mΩ", "dead_ns": "死区 / ns", "pwm_bits": "PWM 位数", "jitter_pct": "采样抖动 %",
    "min_gm_db": "增益裕度下限 dB", "min_pm_deg": "相位裕度下限 °", "min_delay": "延迟裕度下限 / 拍",
    "max_ms": "灵敏度峰值上限", "peak_weight": "扰动偏差权重", "time_weight": "恢复与收敛权重",
    "step_weight": "阶跃超调权重", "margin_weight": "稳定裕度权重",
}


def add_options(tabs, app, settings):
    form = tk.Frame(tabs, bg=app.BG_CARD, padx=8, pady=10)
    tabs.add(form, text="功率级与整定目标")
    entries = {}
    for i, (key, title) in enumerate(LABELS.items()):
        r, c = divmod(i, 2)
        tk.Label(form, text=title, bg=app.BG_CARD, fg=app.TEXT_PRIMARY,
                 font=(app.font_family, 9)).grid(row=r, column=2*c, sticky="w", padx=6)
        entries[key] = ttk.Entry(form, width=9)
        entries[key].insert(0, str(getattr(settings, key)))
        entries[key].grid(row=r, column=2*c+1, pady=5, padx=6)
    tk.Label(form, text="先检查阶跃、扰动和频域约束，再按权重比较合格方案。\n"
             "提高偏差权重可优先抑制扰动。权重可为 0，至少一项需大于 0。\n"
             "PWM 填 0 关闭量化。抖动为采样周期的百分比，频域分析使用固定时钟。",
             anchor="w", justify="left", font=(app.font_family, 8), bg=app.BG_SUBTLE,
             fg=app.TEXT_PRIMARY, padx=8, pady=8).grid(row=6, columnspan=4, sticky="ew", pady=10)
    return entries


def graph(cv, app, lines, unit, *, log=False, guide=None):
    """lines contains legend, x vector, y vector. Keep labels outside the data area."""
    cv.delete("all")
    w, h = cv.winfo_width(), cv.winfo_height()
    row = app.table_font.metrics("linespace")
    if w < 320 or h < 6*row or not lines:
        return
    font = (app.font_family, 8)
    colors = [app.ACCENT, app.WARN, "#008477", "#9E497C", "#7056C1"]
    values = [v for _, _, y in lines for v in (min(y), max(y))]
    if guide is not None:
        values.append(guide)
    pad = max(1e-6, (max(values)-min(values))*.09)
    lo, hi = min(values)-pad, max(values)+pad
    left = max(app.table_font.measure(f"{v:.4g}") for v in (hi, lo, (hi+lo)/2)) + 25
    top, bottom, right = 2*row, h-1.6*row, w-15
    a, b = min(x[0] for _, x, _ in lines), max(x[-1] for _, x, _ in lines)
    if log:
        a, b = math.log10(a), math.log10(b)
    else:
        a = 0.

    def tx(v):
        return left+(v-a)/(b-a)*(right-left)

    def ty(v):
        return bottom-(v-lo)/(hi-lo)*(bottom-top)

    marks = list(range(math.ceil(a), math.floor(b)+1)) if log else [a+(b-a)*i/6 for i in range(7)]
    if right-left < 7*app.table_font.measure("10000 Hz"):
        marks = marks[::2]
    for v in marks:
        text = f"{10.**v:g}" if log else f"{v:.4g}"
        cv.create_line(tx(v), top, tx(v), bottom, fill=app.BORDER, dash=(3, 5))
        cv.create_text(tx(v), bottom+row, text=text, anchor="e" if tx(v)>right-40 else "center",
                       font=font, fill=app.TEXT_PRIMARY)
    for j in range(5 if bottom-top > row*6 else 3):
        v = lo + j*(hi-lo)/(4 if bottom-top > row*6 else 2)
        cv.create_line(left, ty(v), right, ty(v), fill=app.BORDER, dash=(3, 5))
        cv.create_text(left-8, ty(v), text=f"{v:.4g}", anchor="e", font=font, fill=app.TEXT_PRIMARY)
    if guide is not None:
        cv.create_line(left, ty(guide), right, ty(guide), fill=app.DANGER, dash=(5, 3))
    pos = 5
    for i, (label, x, y) in enumerate(lines):
        color = colors[i % len(colors)]
        cv.create_line(*[(tx(math.log10(t) if log else t), ty(v)) for t, v in zip(x, y)], fill=color, width=2)
        if pos + app.table_font.measure(label + unit) + 32 < right:
            tag = cv.create_text(pos, 0, text=label, anchor="nw", font=font, fill=color)
            pos = cv.bbox(tag)[2]+24
    cv.create_text(right, 0, text=unit, anchor="ne", fill=app.TEXT_PRIMARY, font=font)


def table(tabs, app, title, labels, rows):
    page = tk.Frame(tabs)
    tabs.add(page, text=title)
    tree = ttk.Treeview(page, show="headings", columns=list(labels))
    for key, title in labels.items():
        tree.heading(key, text=title)
        tree.column(key, anchor="center")
    for r in rows:
        def fmt(v):
            if isinstance(v, bool):
                return "✓" if v else ""
            if isinstance(v, float):
                return f"{v:.5g}"
            return "—" if v is None else v
        tree.insert("", "end", values=[fmt(r[k]) for k in labels])
    app._mount_table(tree)
    return tree


def show(panel):
    app = panel.app
    summary = panel.result[0]
    data = summary["robust"]
    inspected = summary["stress"]["inspected"]
    win = tk.Toplevel(panel.panel, bg=app.BG_CARD, padx=12, pady=12)
    win.title("Buck · 多工况频域与整定取舍")
    win.geometry(f"{min(1550, win.winfo_screenwidth()-60)}x{min(900, win.winfo_screenheight()-90)}")
    groups = {}
    for r in data["bode"]:
        groups.setdefault((r["case"], r["active"]), []).append(r)
    desc = "推荐" if summary["winner"] else "失败诊断"
    tk.Label(win, text=f"方案 {inspected} · {desc}    首条曲线为标称零延迟，其余为各指标最差工况。"
             "工况编号对应容差明细。", anchor="w", font=(app.font_family, 9), bg=app.BG_CARD,
             fg=app.TEXT_PRIMARY).pack(fill="x", pady=(0, 10))
    tabs = ttk.Notebook(win)
    tabs.pack(fill="both", expand=True)
    for key, label, unit, guide in (("db", "开环增益", "Hz · dB", 0), ("phase_deg", "相位", "Hz · °", -180),
                                    ("ms", "灵敏度", "Hz · |S|", data["settings"]["max_ms"])):
        cv = tk.Canvas(tabs, bg=app.BG_CARD, highlightthickness=0)
        tabs.add(cv, text=label)
        lines = [(f"#{idx} {'投入' if active else '初始'}", [r["hz"] for r in g], [r[key] for r in g])
                 for (idx, active), g in groups.items()]
        cv.bind("<Configure>", lambda _, c=cv, s=lines, u=unit, v=guide: graph(c, app, s, u, log=True, guide=v))
    margins = dict(gm_db="GM dB", pm_deg="PM °", delay_ticks="延迟裕度 / 拍", ms="Ms")
    table(tabs, app, "工况裕度", dict(case="编号", active="投入", crossings="交点数", fc_hz="最小 PM 处 Hz",
          **margins, l_uh="L µH", c_uf="C µF", dcr="DCR Ω", delay="PWM 拍"),
          [r for r in data["margins"] if r["design"] == inspected])
    table(tabs, app, "合格方案", dict(id="编号", pareto="Pareto", score="评分 ↓", fc="目标 Hz", pm="目标 °",
          peak_pct="偏差 %", recovery_ms="恢复 ms", worst_overshoot="超调 %", worst_ms="收敛 ms", **margins),
          sorted(data["tradeoffs"], key=lambda r: r["score"]))
