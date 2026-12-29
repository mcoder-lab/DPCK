# SPDX-License-Identifier: Apache-2.0
"""Settings, corner table and synchronized traces for transient tuning."""

import tkinter as tk
from tkinter import ttk

LABELS = {
    "load_pct": "负载电导增加 %", "sag_pct": "输入跌落 %", "pwm_delay": "PWM 延迟 / 拍",
    "adc_bits": "ADC 位数", "adc_range": "满量程 V", "noise_lsb": "噪声峰值 LSB",
    "l_pct": "电感 ±%", "c_pct": "电容 ±%", "dcr_pct": "DCR ±%",
    "event_ms": "单段时长 ms", "band_pct": "恢复带 ±%", "recovery_ms": "恢复上限 ms",
    "limit_pct": "电压偏差上限 %", "seed": "噪声种子",
}
VIEWS = {"联合扰动": "combined", "负载突变": "load", "输入跌落": "line", "ADC 量化": "adc",
         "PWM 延迟": "pwm", "参考阶跃": "step"}
FAIL = {"poles": "极点", "adc": "ADC 满量程", "duty": "占空比限幅", "peak": "偏差",
        "initial": "初始未稳", "recovery": "恢复", "cutoff": "提前停止"}


def configure(panel, advanced=False):
    if panel.running or panel.app.busy:
        return
    try:
        from ..lab.stress import Stress
    except ImportError:
        panel._warn("请运行 python -m pip install -r tools/requirements-lab.txt")
        return
    app = panel.app
    win = tk.Toplevel(panel.panel, bg=app.BG_CARD, padx=14, pady=12)
    win.title("Buck · 多目标整定" if advanced else "Buck · 扰动整定")
    win.transient(app.root)
    win.grab_set()
    settings = panel.settings or Stress()
    form = win
    if advanced:
        from ..lab.robust import Robust
        from .robust_view import add_options
        tabs = ttk.Notebook(win)
        tabs.grid(row=0, columnspan=4, sticky="ew")
        opts = add_options(tabs, app, panel.robust_settings or Robust())
        form = tk.Frame(tabs, bg=app.BG_CARD)
        tabs.add(form, text="负载与扰动")
    tk.Label(form, text="负载、输入、测量与执行时序", font=(app.font_family, 11, "bold"),
             fg=app.BG_NAVY, bg=app.BG_CARD).grid(row=0, columnspan=4, sticky="w", pady=(0, 7))
    inputs = {}
    for i, (name, title) in enumerate(LABELS.items()):
        row, side = 1 + i // 2, i % 2
        tk.Label(form, text=title, bg=app.BG_CARD, fg=app.TEXT_PRIMARY,
                 font=(app.font_family, 9)).grid(row=row, column=2*side, padx=(6, 8), sticky="w")
        entry = ttk.Entry(form, width=10)
        entry.insert(0, str(getattr(settings, name)))
        entry.grid(row=row, column=2*side+1, padx=(0, 8), pady=3, sticky="ew")
        inputs[name] = entry
    info = ("三段等长，依次为预热、施加扰动、恢复。PWM 可设 0–4 拍，支持小数。\n"
            "ADC 满量程填 0 时取输出的 1.5 倍。位数与噪声同时填 0 可用理想采样。\n"
            "同时扫描 L、C、DCR 标称值和上下限。电压偏差和恢复带均相对目标输出。")
    tk.Label(form, text=info, justify="left", font=(app.font_family, 8),
             fg=app.TEXT_PRIMARY, bg=app.BG_SUBTLE, padx=8, pady=6).grid(row=8, columnspan=4, sticky="ew", pady=(7, 0))
    alert = tk.Label(win, fg=app.DANGER, bg=app.BG_CARD, font=(app.font_family, 8), wraplength=500)
    alert.grid(row=9, columnspan=4, sticky="w")

    def launch(mode):
        try:
            values = {}
            for name, entry in inputs.items():
                cast = int if name in ("seed", "adc_bits") else float
                try:
                    values[name] = cast(entry.get())
                except ValueError:
                    raise ValueError(f"请检查 {LABELS[name]}") from None
            settings = Stress(**values)
            if advanced:
                panel.robust_settings = Robust(**{key: (int if key == "pwm_bits" else float)(ent.get())
                                                  for key, ent in opts.items()})
            panel.settings = settings
        except ValueError as exc:
            alert.configure(text=str(exc))
            return
        win.destroy()
        if advanced:
            panel.start(mode, stress=panel.settings, robust=panel.robust_settings)
        else:
            panel.start(mode, stress=panel.settings)

    bar = tk.Frame(win, bg=app.BG_CARD)
    bar.grid(row=10, columnspan=4, sticky="ew")
    app._make_secondary_button(bar, "取消", win.destroy).pack(side="left")
    app._make_primary_button(bar, "多目标整定" if advanced else "扰动整定", lambda: launch("tune"), font_size=9, pady=5).pack(side="right")
    app._make_secondary_button(bar, "仅复核指定点", lambda: launch("check")).pack(side="right", padx=8)
    inputs["load_pct"].focus_set()


def details(panel):
    data = panel.result[0]["stress"]
    app = panel.app
    win = tk.Toplevel(panel.panel, bg=app.BG_CARD, padx=10, pady=10)
    win.title(f"Buck · 方案 {data['inspected']} · 容差分析")
    win.transient(app.root)
    win.geometry(f"{min(1400, win.winfo_screenwidth()-60)}x{min(740, win.winfo_screenheight()-90)}")
    tk.Label(win, text="按参数分组显示联合工况最大偏差与极点模值。第二页含独立及联合测试。",
             bg=app.BG_CARD, fg=app.TEXT_PRIMARY, font=(app.font_family, 9)).pack(anchor="w", pady=(2, 8))
    tabs = ttk.Notebook(win)
    tabs.pack(fill="both", expand=True)

    def table(title, cols, values):
        page = tk.Frame(tabs)
        tabs.add(page, text=title)
        columns = list(map(str, range(len(cols))))
        tree = ttk.Treeview(page, show="headings", columns=columns)
        for key, label in zip(columns, cols):
            tree.heading(key, text=label)
            tree.column(key, anchor="center")
        for row in values:
            tree.insert("", "end", values=row)
        app._mount_table(tree)

    units = {"l_uh": "L / µH", "c_uf": "C / µF", "dcr": "DCR / Ω", "delay": "PWM / 拍"}
    table("容差分析", ["参数", "取值", "工况数", "未通过", "最大偏差 %", "最大极点模"],
          [(units[r["parameter"]], f"{r['value']:g}", r["count"], r["failed"],
            f"{r['peak_pct']:.3f}", f"{r['max_rho']:.6f}") for r in data["envelope"]])
    names = {v: k for k, v in VIEWS.items()}
    table("工况明细", ["场景", "编号", "L µH", "C µF", "DCR Ω", "PWM 拍", "偏差 %", "投入 ms", "恢复 ms",
                   "峰值 A", "采样 RMS mV", "尾段纹波 mV", "结果"],
          [(names[r["scenario"]], r["case"], *[f"{r[k]:.6g}" for k in ("l_uh", "c_uf", "dcr", "delay")],
            *["—" if r[k] < 0 else f"{r[k]:.3f}" for k in ("peak_pct", "attack_ms", "release_ms",
                                                           "peak_abs_a", "adc_rms_mv", "ripple_mv")],
            " / ".join(FAIL[e] for e in r["failure"].split()) or "通过")
           for r in data["rows"] if r["design"] == data["inspected"]])


def draw(panel, name):
    app, cv = panel.app, panel.plot
    summary = panel.result[0]
    data, p = summary["stress"], summary["parameters"]
    row, trace = data["shown"][name], data["traces"][name]
    w, h = cv.winfo_width(), cv.winfo_height()
    line = app.table_font.metrics("linespace")
    font = (app.font_family, 8)
    top, bottom = 1.6*line, h-line
    if w < 300 or bottom-top < line:
        return
    ref = p["vout"]
    values = [r["vout_v"] for r in trace]
    adc = name == "adc"
    other = [r["adc_v"] for r in trace] if adc else []
    extent = max(max(abs(v-ref) for v in values + other)*1.12, ref*1e-6)
    labels = [f"{v:.6g} V" for v in (ref+extent, ref, ref-extent)]
    left, right = max(app.table_font.measure(v) for v in labels)+12, w-10
    duration = data["window_ticks"]*1000/p["fs"]
    width = right-left

    def x(ms):
        return left + width*ms/(3*duration)

    def y(v):
        return (top+bottom)/2 - (v-ref)*(bottom-top)/(2*extent)

    if not adc:
        cv.create_rectangle(x(duration), top, x(2*duration), bottom, fill=app.WARN_SOFT, outline="")
        band = ref * data["settings"]["band_pct"] / 100
        if band < extent:
            cv.create_rectangle(left, y(ref+band), right, y(ref-band), fill=app.SUCCESS_SOFT, outline="")
    for v, label in zip((ref+extent, ref, ref-extent), labels):
        cv.create_text(left-6, y(v), text=label, anchor="e", font=font, fill=app.TEXT_PRIMARY)
        cv.create_line(left, y(v), right, y(v), fill=app.BORDER, dash=(3, 4))
    for k in range(4):
        t = k*duration
        text = f"{t:g} ms"
        if not adc and k in (1, 2):
            text = ("投入 " if k == 1 else "恢复 ") + text
            cv.create_line(x(t), top, x(t), bottom, fill=app.WARN, dash=(4, 4))
        cv.create_text(x(t), h, text=text, anchor=("sw", "s", "s", "se")[k], font=font, fill=app.TEXT_PRIMARY)

    def curve(samples, offset, color):
        # Preserve local extrema at each pixel even for a 500 kHz trace.
        stride = max(1, len(samples)//max(1, int(width)))
        pts = []
        for start in range(0, len(samples), stride):
            indices = range(start, min(start+stride, len(samples)))
            for n in sorted({min(indices, key=samples.__getitem__), max(indices, key=samples.__getitem__)}):
                t = trace[n]["time_ms"] if offset else trace[n].get("sample_ms", 1000*n/p["fs"])
                pts.append((x(t), y(samples[n])))
        if len(pts) >= 2:
            cv.create_line(*pts, width=1.5, fill=color)
    if adc:
        curve(other, 0, app.WARN)
        ripple = f"{row['ripple_mv']:.3f} mV" if row["ripple_mv"] >= 0 else "—"
        info = f"ADC · {row['bits']} bit   采样误差 RMS {row['adc_rms_mv']:.3f} mV   尾段峰峰值 {ripple}   蓝线输出 / 橙线采样"
    else:
        info = (f"偏差 {row['peak_pct']:.2f}%    {row['min_v']:.3f} – {row['max_v']:.3f} V"
                f"   输入 {row['sag_v']:g} V   负载 {row['load_ohm']:.4g} Ω   PWM {row['delay']:g} 拍"
                f"   L {row['l_uh']:.5g} µH   C {row['c_uf']:.5g} µF   DCR {row['dcr']:.5g} Ω")
    curve(values, 1, app.ACCENT)
    if app.table_font.measure(info) > w - 10:
        info = info.split("   L ")[0].split("   蓝线")[0]
    cv.create_text(4, 0, text=info, anchor="nw", font=font, fill=app.TEXT_PRIMARY)
    if row["stop_sample"]:
        cv.create_text(right-4, bottom, text="提前停止", anchor="se", font=font, fill=app.DANGER)
