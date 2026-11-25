# SPDX-License-Identifier: Apache-2.0
"""Unit tests for dpck_tools.debug protocol, Bode/Scope analysis, HTML rendering, and CLI."""

import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

from dpck_tools.debug import (  # noqa: E402
    FraFrame,
    FraPoint,
    ParamFrame,
    ScopeFrame,
    analyze_bode,
    analyze_scope,
    crc16_ccitt,
    decode_frames,
    encode_fra_frame,
    encode_param_frame,
    encode_scope_frame,
    render_bode_html,
    render_scope_html,
)


class TestDebugTools(unittest.TestCase):
    def test_crc16_standard_vector(self):
        self.assertEqual(crc16_ccitt(b"123456789"), 0x29B1)

    def test_scope_frame_roundtrip_and_html(self):
        ch0 = [12.0 * (1.0 - math.exp(-i / 30.0)) for i in range(64)]
        ch1 = [6.0 * (1.0 - math.exp(-i / 20.0)) for i in range(64)]
        blob = encode_scope_frame([ch0, ch1], fs_hz=100000.0, pre_trigger=12, decimation=4, trigger_level=1.5, seq=7)
        frames = decode_frames(blob)
        self.assertEqual(len(frames), 1)
        fr = frames[0]
        self.assertIsInstance(fr, ScopeFrame)
        self.assertEqual(fr.seq, 7)
        self.assertEqual(fr.channel_count, 2)
        self.assertEqual(fr.depth, 64)
        self.assertEqual(fr.pre_trigger, 12)
        self.assertEqual(fr.decimation, 4)
        self.assertAlmostEqual(fr.fs_hz, 100000.0, places=2)
        self.assertAlmostEqual(fr.channels[0][-1], ch0[-1], places=4)

        stats = analyze_scope(fr, names=["Vout", "IL"])
        self.assertEqual(stats[0]["name"], "Vout")
        self.assertGreater(stats[0]["final"], 10.0)
        doc = render_scope_html(fr, names=["Vout", "IL"])
        self.assertIn("<svg", doc)
        self.assertIn("Vout", doc)

    def test_fra_frame_bode_margins_and_html(self):
        # Analytical first-order integrator + pole: G(s) = (2*pi*1000 / s) * 1 / (1 + s/(2*pi*5000))
        pts = []
        for f in (100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0):
            s = 1j * 2.0 * math.pi * f
            g = (2.0 * math.pi * 1000.0 / s) / (1.0 + s / (2.0 * math.pi * 5000.0))
            mag_db = 20.0 * math.log10(abs(g))
            phase_deg = math.degrees(math.atan2(g.imag, g.real))
            if phase_deg > 0.0:
                phase_deg -= 360.0
            pts.append(FraPoint(f, mag_db, phase_deg))

        blob = encode_fra_frame(pts, seq=3)
        frames = decode_frames(blob)
        self.assertEqual(len(frames), 1)
        self.assertIsInstance(frames[0], FraFrame)

        summary = analyze_bode(frames[0].points)
        self.assertIsNotNone(summary["fc_hz"])
        self.assertTrue(850.0 < summary["fc_hz"] < 1150.0)
        self.assertTrue(70.0 < summary["phase_margin_deg"] < 85.0)

        doc = render_bode_html(frames[0].points)
        self.assertIn("<svg", doc)
        self.assertIn("Phase Margin", doc)

    def test_param_frame_roundtrip_and_crc_reject(self):
        words = [struct.unpack("<I", struct.pack("<f", v))[0] for v in (0.8, 120.0, 12.5)]
        blob = encode_param_frame(param_id=2, words=words, seq=9)
        frames = decode_frames(blob)
        self.assertEqual(len(frames), 1)
        fr = frames[0]
        self.assertIsInstance(fr, ParamFrame)
        self.assertEqual(fr.param_id, 2)
        self.assertAlmostEqual(fr.as_floats()[2], 12.5, places=5)

        corrupted = bytearray(blob)
        corrupted[-1] ^= 0x55
        with self.assertRaises(ValueError):
            decode_frames(bytes(corrupted))

    def test_cli_param_and_scope(self):
        with tempfile.TemporaryDirectory(prefix="dpck-dbg-cli-") as tmp:
            t = Path(tmp)
            pf = t / "p.dpck"
            env = {"PYTHONPATH": str(ROOT / "tools")}
            proc = subprocess.run(
                [sys.executable, "-B", "-m", "dpck_tools.debug", "param", "encode",
                 "--id", "1", "--f32", "0.5", "12.0", "--out", str(pf), "--emit-c"],
                cwd=ROOT, env=env, capture_output=True, text=True, check=True,
            )
            self.assertIn("dpc_param_words[2]", proc.stdout)
            dec = subprocess.run(
                [sys.executable, "-B", "-m", "dpck_tools.debug", "param", "decode", str(pf)],
                cwd=ROOT, env=env, capture_output=True, text=True, check=True,
            )
            self.assertIn("12", dec.stdout)

    def test_protocol_bounds_and_bode_phase_unwrap_regressions(self):
        # DPCK-03: reject depth > 65535, decimation=0, fs_hz<=0, pre_trigger >= depth
        with self.assertRaises(ValueError):
            encode_scope_frame([[0.0] * 65536], fs_hz=1000.0)
        with self.assertRaises(ValueError):
            encode_scope_frame([[0.0, 1.0]], fs_hz=1000.0, decimation=0)
        with self.assertRaises(ValueError):
            encode_scope_frame([[0.0, 1.0]], fs_hz=0.0)
        with self.assertRaises(ValueError):
            encode_scope_frame([[0.0, 1.0]], fs_hz=1000.0, pre_trigger=2)

        # DPCK-14: wrapped phase crossing -180/+180 must interpolate near -180 (PM ~ 0 deg, NOT 180 deg!)
        wrapped_pts = [
            FraPoint(100.0, 6.0, -170.0),
            FraPoint(200.0, -6.0, 170.0),
        ]
        summary = analyze_bode(wrapped_pts)
        self.assertIsNotNone(summary["phase_margin_deg"])
        self.assertAlmostEqual(summary["phase_margin_deg"], 0.0, places=3)
        self.assertIsNotNone(summary["f_180_hz"])
        self.assertAlmostEqual(summary["gain_margin_db"], 0.0, places=3)

        # R10: already unwrapped continuous phase (-150 -> -200 -> -250) stays accurate
        unwrapped_pts = [
            FraPoint(100.0, 6.0, -150.0),
            FraPoint(200.0, -6.0, -210.0),
            FraPoint(400.0, -18.0, -250.0),
        ]
        summary2 = analyze_bode(unwrapped_pts)
        self.assertAlmostEqual(summary2["phase_margin_deg"], 0.0, places=3)
        self.assertIsNotNone(summary2["f_180_hz"])

        # Empty channel must raise ValueError cleanly rather than crashing in min()
        with self.assertRaises(ValueError):
            analyze_scope(ScopeFrame(0, 1, 0, 0, 1, 1000.0, 0.0, [[]]))


if __name__ == "__main__":
    unittest.main()
