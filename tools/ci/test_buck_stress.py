# SPDX-License-Identifier: Apache-2.0
"""Boundary cases for the optional Buck transient study."""

from dataclasses import replace
import importlib.util
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
if importlib.util.find_spec("numpy") is None:
    raise unittest.SkipTest("Optional Buck lab needs tools/requirements-lab.txt")

import numpy as np
from dpck_tools.lab.buck import Buck, plants, radii, synthesize
from dpck_tools.lab.study import analyze
from dpck_tools.lab.stress import Experiment, Stress, cases, matrices, _radius


class StressTests(unittest.TestCase):
    def test_invalid_inputs(self):
        for args in (dict(load_pct=-10), dict(sag_pct=100), dict(pwm_delay=4.01), dict(l_pct=100),
                     dict(c_pct=np.nan), dict(dcr_pct=101), dict(noise_lsb=-1), dict(seed=2**32),
                     dict(seed=1.5), dict(adc_bits=0), dict(adc_bits=7), dict(adc_bits=12.5),
                     dict(band_pct=16), dict(recovery_ms=8.1), dict(limit_pct=np.inf)):
            with self.subTest(args=args), self.assertRaises(ValueError):
                Stress(**args)
        with self.assertRaisesRegex(ValueError, "full scale"):
            Experiment(Buck(), Stress(adc_range=12))
        with self.assertRaisesRegex(ValueError, "fixed"):
            analyze(Buck(), "reference", stress=Stress())

    def test_grid_extremes(self):
        group = list(cases(Buck(), Stress()))
        self.assertEqual(len(group), len(set(group)))
        self.assertEqual(len(group), 85)
        self.assertEqual({q.delay for q in group[4:]}, {0, 1, 1.5})
        self.assertEqual(group[0].load_ohm, 1.6)
        self.assertEqual(group[1].sag_v, 43.2)
        self.assertEqual(len(list(cases(Buck(), Stress(pwm_delay=4)))), 139)
        zero = Stress(l_pct=0, c_pct=0, dcr_pct=0, pwm_delay=0, adc_bits=0, noise_lsb=0)
        self.assertEqual(len(list(cases(Buck(), zero))), 5)
        self.assertEqual(len(list(cases(Buck(dcr=0), Stress()))), 31)

    def test_fractional_transition_composes_to_full_period(self):
        p = Buck()
        q = list(cases(p, Stress()))[-1]
        for active in (False, True):
            f, _, g = matrices(p, replace(q, delay=0), active)
            for d in (.001, .5, 1.125, 3.999):
                split, a, b = matrices(p, replace(q, delay=d), active)
                np.testing.assert_allclose(split, f, rtol=2e-13)
                np.testing.assert_allclose(a+b, g, rtol=2e-13)
                x = np.array([12 / (q.load_ohm if active else 2), 12])
                bias = (12 + q.dcr*x[0]) / (q.sag_v if active else 48)
                np.testing.assert_allclose(split @ x + (a+b)*bias, x, rtol=2e-13)

    def test_integer_delay_and_existing_pole_model_agree(self):
        p = Buck()
        q = list(cases(p, Stress()))[0]
        plant = list(plants(p))[81]
        for kind, fc, pm in (("matched", 500, 70), ("type3", 4000, 55)):
            cfg, _, _ = synthesize(plant, p, kind, fc, pm)
            for lag in (0, 1):
                phase = matrices(p, replace(q, delay=lag), False)
                self.assertAlmostEqual(_radius(phase, lag, cfg), radii([plant], cfg, lag+1)[0], delta=1e-10)

    def test_truncated_or_nonfinite_results_are_rejected(self):
        experiment = Experiment(Buck(), Stress())
        with patch.object(Experiment, "_invoke", return_value=[]), self.assertRaises(ValueError):
            experiment.measure(None, {"controller": {}})
        for row in ("1,0,0,0,10,12,6,0,1,1,0,0", "0,0,0,0,nan,12,6,0,1,1,0,0",
                    "0,2,0,0,10,12,6,0,1,1,0,0", "0,0,0,0,12,11,6,0,1,1,0,0"):
            with self.subTest(row=row), self.assertRaises(ValueError):
                experiment._metrics(0, row, .9)
