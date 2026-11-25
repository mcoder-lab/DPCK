# SPDX-License-Identifier: Apache-2.0
"""Zero-dependency waveform / Bode analyzer and self-contained offline SVG/HTML renderer."""

import html
import math
from typing import Dict, List, Optional, Sequence

from .protocol import FraPoint, ScopeFrame

PALETTE = ("#0b5cab", "#dc2626", "#15803d", "#9333ea")


def analyze_scope(frame: ScopeFrame, names: Optional[Sequence[str]] = None) -> List[Dict[str, float]]:
    """Compute per-channel summary metrics (min, max, mean, final, peak-to-peak)."""
    if not frame.channels:
        raise ValueError("ScopeFrame contains no channels")
    stats = []
    for idx, ch in enumerate(frame.channels):
        if not ch:
            raise ValueError(f"ScopeFrame channel {idx} is empty")
        label = names[idx] if names and idx < len(names) else f"CH{idx}"
        lo = min(ch)
        hi = max(ch)
        mean = sum(ch) / len(ch)
        stats.append({
            "name": label,
            "min": lo,
            "max": hi,
            "mean": mean,
            "final": ch[-1],
            "vpp": hi - lo,
            "trigger_val": ch[min(max(0, frame.pre_trigger), len(ch) - 1)],
        })
    return stats


def _unwrap_phases_deg(raw_phases: Sequence[float]) -> List[float]:
    """Unwrap phase sequence in degrees so adjacent jumps stay within (-180, +180]."""
    if not raw_phases:
        return []
    unwrapped = [float(raw_phases[0])]
    for raw in raw_phases[1:]:
        prev = unwrapped[-1]
        delta = ((float(raw) - prev + 180.0) % 360.0) - 180.0
        unwrapped.append(prev + delta)
    return unwrapped


def analyze_bode(points: Sequence[FraPoint]) -> Dict[str, Optional[float]]:
    """Interpolate gain crossover frequency (0 dB), phase margin, and gain margin with unwrapped phase."""
    pts = sorted(points, key=lambda p: p.freq_hz)
    for pt in pts:
        if not (math.isfinite(pt.freq_hz) and pt.freq_hz > 0.0 and math.isfinite(pt.mag_db) and math.isfinite(pt.phase_deg)):
            raise ValueError("FRA points must have finite positive freq_hz and finite mag/phase")

    phases = _unwrap_phases_deg([p.phase_deg for p in pts])
    fc_hz: Optional[float] = None
    phase_at_fc: Optional[float] = None
    pm_deg: Optional[float] = None
    f_180_hz: Optional[float] = None
    gm_db: Optional[float] = None

    for idx in range(len(pts) - 1):
        a, b = pts[idx], pts[idx + 1]
        pa, pb = phases[idx], phases[idx + 1]
        if fc_hz is None and ((a.mag_db >= 0.0 >= b.mag_db) or (a.mag_db <= 0.0 <= b.mag_db)):
            dm = b.mag_db - a.mag_db
            t = 0.0 if abs(dm) < 1e-12 else (0.0 - a.mag_db) / dm
            fc_hz = 10.0 ** (math.log10(a.freq_hz) + t * (math.log10(b.freq_hz) - math.log10(a.freq_hz)))
            phase_at_fc = pa + t * (pb - pa)
            pm_deg = 180.0 + phase_at_fc
        if f_180_hz is None:
            for target_phase in (-180.0, 180.0):
                if (pa >= target_phase >= pb) or (pa <= target_phase <= pb):
                    dp = pb - pa
                    t = 0.0 if abs(dp) < 1e-12 else (target_phase - pa) / dp
                    f_180_hz = 10.0 ** (math.log10(a.freq_hz) + t * (math.log10(b.freq_hz) - math.log10(a.freq_hz)))
                    mag_at_180 = a.mag_db + t * (b.mag_db - a.mag_db)
                    gm_db = -mag_at_180
                    break

    return {
        "fc_hz": fc_hz,
        "phase_at_fc_deg": phase_at_fc,
        "phase_margin_deg": pm_deg,
        "f_180_hz": f_180_hz,
        "gain_margin_db": gm_db,
        "f_min_hz": pts[0].freq_hz if pts else None,
        "f_max_hz": pts[-1].freq_hz if pts else None,
        "point_count": len(pts),
    }


def _svg_polyline(xs: Sequence[float], ys: Sequence[float], color: str, width: float = 2.0) -> str:
    pts = " ".join(f"{x:.1f},{y:.1f}" for x, y in zip(xs, ys))
    return f'<polyline fill="none" stroke="{color}" stroke-width="{width}" points="{pts}" />'


def render_scope_html(
    frame: ScopeFrame,
    names: Optional[Sequence[str]] = None,
    title: str = "DPCK Scope Waveform Capture",
) -> str:
    """Render a self-contained offline HTML report with crisp SVG multi-channel waveforms."""
    stats = analyze_scope(frame, names)
    dt_ms = (1000.0 * max(1, frame.decimation)) / max(frame.fs_hz, 1.0)
    w, h = 920, 320
    ml, mr, mt, mb = 64, 24, 24, 42
    pw, ph = w - ml - mr, h - mt - mb

    charts = []
    for idx, ch in enumerate(frame.channels):
        label = stats[idx]["name"]
        color = PALETTE[idx % len(PALETTE)]
        lo, hi = min(ch), max(ch)
        span = hi - lo if abs(hi - lo) > 1e-9 else max(1.0, abs(hi) * 0.2 + 1.0)
        lo_p, hi_p = lo - 0.08 * span, hi + 0.08 * span
        xs = [ml + pw * (i / max(1, len(ch) - 1)) for i in range(len(ch))]
        ys = [mt + ph * (1.0 - (v - lo_p) / (hi_p - lo_p)) for v in ch]
        trig_x = ml + pw * (frame.pre_trigger / max(1, len(ch) - 1))

        grid = []
        for g in range(5):
            gy = mt + ph * g / 4.0
            gv = hi_p - (hi_p - lo_p) * g / 4.0
            grid.append(f'<line x1="{ml}" y1="{gy:.1f}" x2="{ml+pw}" y2="{gy:.1f}" stroke="#e2e8f0" />')
            grid.append(f'<text x="{ml-8}" y="{gy+4:.1f}" text-anchor="end" font-size="11" fill="#475569">{gv:.3g}</text>')
        for g in range(6):
            gx = ml + pw * g / 5.0
            t_ms = (g / 5.0) * (len(ch) - 1) * dt_ms - frame.pre_trigger * dt_ms
            grid.append(f'<line x1="{gx:.1f}" y1="{mt}" x2="{gx:.1f}" y2="{mt+ph}" stroke="#f1f5f9" />')
            grid.append(f'<text x="{gx:.1f}" y="{mt+ph+18}" text-anchor="middle" font-size="11" fill="#475569">{t_ms:+.2f} ms</text>')

        svg = (
            f'<h3>{html.escape(label)}</h3>'
            f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" style="background:#fff;border:1px solid #cbd5e1">'
            + "".join(grid)
            + f'<line x1="{trig_x:.1f}" y1="{mt}" x2="{trig_x:.1f}" y2="{mt+ph}" stroke="#f59e0b" stroke-dasharray="5,4" stroke-width="1.5" />'
            + _svg_polyline(xs, ys, color)
            + f'<rect x="{ml}" y="{mt}" width="{pw}" height="{ph}" fill="none" stroke="#64748b" />'
            + "</svg>"
        )
        charts.append(svg)

    rows = "".join(
        f"<tr><td>{html.escape(s['name'])}</td><td>{s['min']:.5g}</td><td>{s['max']:.5g}</td>"
        f"<td>{s['mean']:.5g}</td><td>{s['final']:.5g}</td><td>{s['vpp']:.5g}</td><td>{s['trigger_val']:.5g}</td></tr>"
        for s in stats
    )
    return (
        "<!DOCTYPE html><html><head><meta charset='utf-8'>"
        f"<title>{html.escape(title)}</title>"
        "<style>body{font-family:'Segoe UI','Microsoft YaHei',sans-serif;margin:24px;color:#0f172a;background:#f8fafc}"
        "table{border-collapse:collapse;background:#fff;margin:12px 0 20px 0;font-size:13px}"
        "th,td{border:1px solid #cbd5e1;padding:6px 12px;text-align:right}th{background:#e8f1fa;color:#0f3d6e}td:first-child,th:first-child{text-align:left}"
        "</style></head><body>"
        f"<h1>{html.escape(title)}</h1>"
        f"<p>Fs = <b>{frame.fs_hz:.1f} Hz</b> · Decimation = <b>{frame.decimation}</b> · "
        f"Depth = <b>{frame.depth}</b> · Pre-trigger = <b>{frame.pre_trigger}</b> · "
        f"Trigger level = <b>{frame.trigger_level:.4g}</b>（橙色虚线为触发时刻 t = 0 ms）</p>"
        "<table><tr><th>通道</th><th>Min</th><th>Max</th><th>Mean</th><th>Final</th><th>Vpp</th><th>@Trigger</th></tr>"
        f"{rows}</table>"
        + "".join(charts)
        + "</body></html>"
    )


def render_bode_html(points: Sequence[FraPoint], title: str = "DPCK FRA Bode Analysis") -> str:
    """Render a self-contained offline SVG/HTML Bode plot (magnitude + phase)."""
    pts = sorted(points, key=lambda p: p.freq_hz)
    summary = analyze_bode(pts)
    w, h = 920, 290
    ml, mr, mt, mb = 64, 24, 24, 42
    pw, ph = w - ml - mr, h - mt - mb

    log_f = [math.log10(max(p.freq_hz, 1e-6)) for p in pts]
    f_lo, f_hi = math.floor(min(log_f)), math.ceil(max(log_f))
    if f_hi <= f_lo:
        f_hi = f_lo + 1

    def x_map(lf: float) -> float:
        return ml + pw * (lf - f_lo) / (f_hi - f_lo)

    def make_panel(values: Sequence[float], y_unit: str, ref_y: float, color: str) -> str:
        lo, hi = min(min(values), ref_y - 5.0), max(max(values), ref_y + 5.0)
        span = hi - lo if abs(hi - lo) > 1e-6 else 20.0
        lo_p, hi_p = lo - 0.08 * span, hi + 0.08 * span
        xs = [x_map(lf) for lf in log_f]
        ys = [mt + ph * (1.0 - (v - lo_p) / (hi_p - lo_p)) for v in values]
        ref_px = mt + ph * (1.0 - (ref_y - lo_p) / (hi_p - lo_p))
        grid = []
        for g in range(5):
            gy = mt + ph * g / 4.0
            gv = hi_p - (hi_p - lo_p) * g / 4.0
            grid.append(f'<line x1="{ml}" y1="{gy:.1f}" x2="{ml+pw}" y2="{gy:.1f}" stroke="#e2e8f0" />')
            grid.append(f'<text x="{ml-8}" y="{gy+4:.1f}" text-anchor="end" font-size="11" fill="#475569">{gv:.1f} {y_unit}</text>')
        for dec in range(f_lo, f_hi + 1):
            gx = x_map(float(dec))
            grid.append(f'<line x1="{gx:.1f}" y1="{mt}" x2="{gx:.1f}" y2="{mt+ph}" stroke="#cbd5e1" />')
            grid.append(f'<text x="{gx:.1f}" y="{mt+ph+18}" text-anchor="middle" font-size="11" fill="#475569">{10**dec:g} Hz</text>')
        dots = "".join(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="3" fill="{color}" />' for x, y in zip(xs, ys))
        return (
            f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" style="background:#fff;border:1px solid #cbd5e1;margin-bottom:14px">'
            + "".join(grid)
            + f'<line x1="{ml}" y1="{ref_px:.1f}" x2="{ml+pw}" y2="{ref_px:.1f}" stroke="#f59e0b" stroke-dasharray="5,4" />'
            + _svg_polyline(xs, ys, color)
            + dots
            + f'<rect x="{ml}" y="{mt}" width="{pw}" height="{ph}" fill="none" stroke="#64748b" />'
            + "</svg>"
        )

    fc_str = f"{summary['fc_hz']:.2f} Hz" if summary["fc_hz"] is not None else "N/A"
    pm_str = f"{summary['phase_margin_deg']:.2f} deg" if summary["phase_margin_deg"] is not None else "N/A"
    gm_str = f"{summary['gain_margin_db']:.2f} dB" if summary["gain_margin_db"] is not None else "N/A"

    return (
        "<!DOCTYPE html><html><head><meta charset='utf-8'>"
        f"<title>{html.escape(title)}</title>"
        "<style>body{font-family:'Segoe UI','Microsoft YaHei',sans-serif;margin:24px;color:#0f172a;background:#f8fafc}</style>"
        "</head><body>"
        f"<h1>{html.escape(title)}</h1>"
        f"<p>Points = <b>{summary['point_count']}</b> · "
        f"Crossover fc = <b>{fc_str}</b> · Phase Margin = <b>{pm_str}</b> · Gain Margin = <b>{gm_str}</b></p>"
        "<h3>幅频响应 Magnitude (dB)</h3>"
        + make_panel([p.mag_db for p in pts], "dB", 0.0, "#0b5cab")
        + "<h3>相频响应 Phase (deg)</h3>"
        + make_panel([p.phase_deg for p in pts], "deg", -180.0, "#dc2626")
        + "</body></html>"
    )
