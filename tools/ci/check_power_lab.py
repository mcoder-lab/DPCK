# SPDX-License-Identifier: Apache-2.0
"""Independent plant, loop and UI checks for the advanced virtual power lab."""

import argparse
import json
from pathlib import Path
import sys
import tempfile

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from dpck_tools.lab import power
from dpck_tools.lab.robust import Robust, rank
from dpck_tools.lab.runner import build_probe
from dpck_tools.lab.stress import Stress
from dpck_tools.lab.study import Buck, analyze, save


def require(ok, text):
    if not ok:
        raise AssertionError(text)


def expm2(a, t):
    """Vectorized eigen expansion, independent of production Taylor / RK4 methods."""
    val, vec = np.linalg.eig(a)
    return ((vec * np.exp(val*t)[..., None, :]) @ np.linalg.inv(vec)).real


def check_buck(result):
    s = result[0]
    tree, dyn = s["robust"], s["stress"]
    require(s["winner"] and len(tree["margins"]) == 1458 and len(tree["tradeoffs"]) == 4, "Screen coverage")
    chosen = s["designs"][s["winner"]-1]
    require(chosen["pareto"] and 14.5 < chosen["peak_pct"] < 15 and chosen["fc"] == 1000, "Ranking drift")
    opt = Robust(peak_weight=1, time_weight=0, step_weight=0, margin_weight=0)
    valid = [dict(d) for d in s["designs"] if not d.get("reason")]
    fast = rank(valid, Buck(), Stress(), opt, {"tradeoffs": []})
    require(fast["fc"] == 2500 and fast["peak_pct"] < 10, "Weights ignored")
    cfg = chosen["controller"]
    # Rebuild the continuous plant from KCL and compare both the sample timing
    # and the complex transfer function with an independent resolvent.
    state = np.array([6., 12.])
    for key, row in dyn["shown"].items():
        trace = dyn["traces"][key]
        fields = {k: np.array([r[k] for r in trace]) for k in trace[0]}
        n = len(trace)
        time = fields["time_ms"]
        require(n == 3000 and set(fields["offset_ticks"]) == {0., .02}, "Missing jitter")
        np.testing.assert_allclose(time[999::1000], [10, 20, 30], atol=1e-12, rtol=0)
        np.testing.assert_allclose(np.diff(np.r_[0., time]), .01*(1+np.diff(np.r_[0., fields["offset_ticks"]])),
                                   atol=1e-12, rtol=0)
        duty = np.floor(fields["command"]*4095+.5)/4095-.005
        np.testing.assert_allclose(duty, fields["pwm_duty"], atol=1e-14, rtol=0)
        lag, frac = int(row["delay"]), row["delay"] % 1
        pending = np.r_[np.full(lag+1, round(float(np.float32(.26875))*4095)/4095-.005), duty]
        np.testing.assert_allclose(fields["mean_duty"], frac*pending[:n]+(1-frac)*pending[1:n+1],
                                   atol=1e-14, rtol=0)
        x = np.column_stack((fields["il_a"], fields["capacitor_v"]))
        before = np.vstack((state, x[:-1]))
        r = np.where(fields["phase"] == 1, row["load_ohm"], 2.)
        sense = r/(r+.015)
        for column, actual in (("sample_v", before), ("vout_v", x)):
            np.testing.assert_allclose(fields[column], (actual[:, 1]+.015*actual[:, 0])*sense, rtol=0, atol=1e-12)
        for active in (0, 1):
            idx = (fields["phase"] == 1) == active
            f, h, z = linear_model(row, active, np.diff(np.r_[0., time])[idx]*100.)
            predicted = (f @ before[idx, :, None])[:, :, 0]
            predicted += pending[:n][idx, None]*h + pending[1:n+1][idx, None]*z
            np.testing.assert_allclose(predicted, x[idx], rtol=0, atol=2e-10)

    worst = [r for r in tree["margins"] if r["design"] == s["winner"]]
    require(len(worst) == 162, "Missing corner linearizations")
    cases = {r["case"]: r for r in dyn["rows"] if r["design"] == s["winner"]}
    for row in worst:
        case = cases[row["case"]]
        active = row["active"]
        f, old, new = linear_model(case, active, np.ones(1))
        r = case["load_ohm"] if active else 2.
        c = np.array([.015, 1.])*r/(r+.015)
        lag = int(row["delay"])
        # Dense independent grid checks the refined extrema, plus the reported unity crossing.
        freq = np.r_[row["fc_hz"], np.geomspace(.1, 50000, 8192)]
        z = np.exp(2j*np.pi*freq/1e5)
        rhs = (new+old/z[:, None]) * (z[:, None]**(-lag))
        modes = np.linalg.solve(z[:, None, None]*np.eye(2)-f, rhs[..., None])[..., 0]
        loop = (modes[:, 0]*c[0]+modes[:, 1]*c[1]) * np.polyval(cfg["b"], z) / np.polyval([1, *cfg["a"]], z)
        np.testing.assert_allclose(abs(loop[0]), 1., atol=1e-8, rtol=0)
        np.testing.assert_allclose(np.angle(-loop[0], deg=True), row["pm_deg"], atol=1e-7, rtol=0)
        require(abs(row["ms"] - max(1/abs(1+loop))) < .002, "Sensitivity mismatch")
        if row["crossings"] == 1:
            np.testing.assert_allclose(row["delay_ticks"], row["pm_deg"]*1e5/(360*freq[0]), rtol=1e-9)
        branch = loop[1:]
        idx = np.flatnonzero(np.signbit(branch[:-1].imag) != np.signbit(branch[1:].imag))
        a, b = branch[idx], branch[idx+1]
        real = a.real - a.imag*(b.real-a.real)/(b.imag-a.imag)
        gm = max(0., -branch[-1].real, *(-real))
        if gm > 0:
            require(abs(row["gm_db"]+20*np.log10(gm)) < .01, "Gain margin mismatch")
    print("Robust Buck passed: 1458 margin cases, 162 dense checks, 15000 nonideal samples")


def linear_model(row, active, periods):
    r = row["load_ohm"] if active else 2.
    v = row["sag_v"] if active else 48.
    l, cap = row["l_uh"]/10., row["c_uf"]/10.
    c = r/(r+.015)
    a = np.array([[-(row["dcr"]+.015*c)/l, -c/l], [c/cap, -c/(r*cap)]])
    equilibrium = np.linalg.solve(a, [-v/l, 0.])
    full = expm2(a, periods[:, None])
    last = expm2(a, (1-row["delay"] % 1)*periods[:, None])
    return full, (last-full) @ equilibrium, (np.eye(2)-last) @ equilibrium


def check_power(report):
    kind = report["topology"]
    win = report["winner"]
    cfg = report["settings"]
    require(len(report["cases"]) == 81 and win and not win["failed"], f"Missing {kind} winner")
    require(win["score"] < report["designs"][4]["score"], "No improvement over the supplied PI")
    for name in ("nominal", "peak"):
        trace = report["traces"][name]
        row = report["cases"][report[name+"_case"]]
        a = {k: np.array([r[k] for r in trace]) for k in trace[0]}
        i, v, u = (a[k] for k in ("current_a", "vout_v", "command"))
        dt = 1/report["fs_hz"]
        window = round(.05/dt)
        require(len(i) == 3*window and abs(a["time_ms"][-1]-150) < 1e-10, "Trace truncated")
        np.testing.assert_array_equal(a["phase"], np.arange(len(i))//window)
        vin = cfg["vin"]*np.where(a["phase"] == 1, .95, 1.)
        np.testing.assert_allclose(a["vin_v"], vin)
        r = cfg.get("load", 1)*np.where(a["phase"] == 1, .8, 1.)
        l = cfg["l_uh"]*row["l_factor"]*1e-6
        factor = row["secondary_factor"]
        if kind == "boost":
            # Compare the C RK4 solver against the exact per-period affine map.
            cap = cfg["c_uf"]*1e-6*factor
            mat = np.empty((len(i), 2, 2))
            mat[:, 0, 0], mat[:, 0, 1] = -.06/l, (u-1)/l
            mat[:, 1, 0], mat[:, 1, 1] = (1-u)/cap, -1/(r*cap)
            transition = expm2(mat, dt)
            x = np.column_stack((i, v))
            steady = np.linalg.solve(mat, np.column_stack((-vin/l, np.zeros(len(i))))[..., None])[:, :, 0]
            predicted = steady[1:] + (transition[1:] @ (x[:-1]-steady[1:])[..., None])[..., 0]
            np.testing.assert_allclose(predicted, x[1:], atol=1e-8, rtol=0)
        elif kind == "bidir":
            dcr = cfg["dcr"]*factor
            dc = (vin*u-48.)/dcr
            expected = dc+(np.r_[0., i[:-1]]-dc)*np.exp(-dcr*dt/l)
            np.testing.assert_allclose(expected, i, atol=1e-11, rtol=0)
            np.testing.assert_allclose(i[window-1::window], [10, -10, 10], atol=.1)
        else:
            w = 2*np.pi*u
            shunt = 1/(np.pi**2/(8*16*r)+1/(1j*w*160e-6))
            z = .1+1j*w*l+1/(1j*w*63e-9*factor)+shunt
            require(min(z.imag) > 0, "Capacitive operation")
            np.testing.assert_allclose(i, 2*vin/(np.pi*abs(z)), atol=1e-11, rtol=0)
            goal = vin/8*abs(shunt/z)
            np.testing.assert_allclose(v, goal+(np.r_[48., v[:-1]]-goal)*np.exp(-dt/.0004),
                                       atol=1e-10, rtol=0)
        error = 100*abs((i if kind == "bidir" else v) - a["reference"])/cfg["ref"]
        np.testing.assert_allclose([error[window:].max(), error[window:].mean(), max(abs(i))],
                                   [row["peak_pct"], row["mean_abs_pct"], row["peak_a"]], atol=1e-8)
    print(f"{kind} passed: 81 cases, nominal and worst trace replay")


def check_studio(buck, studies):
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
        ui.lab._show(buck)
        ui.lab.bode.invoke()
        root.update()
        win = next(w for w in ui.lab.panel.winfo_children() if isinstance(w, tk.Toplevel))
        tabs = next(w for w in win.winfo_children() if w.winfo_class() == "TNotebook")
        require(len(tabs.tabs()) == 5, "Missing margin views")
        for idx in range(3):
            tabs.select(idx)
            root.update()
            require(len(tabs.winfo_children()[idx].find_all()) > 8, "Missing Bode diagram")
        win.destroy()
        ui.notebook.select(ui.tab_power)
        root.update()
        for result in studies:
            panel = ui.power
            panel.buttons[result["topology"]].invoke()
            panel.show(result)
            root.update()
            require(len(panel.tabs.winfo_children()[0].find_all()) > 8, "Empty power trace")
            panel.fields["vin"].set("0")
            require(not panel.result and str(panel.save["state"]) == "disabled", "Stale power result")
        require(not errors, f"Tk errors: {errors}")
        print("Studio passed: margins, tradeoffs, three converter panels and invalidation")
    finally:
        ui.session.cleanup()
        root.destroy()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator")
    parser.add_argument("--studio", action="store_true")
    args = parser.parse_args()
    buck = analyze(Buck(), generator=args.generator, robust=Robust())
    check_buck(buck)
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        save(buck, root/"buck")
        for file in ("bode.csv", "margins.csv", "tradeoffs.csv", "buck_lab.h"):
            require((root/"buck"/file).stat().st_size > 0, f"Missing {file}")
        rejected = analyze(Buck(fc=1000, pm=80), "check", generator=args.generator, robust=Robust(min_gm_db=60))
        save(rejected, root/"rejected")
        require(not rejected[0]["winner"] and not (root/"rejected"/"buck_lab.h").exists()
                and rejected[0]["robust"]["bode"], "Margin rejection error")
        exe = build_probe(root/"power", args.generator, power=True)
        studies = []
        for kind in power.DEFAULTS:
            p = power.defaults(kind)
            report = power.run(kind, p, exe=exe)
            studies.append(report)
            check_power(report)
            power.save(report, root/kind)
            require((root/kind/"power_pi.h").is_file(), "Missing PI export")
            require(json.loads((root/kind/"report.json").read_text(encoding="utf-8"))["winner"] == report["winner"],
                    "Saved gains differ")
            fail = power.run(kind, dict(p, sag_pct=90, tol_pct=0), tune=False, exe=exe)
            power.save(fail, root/(kind+"-fail"))
            require(not (root/(kind+"-fail")/"power_pi.h").exists(), "Exported rejected PI")
            require(not fail["winner"] and fail["cases"][0]["faults"] and not fail["traces"],
                    "Undervoltage was not rejected")
        if args.studio:
            check_studio(buck, studies)


if __name__ == "__main__":
    main()
