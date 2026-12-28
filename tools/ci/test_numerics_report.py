# SPDX-License-Identifier: Apache-2.0
"""Verify the numerical CI report rejects incomplete runs and failed probes."""

import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from numerics_report import COUNTS, run_probe, summary, validate


def sample_rows(precision):
    return [{"case": name, "samples": count, "precision": precision, "failures": 0,
             "max_abs_error": 0.0} for name, count in COUNTS.items()]


class NumericsReportTests(unittest.TestCase):
    def test_reject_invalid_results(self):
        rows = sample_rows("f32")
        for bad in (rows[:-1], rows + rows[:1], sample_rows("f64")):
            with self.assertRaises(ValueError):
                validate(bad, "f32")
        for field, value in (("samples", 0), ("max_abs_error", float("nan")), ("failures", -1)):
            with self.assertRaises(ValueError):
                validate([{**rows[0], field: value}, *rows[1:]], "f32")

    def test_trimmed_build_requires_explicit_omissions(self):
        for omitted in (["energy_reversal", "energy_split"], ["dc_ripple"], ["rms_recovery", "window_crest", "ac_block"],
                        ["dc_ripple", "energy_reversal", "energy_split", "rms_recovery", "window_crest", "ac_block"]):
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
