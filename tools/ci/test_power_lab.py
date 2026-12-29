# SPDX-License-Identifier: Apache-2.0
"""Power-lab boundaries, disabled effects and decision rules."""

from dataclasses import replace
import importlib.util
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from dpck_tools.lab import power


class PowerInputTests(unittest.TestCase):
    def test_operating_envelope(self):
        for kind in power.DEFAULTS:
            p = power.defaults(kind)
            power.validate(kind, p)
            for change in (dict(kp=float("nan")), dict(tol_pct=31), dict(ref=0),
                           dict(l_uh=-1), dict(vin=float("inf")), dict(sag_pct=100)):
                with self.subTest(kind=kind, args=change), self.assertRaises(ValueError):
                    power.validate(kind, dict(p, **change))
        for kind, change in (("boost", dict(ref=12)), ("boost", dict(load=1, dcr=2)),
                             ("bidir", dict(ref=26)), ("llc", dict(tau_ms=0)), ("llc", dict(turns=0))):
            with self.subTest(kind=kind, args=change), self.assertRaises(ValueError):
                power.validate(kind, dict(power.defaults(kind), **change))


@unittest.skipUnless(importlib.util.find_spec("numpy"), "Buck lab requires NumPy")
class MarginTests(unittest.TestCase):
    def test_settings(self):
        from dpck_tools.lab.robust import Robust
        from dpck_tools.lab.stress import Experiment, Stress
        from dpck_tools.lab.buck import Buck
        for args in (dict(pwm_bits=2), dict(pwm_bits=12.5), dict(jitter_pct=26), dict(esr_mohm=-1),
                     dict(min_delay=float("nan")), dict(max_ms=.1), dict(min_pm_deg=181),
                     dict(peak_weight=0, step_weight=0, time_weight=0, margin_weight=0)):
            with self.subTest(args=args), self.assertRaises(ValueError):
                Robust(**args)
        with self.assertRaises(ValueError):
            Experiment(Buck(), Stress(), Robust(dead_ns=1100))

    def test_delay_and_zero_esr(self):
        import numpy as np
        from dpck_tools.lab.robust import Robust, Spectrum
        from dpck_tools.lab.stress import Experiment, Stress
        from dpck_tools.lab.buck import Buck, plants
        p = Buck()
        opt = Robust(esr_mohm=0, dead_ns=0, pwm_bits=0, jitter_pct=0)
        ex = Experiment(p, Stress(l_pct=0, c_pct=0, dcr_pct=0, pwm_delay=2), opt)
        scan = Spectrum(ex)
        q = next(q for q in plants(p) if q.method == "ZOH" and q.vin == 48 and q.load == 2
                 and q.l_factor == q.c_factor == 1)
        for k, delay in enumerate((1, 2, 3)):
            expected = q.response(scan.grid*p.fs, p.fs, delay)
            np.testing.assert_allclose(scan.plant[2*k], expected, rtol=1e-10, atol=1e-11)
        jitter = Experiment(p, ex.s, replace(opt, jitter_pct=25))
        np.testing.assert_array_equal(scan.plant, Spectrum(jitter).plant)

    def test_dominance_with_zero_weights(self):
        from dpck_tools.lab.robust import Robust, rank
        from dpck_tools.lab.stress import Stress
        from dpck_tools.lab.buck import Buck
        a = dict(id=1, kind="matched", fc=1000, pm=75, gm_db=10., pm_deg=40., delay_ticks=5.,
                 ms=2., peak_pct=10., recovery_ms=1., worst_ms=3., worst_overshoot=12.)
        b = dict(a, id=2, worst_overshoot=10.)
        best = rank([a, b], Buck(), Stress(), Robust(step_weight=0), {"tradeoffs": []})
        self.assertEqual(a["score"], b["score"])
        self.assertFalse(a["pareto"])
        self.assertEqual(best["id"], 2)
