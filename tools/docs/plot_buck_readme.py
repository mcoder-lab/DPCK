# SPDX-License-Identifier: Apache-2.0
"""Render the README from the default and --peak-weight 8 Buck --robust runs."""

import argparse
import csv
import json
from pathlib import Path


def trace(folder):
    report = json.loads((folder / "report.json").read_text(encoding="utf-8"))
    if not report.get("winner") or "robust" not in report:
        raise ValueError("Expected an accepted --robust report")
    design = next(d for d in report["designs"] if d["id"] == report["winner"])
    corner = report["stress"]["shown"]["combined"]
    with (folder / "stress-combined.csv").open(encoding="utf-8") as f:
        points = [(float(r["time_ms"]), float(r["vout_v"])) for r in csv.DictReader(f)]
    if len(points) != 3000 or corner["design"] != design["id"]:
        raise ValueError("Incomplete or mismatched trace")
    return report, design, corner, points


def render(a, b):
    runs = [trace(a), trace(b)]
    for report, design, case, points in runs:
        p = report["parameters"]
        if (p["vin"], p["vout"], p["fs"], p["load"], case["sag_v"], case["load_ohm"]) != (48, 12, 100000, 2, 43.2, 1.6):
            raise ValueError("Use the default 48 V Buck experiment")
        if (p != runs[0][0]["parameters"]
                or report["stress"]["settings"] != runs[0][0]["stress"]["settings"]
                or report["stress"]["window_ticks"] != 1000
                or any(case[k] != runs[0][2][k] for k in ("case", "l_uh", "c_uf", "dcr", "delay", "bits"))
                or any(report["robust"]["settings"][k] != runs[0][0]["robust"]["settings"][k]
                       for k in ("esr_mohm", "dead_ns", "pwm_bits", "jitter_pct"))):
            raise ValueError("The two worst cases must have the same plant, timing and disturbance")
        if [t for t, _ in points] != [t for t, _ in runs[0][3]]:
            raise ValueError("Trace time bases do not match")
        peak = max(abs(v - 12) for t, v in points if t > 10)
        if abs(100*peak/12-design["peak_pct"]) > 1e-6 or not all(10 <= v <= 14 for _, v in points):
            raise ValueError("Trace does not show the reported peak or no longer fits the axes")
    if ([(d["fc"], d["pm"]) for _, d, _, _ in runs] != [(1000, 80), (2500, 80)]
            or [r[0]["robust"]["settings"]["peak_weight"] for r in runs] != [1, 8]):
        raise ValueError("Expected balanced and peak-weighted designs in that order")
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1120 400" width="1120" height="400" role="img" aria-labelledby="title desc">',
           '<title id="title">DPCK · 48 V to 12 V Buck simulation at 100 kHz</title>',
           '<desc id="desc">Output voltage around the simultaneous input sag and load increase, then recovery. Two 2P2Z designs, same plant and noise.</desc>',
           '<rect width="1120" height="400" rx="16" fill="#0b192b"/>',
           '<g font-family="Segoe UI, Arial, sans-serif" fill="#eff6ff">']
    add = svg.append

    def text(x, y, label, size=17, color="#b4c9de", anchor="start", weight=400):
        add(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}" text-anchor="{anchor}" font-weight="{weight}">{label}</text>')

    def line(x, y, x2, y2, color="#253950", width=1, dash="none"):
        add(f'<path d="M{x} {y}L{x2} {y2}" stroke="{color}" stroke-width="{width}" stroke-dasharray="{dash}"/>')

    colors = ("#82b6ff", "#44e4c3")
    text(32, 43, "BUCK", 23, colors[1], weight=700)
    text(117, 43, "48 V → 12 V   ·   100 kHz", 22, "#f3f7fe", weight=600)
    for j, x in enumerate((677, 889)):
        line(x, 35, x+40, 35, colors[j], 3.5, "8 4" if j == 0 else "none")
        text(x+52, 42, ("1.0 kHz" if not j else "2.5 kHz")+"  /  80°", 19, colors[j], weight=600)
    line(30, 64, 1090, 64)
    line(559, 88, 559, 366)
    for i, edge in enumerate((10, 20)):
        left = 84 + i*550
        right = left+452
        label = ("48 → 43.2 V     ·     2 → 1.6 Ω", "43.2 → 48 V     ·     1.6 → 2 Ω")[i]
        text(left-48, 105, f"{edge} ms", 20, "#8fa7c1", weight=600)
        text(left+54, 105, label, 20, "#f3f7fe", weight=600)
        for v in range(10, 15):
            y = 240-(v-12)*50
            line(left, y, right, y, "#55708c" if v == 12 else "#253950")
            text(left-10, y+6, f"{v} V", 16, anchor="end")
        for k in range(5):
            x = left+45+90*k
            line(x, 140, x, 340, "#98aec6" if k == 0 else "#253950", dash="4 4" if k == 0 else "none")
            text(x, 371, f"{k*.2:g}", 16, anchor="middle")
        text(right, 371, "ms", 16, anchor="end")
        for j, (_, _, _, points) in enumerate(runs):
            part = [(left+45+(t-edge)*450, 240-(v-12)*50, v) for t, v in points if edge-.1 <= t <= edge+.9]
            coords = " ".join(f"{x:.1f},{y:.1f}" for x, y, _ in part)
            dash = ' stroke-dasharray="8 4"' if not j else ''
            add(f'<polyline points="{coords}" fill="none" stroke="{colors[j]}" stroke-width="3.2" stroke-linejoin="round"{dash}/>')
            x, y, v = (max if i else min)(part, key=lambda p: p[2])
            add(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.5" fill="{colors[j]}"/>')
            label_x = left+280
            label_y = (153 if i else 332) + (1 if i else -1)*30*j
            line(round(x+6), round(y), label_x-45, label_y-6, colors[j], 1, "2 3")
            text(label_x-36, label_y, f"{v:.2f} V", 18, colors[j], weight=600)
    return "\n".join(svg + ["</g>", "</svg>", ""])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("balanced", type=Path)
    parser.add_argument("peak", type=Path)
    parser.add_argument("--out", type=Path, default=Path("docs/assets/buck-comparison.svg"))
    args = parser.parse_args()
    args.out.write_text(render(args.balanced, args.peak), encoding="utf-8", newline="\n")
