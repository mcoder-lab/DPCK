# SPDX-License-Identifier: Apache-2.0
"""Fast, compiler-independent tests. The native matrix runs in check_buck_lab.py."""

import importlib.util
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
if importlib.util.find_spec("numpy") is None:
    raise unittest.SkipTest("Optional Buck lab needs tools/requirements-lab.txt")

import numpy as np
from dpck_tools.lab import study
from dpck_tools.lab.buck import Buck, plants, radii, synthesize
from dpck_tools.lab.runner import steps


class BuckLabTests(unittest.TestCase):
    def test_invalid_operating_points(self):
        for args in (dict(vin=np.nan), dict(step=np.inf), dict(load=0), dict(dcr=-1),
                     dict(vout=40), dict(fs=0), dict(fc=25000), dict(pm=90), dict(settle_ms=91)):
            with self.subTest(args=args), self.assertRaises(ValueError):
                Buck(**args)
        with self.assertRaisesRegex(ValueError, "Euler"):
            list(plants(Buck(fs=20000, fc=1000)))
        with self.assertRaisesRegex(ValueError, "fixed"):
            study.analyze(Buck(vin=50), "reference")

    def test_grids_and_measurement_timing(self):
        p = Buck(vin=36, vout=12, load=2.4, c_uf=220, l_uh=68, fs=120000)
        grid = list(plants(p))
        self.assertEqual(len(grid), 162)
        for q in grid:
            dc = q.vin / (1 + p.dcr / q.load)
            self.assertAlmostEqual(q.response(0, p.fs, 1).real, dc, places=9)
            x = np.array([dc / q.load, dc])
            np.testing.assert_allclose(q.f @ x + q.g, x, rtol=1e-12)
            h = q.response(3000, p.fs, 1)
            self.assertAlmostEqual(abs(q.response(3000, p.fs, 2) / h - np.exp(-2j*np.pi*3000/p.fs)), 0)

    def test_rounding_and_extra_intersections(self):
        p = Buck()
        q = list(plants(p))[81]
        with self.assertRaisesRegex(ValueError, "intersections"):
            synthesize(q, p, "type2", 2000, 55)
        cfg, fc, pm = synthesize(q, p, "matched", 500, 70)
        for v in cfg["a"] + cfg["b"]:
            self.assertEqual(v, float(np.float32(v)))
        self.assertAlmostEqual(sum(cfg["a"]), -1)
        self.assertAlmostEqual(fc, 500, delta=.01)
        self.assertAlmostEqual(pm, 70, delta=.01)
        with self.assertRaises(ValueError):
            radii([q], cfg, 3)

    def test_no_feasible_solution_cannot_export_coefficients(self):
        with patch.object(study, "build_probe", return_value=None):
            result = study.analyze(Buck(fc=2000), "check")
        self.assertIsNone(result[0]["winner"])
        self.assertTrue(all(d["reason"] for d in result[0]["designs"]))
        with tempfile.TemporaryDirectory() as root:
            dst = Path(root) / "lab"
            study.save(result, dst)
            self.assertEqual({p.name for p in dst.iterdir()}, {"cases.csv", "report.json"})
            with self.assertRaises(FileExistsError):
                study.save(result, dst)

    def test_cancellation_and_corrupt_probe(self):
        with patch.object(study, "build_probe", return_value=None), self.assertRaises(InterruptedError):
            study.analyze(Buck(), cancel=lambda: True)
        p = Buck()
        q = list(plants(p))[81]
        cfg, _, _ = synthesize(q, p, "matched", 500, 70)
        for text in ("", "0,0,0,nan,1,1,1", "3,0,0,0,0,0,0", "0,1,0,0,0,0,0"):
            with patch("dpck_tools.lab.runner._run", return_value=text), self.assertRaises(ValueError):
                steps(None, p, cfg, [(q, 1)])
