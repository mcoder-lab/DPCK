# SPDX-License-Identifier: Apache-2.0
"""Verify DPCK Studio frozen-mode helpers, --run-kconfig dispatch, and Windows launcher."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))


class StudioBootstrapTests(unittest.TestCase):
    def test_resolve_repo_root_and_kconfig_command_modes(self):
        from dpck_tools.studio import session

        self.assertEqual(session.resolve_repo_root(), ROOT.resolve())

        with tempfile.TemporaryDirectory(prefix="dpck-frozen-") as tmp:
            fake_root = Path(tmp).resolve()
            (fake_root / "modules.json").write_text("{}", encoding="utf-8")
            fake_exe = fake_root / "DPCK_Studio.exe"

            with patch.dict(os.environ, {"DPCK_ROOT": str(fake_root)}, clear=False):
                self.assertEqual(session.resolve_repo_root(), fake_root)

            env_clean = {k: v for k, v in os.environ.items() if k != "DPCK_ROOT"}
            with (
                patch.dict(os.environ, env_clean, clear=True),
                patch.object(sys, "frozen", True, create=True),
                patch.object(sys, "executable", str(fake_exe)),
            ):
                self.assertEqual(session.resolve_repo_root(), fake_root)
                cmd = session.kconfig_command("guiconfig", "-o", fake_root / "work")
                self.assertEqual(cmd[0], str(fake_exe))
                self.assertEqual(cmd[1:3], ["--run-kconfig", "guiconfig"])

    def test_studio_run_kconfig_dispatch_generates_autoconf(self):
        from dpck_tools.studio.__main__ import main as studio_main

        with tempfile.TemporaryDirectory(prefix="dpck-runkcfg-") as tmp:
            out_dir = Path(tmp) / "cfg"
            rc = studio_main(
                [
                    "--run-kconfig",
                    "defconfig",
                    str(ROOT / "configs" / "host_all_defconfig"),
                    "-o",
                    str(out_dir),
                ]
            )
            self.assertEqual(rc, 0)
            self.assertTrue((out_dir / "generated" / "L0" / "core" / "dpc_autoconf.h").is_file())

    def test_windows_launcher_invariants_and_smoke(self):
        bat_path = ROOT / "DPCK_Studio.bat"
        raw = bat_path.read_bytes()
        # Windows cmd.exe requires ASCII-clean CRLF scripts to avoid parser offset bugs.
        text = raw.decode("ascii")
        self.assertIn(b"\r\n", raw)
        self.assertNotIn(b"\n", raw.replace(b"\r\n", b""))
        for token in (
            "WindowsApps",
            ".dpck_env",
            "requirements-lab.txt",
            "pypi.tuna.tsinghua.edu.cn",
            "mirrors.aliyun.com",
            "--bootstrap-only",
            "uv-x86_64-pc-windows-msvc.zip",
        ):
            self.assertIn(token, text)

        if sys.platform == "win32":
            for arg in ("--check", "--bootstrap-only"):
                proc = subprocess.run(
                    ["cmd", "/c", str(bat_path), arg],
                    cwd=str(ROOT),
                    capture_output=True,
                    text=True,
                    encoding="utf-8",
                    errors="replace",
                )
                self.assertEqual(proc.returncode, 0, msg=f"{arg} failed:\n{proc.stdout}\n{proc.stderr}")

    def test_build_studio_win_declares_required_hidden_imports(self):
        sys.path.insert(0, str(ROOT / "tools" / "release"))
        import build_studio_win

        for mod in ("kconfiglib", "guiconfig", "numpy", "tkinter"):
            self.assertIn(mod, build_studio_win.HIDDEN_IMPORTS)

        with tempfile.TemporaryDirectory(prefix="dpck-pyinst-mock-") as tmp:
            work_dir = Path(tmp) / "nested" / "pyinstaller"

            def fake_run(cmd, *, cwd=None, env=None):
                self.assertIn("PYTHONPATH", env or {})
                out = work_dir / "dist" / "DPCK_Studio"
                out.mkdir(parents=True, exist_ok=True)
                (out / "DPCK_Studio.exe").write_bytes(b"MZ")
                return ""

            with patch.object(build_studio_win, "_run", side_effect=fake_run):
                dist_dir = build_studio_win._build_pyinstaller_onedir(work_dir)
                self.assertTrue((work_dir / "dpck_studio_entry.py").is_file())
                self.assertTrue((dist_dir / "DPCK_Studio.exe").is_file())


if __name__ == "__main__":
    unittest.main()
