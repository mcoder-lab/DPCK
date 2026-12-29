# SPDX-License-Identifier: Apache-2.0
"""Verify the numerical CI report rejects incomplete runs and failed probes."""

import json
import math
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from numerics_report import COUNTS, energy_budget, run_probe, summary, validate


def sample_rows(precision):
    rows = [{"case": name, "samples": count, "precision": precision, "failures": 0,
             "max_abs_error": 0.0} for name, count in COUNTS.items() if name not in ("energy_budget", "energy_precise")]
    budget = {"case": "energy_budget", "precision": precision, "rounds": 1000000,
              "forward": 1000000, "forward_comp": 0}
    if precision == "f32":
        budget.update(ts=0.0010000000474974513, reverse=999000.0625,
                      reverse_comp=-0.009979248046875, net=999.927490234375)
    else:
        budget.update(ts=0.001, reverse=999000, reverse_comp=8.881784197001252e-13,
                      net=1000.0000000000009)
    budget.update(energy_budget(budget))
    precise = {**budget, "case": "energy_precise"}
    if precision == "f32":
        precise.update(forward=1000000.0625, forward_comp=0.014579998329281807,
                       reverse_comp=0.014932377263903618, net=1000.0003662109375)
    else:
        precise.update(forward_comp=-2.0816681711721685e-11, reverse_comp=-2.0795865030009963e-11, net=1000)
    precise.update(energy_budget(precise))
    return [*rows, precise, budget]


class NumericsReportTests(unittest.TestCase):
    def test_energy_error_sources(self):
        for precision, total in (("f32", -0.072509765625), ("f64", 2.0 ** -40)):
            rows = sample_rows(precision)
            precise, row = rows[-2:]
            self.assertEqual(precise["failures"], 0)
            self.assertLess(abs(precise["errors_j"]["total"]), abs(total))
            self.assertGreater(energy_budget({**precise, "net": 999})["failures"], 0)
            parts = row["errors_j"]
            self.assertEqual(parts["total"], total)
            self.assertEqual(parts["accumulation"], 0)
            self.assertEqual(row["failures"], 0)
            self.assertTrue(math.isclose(sum(parts[k] for k in ("period", "product", "readout")), total))
            for key in ("net", "reverse_comp", "forward"):
                self.assertGreater(energy_budget({**row, key: 0})["failures"], 0)
            for key, bad in (("ts", 0), ("rounds", 1), ("net", float("inf"))):
                with self.assertRaises(ValueError):
                    energy_budget({**row, key: bad})
            parts["total"] = 0.0
            with self.assertRaisesRegex(ValueError, "inconsistent energy budget"):
                validate(rows, precision)

    def test_reject_invalid_results(self):
        rows = sample_rows("f32")
        for bad in (rows[:-1], rows + rows[:1], sample_rows("f64")):
            with self.assertRaises(ValueError):
                validate(bad, "f32")
        for field, value in (("samples", 0), ("max_abs_error", float("nan")), ("failures", -1)):
            with self.assertRaises(ValueError):
                validate([{**rows[0], field: value}, *rows[1:]], "f32")

    def test_trimmed_build_requires_explicit_omissions(self):
        energy = ["energy_reversal", "energy_split", "energy_budget", "energy_precise"]
        rms = ["rms_recovery", "window_crest", "ac_block"]
        hpf = ["hpf_decay", "hpf_ripple"]
        for omitted in (energy, ["dc_ripple"], rms, hpf, ["dc_ripple", *energy, *rms, *hpf]):
            rows = [row for row in sample_rows("f32") if row["case"] not in omitted]
            validate(rows, "f32", omitted)
            with self.assertRaises(ValueError):
                validate(rows, "f32")
        with self.assertRaises(ValueError):
            validate(sample_rows("f32")[1:], "f32", ["irregular_knot"])

    @patch("numerics_report.subprocess.run")
    def test_summary_and_failed_rerun(self, run):
        with tempfile.TemporaryDirectory() as directory:
            for precision in ("f64", "f32"):
                path = Path(directory) / f"numerics-{precision}.json"
                output = "\n".join(map(json.dumps, sample_rows(precision)))
                run.return_value = subprocess.CompletedProcess([], 0, output)
                self.assertEqual(run_probe("probe", precision, "test", path), 0)
            self.assertEqual(summary(directory).count("moving_average"), 2)
            self.assertIn("-0.0725097656", summary(directory))
            self.assertEqual(run_probe("probe", "f32", "other", path), 0)
            with self.assertRaisesRegex(ValueError, "different compilers"):
                summary(directory)
            run.return_value = subprocess.CompletedProcess([], 1, output)
            self.assertEqual(run_probe("probe", "f32", "test", path), 1)
            with self.assertRaises(ValueError):
                summary(directory)
            run.return_value = subprocess.CompletedProcess([], 0, "")
            with self.assertRaises(ValueError):
                run_probe("probe", "f32", "test", path)
            self.assertFalse(json.loads(path.read_text(encoding="utf-8"))["passed"])
