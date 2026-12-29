# SPDX-License-Identifier: Apache-2.0
"""Independent ZOH, sample timing, ADC and feedback tests for the Buck C stress probe."""

import argparse
import csv
import json
from pathlib import Path
import sys
import tempfile

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from dpck_tools.lab.study import Buck, analyze, save  # noqa: E402
from dpck_tools.lab.runner import build_probe  # noqa: E402
from dpck_tools.lab.stress import Stress, Experiment  # noqa: E402


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def model(row, active):
    """Integrate via eigendecomposition, independent of the lab's Taylor series."""
    v = row["sag_v"] if active else 48.
    r = row["load_ohm"] if active else 2.
    di, dv = 10 / row["l_uh"], 10 / row["c_uf"]
    a = np.array([[-row["dcr"]*di, -di], [dv, -dv/r]])
    eig, vec = np.linalg.eig(a)
    steady = np.linalg.solve(a, [-v*di, 0.])
    f = np.real_if_close((vec * np.exp(eig)) @ np.linalg.inv(vec))
    partial = np.real_if_close((vec * np.exp(eig * (1 - row["delay"] % 1))) @ np.linalg.inv(vec))
    return f, (partial - f) @ steady, (np.eye(2) - partial) @ steady


def reference_radius(row, cfg, active):
    f, older, newer = model(row, active)

    def num(g):
        return [g[1], f[1, 0] * g[0] - f[0, 0] * g[1]]

    top = np.polyadd([*num(newer), 0.], num(older))
    bottom = np.convolve([1., -np.trace(f), np.linalg.det(f)], [1., *cfg["a"]])
    char = np.polyadd(np.r_[bottom, np.zeros(1 + int(row["delay"]))], np.convolve(top, cfg["b"]))
    return max(abs(np.roots(char)))


def check_trace(samples, row, ticks, cfg):
    """Use actual controller commands to verify the plant and applied duty at every tick."""
    values = {k: np.array([s[k] for s in samples]) for k in samples[0]}
    n = np.arange(3*ticks)
    np.testing.assert_array_equal(values["phase"], n // ticks)
    np.testing.assert_allclose(values["time_ms"], (n+1)*.01, rtol=0, atol=1e-12)
    v, i = values["vout_v"], values["il_a"]
    before = np.column_stack((np.r_[6., i[:-1]], np.r_[12., v[:-1]]))
    np.testing.assert_allclose(values["sample_v"], before[:, 1], atol=1e-12, rtol=0)
    expected = before[:, 1]
    if row["bits"]:
        seed, noise = 2027, []
        for _ in n:
            seed = (1664525 * seed + 1013904223) % 2**32
            noise.append(.75 * (2*(seed+.5)/2**32 - 1))
        expected = np.clip(np.floor(expected*4095/18 + noise + .5), 0, 4095) * 18 / 4095
    np.testing.assert_allclose(values["adc_v"], expected, rtol=0, atol=1e-12)
    # Independently replay the unclipped float32 compensator on the winning traces.
    # Check that the sampled, quantized value actually drives the duty command.
    a, b = (np.array(cfg[key], dtype=np.float32) for key in ("a", "b"))
    memory = np.zeros_like(a)
    bias = np.float32(.26875)
    commands = []
    for error in (12 - expected).astype(np.float32):
        delta = b[0] * error + memory[0]
        commands.append(bias + delta)
        update = b[1:] * error - a * delta
        update[:-1] += memory[1:]
        memory = update
    np.testing.assert_array_equal(values["command"].astype(np.float32), commands)
    lag = int(row["delay"])
    frac = row["delay"] - lag
    history = np.r_[np.full(lag+1, float(np.float32(0.26875))), values["command"]]
    old, new = history[n], history[n+1]
    np.testing.assert_allclose(values["mean_duty"], old*frac + new*(1-frac), rtol=0, atol=1e-12)
    for active in (False, True):
        idx = (values["phase"] == 1) == active
        f, ga, gb = model(row, active)
        predicted = before[idx] @ f.T + np.outer(old[idx], ga) + np.outer(new[idx], gb)
        np.testing.assert_allclose(np.column_stack((i[idx], v[idx])), predicted, atol=5e-10, rtol=0)
    np.testing.assert_allclose(row["peak_pct"], max(abs(v[ticks:] - 12))*100/12, atol=1e-10, rtol=0)
    for key, segment in (("attack_ms", v[ticks:2*ticks]), ("release_ms", v[2*ticks:])):
        outside = np.flatnonzero(abs(segment-12.) > .12)
        recovery = (outside[-1]+2)*.01 if len(outside) else 0
        require(abs(recovery - row[key]) < 1e-9, f"Bad recovery in {key}")


def verify(summary):
    lab = summary["stress"]
    require(summary["winner"] and summary["accepted"] >= 1, "No robust design")
    best = summary["designs"][summary["winner"]-1]
    original = summary["designs"][lab["step_best"]-1]
    require(len(lab["rows"]) == 765 and lab["cases_per_design"] == 85, "Incomplete sweep")
    require(original["peak_pct"] > 18 and original["stress_failed"], "Lost disturbance counterexample")
    require(9.8 < best["peak_pct"] < 10.2 and best["recovery_ms"] < 2, "Transient response drift")
    require(best["worst_overshoot"] < 30 and best["worst_ms"] <= 10, "Reference step constraint lost")
    for d in summary["designs"]:
        part = [r for r in lab["rows"] if r["design"] == d["id"]]
        if not part:
            require("reason" in d, "Unscreened candidate accepted")
            continue
        require(len(part) == 85, "Missing corner")
        require(bool(d.get("reason")) == any(r["failure"] for r in part), "Unsafe candidate ranking")
        for r in part:
            ref = max(reference_radius(r, d["controller"], active) for active in (False, True))
            require(abs(r["rho"] - ref) < 1e-8, f"Incorrect delayed poles {r}")
    require(set(lab["traces"]) == {"load", "line", "adc", "pwm", "combined"}, "Missing waveform")
    for name, samples in lab["traces"].items():
        check_trace(samples, lab["shown"][name], 1000, best["controller"])
    require(2 < lab["shown"]["adc"]["adc_rms_mv"] < 3, "ADC noise missing")
    require(lab["shown"]["pwm"]["peak_pct"] > lab["shown"]["load"]["peak_pct"], "PWM delay missing")
    require(len(lab["envelope"]) == 12 and all(row["count"] == 27 and row["failed"] == 0
                                               for row in lab["envelope"]), "Wrong tolerance envelope")


def edge_cases(exe, item):
    def run(**settings):
        ex = Experiment(Buck(), Stress(l_pct=0, c_pct=0, dcr_pct=0, **settings))
        return ex.measure(exe, item)
    baseline = run(pwm_delay=4)
    require(baseline == run(pwm_delay=4), "Seeded repeats disagree")
    require(baseline[2]["adc_rms_mv"] != run(seed=20)[2]["adc_rms_mv"], "Seed has no effect")
    require(any(r["adc_clips"] > 0 and "adc" in r["failure"] for r in run(adc_range=12.01)),
            "ADC overrange must invalidate results")
    ideal = run(pwm_delay=0, load_pct=0, sag_pct=0, adc_bits=0, noise_lsb=0)
    require(len(ideal) == 5 and all(r["adc_rms_mv"] == 0 and r["peak_pct"] < .001 for r in ideal),
            "Disturbance-free equilibrium drift")
    require(any("duty" in r["failure"] or "cutoff" in r["failure"] for r in run(sag_pct=90)),
            "Infeasible input must be rejected")


def check_studio(result, rejected):
    """Render the real C traces, then replace the recommendation with a rejected case."""
    import tkinter as tk
    from unittest.mock import patch
    from dpck_tools.studio import app

    root = tk.Tk()
    errors = []
    root.report_callback_exception = lambda _, exc, tb: errors.append(exc)
    with patch.object(app, "load_preferences", return_value={}):
        ui = app.DPCKStudioApp(root)
    try:
        root.geometry("1600x1000")
        ui.notebook.select(ui.tab_lab)
        root.update()
        lab = ui.lab
        lab._show(result)
        root.update()
        require(lab.details.winfo_ismapped() and len(lab.view["values"]) == 6, "Missing transient controls")
        for idx in range(6):
            lab.view.current(idx)
            lab.view.event_generate("<<ComboboxSelected>>")
            root.update()
            require(len(lab.plot.find_all()) >= 8, f"Empty waveform {idx}")
        lab.details.invoke()
        root.update()
        dialog = next(w for w in lab.panel.winfo_children() if isinstance(w, tk.Toplevel))
        tabs = next(w for w in dialog.winfo_children() if w.winfo_class() == "TNotebook")
        counts = [len(w.get_children()) for page in tabs.winfo_children()
                  for w in page.winfo_children() if w.winfo_class() == "Treeview"]
        require(counts == [12, 85], "Missing tolerance rows")
        dialog.destroy()
        lab.invalidate()
        lab._show(rejected)
        root.update()
        require(len(lab.view["values"]) == 5 and not lab.result[0]["winner"], "Stale recommendation")
        lab.fields["vin"].set("36")
        require(not lab.result and str(lab.export["state"]) == "disabled", "Stale report")
        require(not errors, f"Tk errors: {errors}")
        print("Studio passed: 6 waveforms, 12 tolerance groups, 85 scenarios and rejected design")
    finally:
        ui.session.cleanup()
        root.destroy()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator")
    parser.add_argument("--studio", action="store_true", help="Render results on a desktop with Tk")
    args = parser.parse_args()
    result = analyze(Buck(), generator=args.generator, stress=Stress())
    verify(result[0])
    with tempfile.TemporaryDirectory() as tmp:
        edge_cases(build_probe(Path(tmp) / "probe", args.generator), result[0]["designs"][result[0]["winner"]-1])
        target = Path(tmp) / "tuned"
        save(result, target)
        report = json.loads((target / "report.json").read_text(encoding="utf-8"))
        require(report["winner"] and (target / "buck_lab.h").exists(), "Missing controller")
        for name, count in (("stress", 765), ("tolerance", 12), ("stress-combined", 3000)):
            with (target / f"{name}.csv").open(encoding="utf-8") as f:
                require(sum(1 for _ in csv.DictReader(f)) == count, f"Wrong row count in {name}")
        # A step-only winner fails under line and load changes. Keep diagnostics without a header.
        rejected = analyze(Buck(fc=500, pm=70), "check", generator=args.generator, stress=Stress())
        fail = Path(tmp) / "rejected"
        save(rejected, fail)
        require(not rejected[0]["winner"] and not (fail / "buck_lab.h").exists(), "Exported failed design")
        require((fail / "stress-combined.csv").is_file(), "Missing failure waveform")
    if args.studio:
        check_studio(result, rejected)
    print("Buck stress passed: 765 cases, 15000 trace samples, delayed poles and rejection path")


if __name__ == "__main__":
    main()
