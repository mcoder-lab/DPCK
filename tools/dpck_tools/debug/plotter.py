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
    """Unwrap phase sequence in degrees so adjacent jumps stay within [-180, +180)."""
    if not raw_phases:
        return []
    unwrapped = [float(raw_phases[0])]
    for raw in raw_phases[1:]:
        prev = unwrapped[-1]
        delta = ((float(raw) - prev + 180.0) % 360.0) - 180.0
        unwrapped.append(prev + delta)
    return unwrapped


def ordered_sweep(points: Sequence[FraPoint]) -> List[FraPoint]:
    """Sort a single sweep and unwrap before interpolating in log frequency."""
    pts = sorted(points, key=lambda p: p.freq_hz)
    for pt in pts:
        if not (math.isfinite(pt.freq_hz) and pt.freq_hz > 0.0 and math.isfinite(pt.mag_db) and math.isfinite(pt.phase_deg)):
            raise ValueError("FRA points must have finite positive freq_hz and finite mag/phase")

    if any(a.freq_hz == b.freq_hz for a, b in zip(pts, pts[1:])):
        raise ValueError("Duplicate FRA frequency: provide one sweep with unique frequencies")
    phases = _unwrap_phases_deg([p.phase_deg for p in pts])
    return [FraPoint(p.freq_hz, p.mag_db, phase) for p, phase in zip(pts, phases)]


def _cross_frequency(a, b, t):
    if t == 0.0 or t == 1.0:
        return a if t == 0.0 else b
    return 10.0 ** (math.log10(a) + t * (math.log10(b) - math.log10(a)))


def gain_crossings(points: Sequence[FraPoint]) -> list[dict]:
    """All in-band 0 dB intersections. Exact samples occur once, even at a touch."""
    return _gain_crossings(ordered_sweep(points))


def _gain_crossings(pts):
    results = []
    for i, a in enumerate(pts):
        b = pts[i + 1] if i + 1 < len(pts) else None
        if a.mag_db == 0.0:
            frequency, phase = a.freq_hz, a.phase_deg
            left = pts[i - 1].mag_db if i else None
            right = b.mag_db if b else None
            if left == 0.0 or right == 0.0:
                direction = "plateau"
            elif left is None or right is None:
                direction = "endpoint"
            elif (left > 0) == (right > 0):
                direction = "touch"
            else:
                direction = "falling" if left > 0 else "rising"
        elif b and ((a.mag_db < 0 < b.mag_db) or (a.mag_db > 0 > b.mag_db)):
            t = -a.mag_db / (b.mag_db - a.mag_db)
            frequency = _cross_frequency(a.freq_hz, b.freq_hz, t)
            phase = a.phase_deg + t * (b.phase_deg - a.phase_deg)
            direction = "falling" if a.mag_db > 0 else "rising"
        else:
            continue
        results.append({"fc_hz": frequency, "phase_at_fc_deg": phase, "direction": direction,
                        "phase_margin_deg": 180.0 - ((-phase) % 360.0)})
    return results


def analyze_bode(points: Sequence[FraPoint]) -> Dict[str, Optional[float]]:
    """Legacy first-crossing summary for a negative-feedback loop gain."""
    pts = ordered_sweep(points)
    return _first_summary(pts, _gain_crossings(pts))


def _first_summary(pts, crossings):
    first = crossings[0] if crossings else {}
    f_180_hz: Optional[float] = None
    gm_db: Optional[float] = None

    for idx in range(len(pts) - 1):
        a, b = pts[idx], pts[idx + 1]
        pa, pb = a.phase_deg, b.phase_deg
        target_phase = 180.0 + 360.0 * math.ceil((min(pa, pb) - 180.0) / 360.0)
        if target_phase <= max(pa, pb):
            t = 0.0 if pa == pb else (target_phase - pa) / (pb - pa)
            f_180_hz = _cross_frequency(a.freq_hz, b.freq_hz, t)
            gm_db = -(a.mag_db + t * (b.mag_db - a.mag_db))
            break

    return {
        "fc_hz": first.get("fc_hz"),
        "phase_at_fc_deg": first.get("phase_at_fc_deg"),
        "phase_margin_deg": first.get("phase_margin_deg"),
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


def bode_report(points, response="loop", fs=None):
    """Separate plant measurements from loop margins and retain every gain crossing."""
    return _bode_report(ordered_sweep(points), response, fs)


def _bode_report(pts, response, fs):
    if not pts or response not in ("plant", "loop", "predicted"):
        raise ValueError("Expected a non-empty plant, loop or predicted sweep")
    if fs is not None and (not math.isfinite(fs) or pts[-1].freq_hz >= fs / 2):
        raise ValueError("Sampling rate must be finite and exceed twice the highest frequency")
    report = {"response": response, "fs_hz": fs, "points": [vars(p) for p in pts],
              "warnings": [], "crossings": []}
    if response == "plant":
        return report
    crossings = _gain_crossings(pts)
    report["crossings"] = crossings
    report["first_crossing_summary"] = _first_summary(pts, crossings)
    if fs is not None:
        for row in crossings:
            row["pm_plus_one_sample_deg"] = row["phase_margin_deg"] - 360.0 * row["fc_hz"] / fs
    if not crossings:
        report["warnings"].append("No 0 dB crossing in the sweep. Extend the frequency range.")
    elif len(crossings) > 1:
        report["warnings"].append("Multiple 0 dB intersections. A single phase margin can be misleading.")
    if any(row["direction"] in ("touch", "endpoint", "plateau") for row in crossings):
        report["warnings"].append("Non-isolated or boundary intersection. Refine the sweep.")
    if fs is not None and any(row["pm_plus_one_sample_deg"] <= 0.0 for row in crossings):
        report["warnings"].append("At least one phase reserve is nonpositive with one additional sample of delay.")
    return report


def _crossing_table(report):
    if report["response"] == "plant":
        return "<p>Plant response only. Loop margins require a controller.</p>"
    summary = report["first_crossing_summary"]
    gm = summary["gain_margin_db"]
    gm_str = f"{gm:.2f} dB at {summary['f_180_hz']:.2f} Hz" if gm is not None else "N/A in band"
    warnings = "".join(f'<p class="warning">{html.escape(msg)}</p>' for msg in report["warnings"])
    rows = []
    for row in report["crossings"]:
        delay = row.get("pm_plus_one_sample_deg")
        delay_str = f"{delay:.2f}°" if delay is not None else "N/A"
        rows.append(f"<tr><td>{row['fc_hz']:.2f} Hz</td><td>{row['direction']}</td>"
                    f"<td>{row['phase_margin_deg']:.2f}°</td><td>{delay_str}</td></tr>")
    return (warnings + "<table><thead><tr><th>0 dB</th><th>Direction</th><th>Phase Margin</th>"
            "<th>With one extra sample of delay</th></tr></thead><tbody>" + "".join(rows)
            + "</tbody></table><p>Gain Margin at first phase crossing = " + gm_str
            + "</p><p>Estimates within the sampled band only. These values do not establish closed-loop stability.</p>")


def render_bode_html(points: Sequence[FraPoint], title: str = "DPCK FRA Bode Analysis", *,
                     response="loop", fs=None) -> str:
    """Render a self-contained offline SVG/HTML Bode plot (magnitude + phase)."""
    pts = ordered_sweep(points)
    report = _bode_report(pts, response, fs)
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
        for crossing in report["crossings"]:
            gx = x_map(math.log10(crossing["fc_hz"]))
            grid.append(f'<line x1="{gx:.1f}" x2="{gx:.1f}" y1="{mt}" y2="{mt+ph}" '
                        'stroke="#64748b" stroke-dasharray="3,4"/>')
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

    kind = {"plant": "Plant response", "loop": "Loop gain",
            "predicted": "Predicted loop gain · f32 controller"}[response]
    rate = f" · Sampling rate {fs:g} Hz" if fs is not None else ""
    return (
        "<!DOCTYPE html><html><head><meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'>"
        f"<title>{html.escape(title)}</title>"
        "<style>body{font:16px/1.5 'Segoe UI',sans-serif;margin:24px auto;max-width:930px;"
        "padding:0 16px;color:#0f172a}svg{max-width:100%;height:auto}table{border-collapse:collapse;"
        "font-variant-numeric:tabular-nums;width:100%}td,th{padding:8px;border-bottom:1px solid #cbd5e1;"
        "text-align:left}th{background:#eff6ff}.warning{padding:10px;background:#fffbeb;color:#92400e}</style>"
        "</head><body>"
        f"<h1>{html.escape(title)}</h1>"
        f"<p>{kind} · {len(pts)} points{rate}</p>"
        + _crossing_table(report)
        + "<h3>幅频响应 Magnitude (dB)</h3>"
        + make_panel([p.mag_db for p in pts], "dB", 0.0, "#0b5cab")
        + "<h3>相频响应 Phase (deg)</h3>"
        + make_panel([p.phase_deg for p in pts], "deg", -180.0, "#dc2626")
        + "</body></html>"
    )
