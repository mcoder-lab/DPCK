# SPDX-License-Identifier: Apache-2.0
"""Verify dpck_tools.design offline synthesis and Python ctypes live C closed-loop bindings."""

import math
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "bindings/python"))

from dpck_tools.design import (  # noqa: E402
    design_notch,
    design_pi_rl,
    design_pr,
    design_type2_2p2z,
    design_type3_3p3z,
    eval_discrete_frf,
    format_c_struct,
)
import dpck_ctypes  # noqa: E402


class DesignAndBindingsTests(unittest.TestCase):
    def test_type2_2p2z_hits_exact_gain_and_phase_boost(self):
        cfg = design_type2_2p2z(f_c=2000.0, phase_boost_deg=60.0, gain_at_fc_db=12.0, fs=100000.0)
        mag_db, phase_deg = eval_discrete_frf(cfg["b"], cfg["a"], 2000.0, 100000.0)
        self.assertAlmostEqual(mag_db, 12.0, places=6)
        self.assertAlmostEqual(phase_deg, -90.0 + 60.0, places=6)
        code = format_c_struct("buck_vloop_cfg", cfg)
        self.assertIn("static const dpc_2p2z_cfg_f32_t buck_vloop_cfg =", code)
        self.assertIn("f,", code)

    def test_type3_3p3z_hits_exact_gain_and_phase_boost(self):
        cfg = design_type3_3p3z(f_c=5000.0, phase_boost_deg=120.0, gain_at_fc_db=6.0, fs=100000.0)
        mag_db, phase_deg = eval_discrete_frf(cfg["b"], cfg["a"], 5000.0, 100000.0)
        self.assertAlmostEqual(mag_db, 6.0, places=6)
        self.assertAlmostEqual(phase_deg, -90.0 + 120.0, places=6)

    def test_pi_pr_notch_design_and_code_format(self):
        pi = design_pi_rl(r_ohm=0.4, l_henry=1.0e-3, bw_hz=1000.0, ts=5.0e-5, out_min=-24.0, out_max=24.0)
        self.assertAlmostEqual(pi["kp"], 2.0 * math.pi * 1.0, places=6)
        self.assertAlmostEqual(pi["ki"], 2.0 * math.pi * 400.0, places=6)
        self.assertIn("dpc_pi_cfg_f32_t", format_c_struct("id_pi", pi))
        pr = design_pr(0.5, 50.0, 50.0, 5.0, 20000.0, -1.0, 1.0)
        self.assertAlmostEqual(pr["omega"], 100.0 * math.pi, places=6)
        notch = design_notch(100.0, 10.0, 20000.0)
        self.assertAlmostEqual(notch["ts"], 5.0e-5, places=9)

    @unittest.skipIf(shutil.which("gcc") is None, "gcc required for live ctypes shared library test")
    def test_live_ctypes_buck_closed_loop_and_scope_capture(self):
        # 48V -> 12V @ 6A Buck, L=47uH, C=100uF, R_load=2 ohm (f_LC = 2.32 kHz, Q = 1.78).
        # Synthesize a Type II 2P2Z crossing at 400 Hz (gain = -33.6 dB, PM > 70 deg) and run live C!
        comp = design_type2_2p2z(
            f_c=400.0, phase_boost_deg=60.0, gain_at_fc_db=-33.6, fs=100000.0,
            out_min=0.0, out_max=0.90,
        )
        with tempfile.TemporaryDirectory(prefix="dpck-py-bind-") as tmp:
            lib_path = dpck_ctypes.build_shared_library(Path(tmp), compiler="gcc")
            with dpck_ctypes.DpckLibrary(lib_path) as dpck:
                self.assertGreater(dpck.version(), 0)

                # Verify live C Overmod + SVPWM path.
                duty, region = dpck.overmod_svpwm(0.62, 0.05)
                self.assertEqual(region, 2)
                self.assertTrue(all(0.02 - 1e-5 <= d <= 0.98 + 1e-5 for d in duty))

                # Verify live C Buck closed-loop with synthesized Type II 2P2Z + C Scope trigger capture.
                res = dpck.simulate_buck_voltage_mode(comp, vin=48.0, vref=12.0, steps=6000)
                self.assertEqual(res["faults"], 0)
                self.assertAlmostEqual(res["vout_final"], 12.0, delta=0.08)
                self.assertAlmostEqual(res["duty_final"], 0.25, delta=0.02)
                self.assertEqual(res["scope_state"], 3)
                self.assertEqual(len(res["scope_trace"]), 64)
                # Trigger at Vout rising past 6.0V sits at index pre_trigger=8.
                self.assertLess(res["scope_trace"][7][0], 6.0)
                self.assertGreaterEqual(res["scope_trace"][8][0], 6.0)


if __name__ == "__main__":
    unittest.main()
