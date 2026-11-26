# SPDX-License-Identifier: Apache-2.0
"""Automated unit & integration tests for DPCK Studio session and exporters."""

from __future__ import annotations

from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = ROOT / "tools"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

from dpck_tools.studio.exporters import ExportRequest, export_project  # noqa: E402
from dpck_tools.studio.session import (  # noqa: E402
    StudioSession,
    default_preset_for_platform,
    discover_presets,
)
from dpck_tools.studio.templates import sanitize_project_name  # noqa: E402


class StudioExporterTests(unittest.TestCase):
    def test_preset_discovery_and_defaults(self):
        for plat in ("f2837xs", "zynq7000", "cortex_m", "host"):
            presets = discover_presets(plat)
            self.assertTrue(presets, f"expected presets for {plat}")
            default = default_preset_for_platform(plat)
            self.assertEqual(default.platform, plat)
            self.assertTrue(default.path.is_file())

    def test_sanitize_project_name(self):
        self.assertEqual(sanitize_project_name("my_app_01"), "my_app_01")
        self.assertEqual(sanitize_project_name(" dpck-test "), "dpck-test")
        for bad in ("", "   ", "123abc", "中文工程", "bad name", "a/b"):
            with self.assertRaises(ValueError):
                sanitize_project_name(bad)

    def test_ccs_export_self_contained_xml_and_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            session = StudioSession(tmp_path / "session")
            summary = session.load_config_file(ROOT / "configs" / "f2837xs_all_defconfig")
            self.assertEqual(summary.platform, "f2837xs")
            self.assertTrue(summary.enable_cla)
            self.assertGreater(summary.layer_counts["L1"], 0)
            self.assertGreater(summary.layer_counts["L2"], 0)
            self.assertGreater(summary.layer_counts["L3"], 0)

            out_dir = tmp_path / "ccs_out"
            result = export_project(
                session,
                ExportRequest(
                    export_kind="ccs",
                    project_name="test_f28377s_app",
                    output_dir=out_dir,
                    include_starter=True,
                ),
            )
            self.assertEqual(result.output_dir, out_dir.resolve())
            self.assertTrue((out_dir / "如何打开本工程.txt").is_file())
            self.assertTrue((out_dir / "src" / "main.c").is_file())
            self.assertTrue((out_dir / "src" / "dpck_cla_tasks.cla").is_file())
            ccs_prefs = out_dir / ".settings" / "org.eclipse.core.resources.prefs"
            self.assertTrue(ccs_prefs.is_file())
            self.assertIn("encoding/<project>=UTF-8", ccs_prefs.read_text(encoding="utf-8"))

            spec = out_dir / "test_f28377s_app.projectspec"
            self.assertTrue(spec.is_file())
            tree = ET.parse(spec)
            root_el = tree.getroot()
            self.assertEqual(root_el.findall(".//pathVariable"), [])

            seen_paths: set[str] = set()
            for elem in root_el.findall(".//file"):
                self.assertEqual(elem.attrib["action"], "copy")
                rel = elem.attrib["path"]
                self.assertNotIn(rel, seen_paths, f"duplicate file entry in projectspec: {rel}")
                seen_paths.add(rel)
                self.assertTrue((out_dir / rel).is_file(), f"missing file: {rel}")

            # Pure library mode (no starter) also exports cleanly.
            out_lib = tmp_path / "ccs_lib_only"
            export_project(
                session,
                ExportRequest(
                    export_kind="ccs",
                    project_name="test_f28377s_lib",
                    output_dir=out_lib,
                    include_starter=False,
                ),
            )
            self.assertFalse((out_lib / "src" / "main.c").exists())
            self.assertTrue((out_lib / "test_f28377s_lib.projectspec").is_file())

    def test_vitis_portable_cpu0_and_cpu1(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            session = StudioSession(tmp_path / "session")
            summary = session.load_config_file(ROOT / "configs" / "zynq7000_cpu1_all_defconfig")
            self.assertEqual(summary.platform, "zynq7000")
            self.assertEqual(summary.zynq_core, "CPU1")

            out_dir = tmp_path / "zynq_port"
            export_project(
                session,
                ExportRequest(
                    export_kind="vitis_portable",
                    project_name="my_zynq_cpu1",
                    output_dir=out_dir,
                    include_starter=True,
                ),
            )
            tcl_text = (out_dir / "create_vitis_workspace.tcl").read_text(encoding="utf-8")
            self.assertIn('set proc_name "ps7_cortexa9_1"', tcl_text)
            self.assertIn('set app_name  "my_zynq_cpu1"', tcl_text)
            self.assertNotIn("-out $ws_dir", tcl_text)
            self.assertTrue((out_dir / "src" / "main.c").is_file())
            self.assertTrue((out_dir / "src" / "dpck" / "include" / "L0" / "core" / "dpc_autoconf.h").is_file())
            self.assertTrue((out_dir / "一键生成Vitis工程.bat").is_file())

    def test_vitis_workspace_invokes_xsct_and_checks_elf(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            session = StudioSession(tmp_path / "session")
            session.load_config_file(ROOT / "configs" / "zynq7000_cpu0_all_defconfig")

            fake_xsa = tmp_path / "board.xsa"
            fake_xsa.write_bytes(b"FAKE_XSA")
            fake_xsct = tmp_path / ("xsct.bat" if sys.platform == "win32" else "xsct")
            fake_xsct.write_text("echo mock", encoding="utf-8")
            ws_dir = tmp_path / "vitis_ws"

            captured_cmd: list[str] = []

            def fake_stream(cmd, *, cwd, log):
                captured_cmd.extend(cmd)
                # Verify Tcl & staged sources exist during invocation
                tcl = Path(cmd[1])
                src_dir = Path(cmd[4])
                self.assertTrue(tcl.is_file())
                self.assertTrue((src_dir / "main.c").is_file())
                self.assertTrue((src_dir / "dpck" / "include" / "dpck.h").is_file())
                elf = Path(cmd[2]) / "my_zynq_app" / "Debug" / "my_zynq_app.elf"
                elf.parent.mkdir(parents=True, exist_ok=True)
                elf.write_bytes(b"\x7fELF")
                log("mock xsct done")
                return 0

            with patch("dpck_tools.studio.exporters._run_streaming", side_effect=fake_stream):
                res = export_project(
                    session,
                    ExportRequest(
                        export_kind="vitis_ws",
                        project_name="my_zynq_app",
                        output_dir=ws_dir,
                        include_starter=True,
                        xsa_path=fake_xsa,
                        xsct_path=fake_xsct,
                        vitis_auto_build=True,
                    ),
                )
            self.assertTrue(res.verified)
            self.assertEqual(Path(captured_cmd[0]), fake_xsct)
            self.assertTrue((ws_dir / "如何打开本工程.txt").is_file())
            self.assertTrue((ws_dir / "open_in_vitis.bat").is_file())
            ws_prefs = ws_dir / ".metadata" / ".plugins" / "org.eclipse.core.runtime" / ".settings" / "org.eclipse.core.resources.prefs"
            app_prefs = ws_dir / "my_zynq_app" / ".settings" / "org.eclipse.core.resources.prefs"
            self.assertIn("encoding=UTF-8", ws_prefs.read_text(encoding="utf-8"))
            self.assertIn("encoding/<project>=UTF-8", app_prefs.read_text(encoding="utf-8"))

    def test_stm32_cortex_m4f_and_m7f_export_and_quick_overrides(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            session = StudioSession(tmp_path / "session")
            summary_m4 = session.load_config_file(ROOT / "configs" / "cortex_m4f_all_defconfig")
            self.assertEqual(summary_m4.platform, "cortex_m")
            self.assertEqual(summary_m4.cortex_m_core, "M4F")
            self.assertFalse(summary_m4.enable_f64)
            self.assertIn("port/cortex_m/dpc_barrier.c", summary_m4.cpu_sources)
            self.assertIn("#define DPC_CFG_PLATFORM_CORTEX_M 1", session.read_autoconf_text())

            out_m4 = tmp_path / "stm32g4_out"
            res_m4 = export_project(
                session,
                ExportRequest(
                    export_kind="stm32_cmake",
                    project_name="my_stm32g4_app",
                    output_dir=out_m4,
                    include_starter=True,
                ),
            )
            self.assertEqual(res_m4.output_dir, out_m4.resolve())
            tc_m4 = (out_m4 / "cmake" / "arm-cortex-m.cmake").read_text(encoding="utf-8")
            self.assertIn("-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard", tc_m4)
            prefs = out_m4 / ".settings" / "org.eclipse.core.resources.prefs"
            self.assertIn("encoding/<project>=UTF-8", prefs.read_text(encoding="utf-8"))
            self.assertTrue((out_m4 / "src" / "dpck_stm32_app.c").is_file())
            self.assertTrue((out_m4 / "src" / "dpck_stm32_app.h").is_file())
            self.assertTrue((out_m4 / "dpck" / "dpck_sources.cmake").is_file())
            self.assertTrue((out_m4 / "keil_iar" / "dpck_keil_iar_filelist.txt").is_file())
            self.assertTrue((out_m4 / "build_lib.bat").is_file())
            self.assertEqual(list((out_m4 / "dpck" / "include").rglob("*_f64.h")), [])

            # Quick override switch to Cortex-M7F DP (STM32H7) + f64
            summary_m7 = session.apply_symbol_overrides({"CORTEX_M_M7F_DP": "y", "ENABLE_F64": "y"})
            self.assertEqual(summary_m7.cortex_m_core, "M7F_DP")
            self.assertTrue(summary_m7.enable_f64)

            out_m7 = tmp_path / "stm32h7_out"
            export_project(
                session,
                ExportRequest(
                    export_kind="stm32_cmake",
                    project_name="my_stm32h7_app",
                    output_dir=out_m7,
                    include_starter=False,
                ),
            )
            tc_m7 = (out_m7 / "cmake" / "arm-cortex-m.cmake").read_text(encoding="utf-8")
            self.assertIn("-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard", tc_m7)
            self.assertFalse((out_m7 / "src" / "dpck_stm32_app.c").exists())
            self.assertTrue(list((out_m7 / "dpck" / "include").rglob("*_f64.h")))

    def test_host_cmake_export_and_real_compile_run(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            session = StudioSession(tmp_path / "session")
            session.load_config_file(ROOT / "configs" / "host_sim_defconfig")

            out_dir = tmp_path / "host_proj"
            from dpck_tools.studio.exporters import _can_run_exe

            can_compile = bool(_can_run_exe("cmake") and _can_run_exe("gcc") and _can_run_exe("mingw32-make"))
            res = export_project(
                session,
                ExportRequest(
                    export_kind="host_cmake",
                    project_name="my_host_sim",
                    output_dir=out_dir,
                    include_starter=True,
                    verify_build=can_compile,
                ),
            )
            cmakelists = (out_dir / "CMakeLists.txt").read_text(encoding="utf-8")
            self.assertIn("project(my_host_sim C)", cmakelists)
            self.assertIn("add_executable(my_host_sim src/main.c)", cmakelists)
            self.assertIn("dpck/src/L0/core/dpc_version.c", cmakelists)
            self.assertTrue((out_dir / "src" / "main.c").is_file())
            self.assertTrue((out_dir / "dpck" / "include" / "L0" / "core" / "dpc_autoconf.h").is_file())
            if can_compile:
                self.assertTrue(res.verified)

    def test_platform_mismatch_guard_and_generic_bundle(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            session = StudioSession(tmp_path / "session")
            session.load_config_file(ROOT / "configs" / "zynq7000_cpu0_baremetal_defconfig")

            with self.assertRaises(ValueError):
                export_project(
                    session,
                    ExportRequest(
                        export_kind="ccs",
                        project_name="wrong_target",
                        output_dir=tmp_path / "bad_ccs",
                    ),
                )

            gen_dir = tmp_path / "generic_pkg"
            export_project(
                session,
                ExportRequest(
                    export_kind="generic",
                    project_name="any_pkg",
                    output_dir=gen_dir,
                ),
            )
            self.assertTrue((gen_dir / "include" / "L0" / "core" / "dpc_autoconf.h").is_file())
            self.assertTrue((gen_dir / "dpc_sources.txt").is_file())

            # Also verify save_defconfig produces a reloadable preset.
            saved = session.save_defconfig(tmp_path / "saved_defconfig")
            self.assertTrue(saved.is_file())
            session2 = StudioSession(tmp_path / "session2")
            summary2 = session2.load_config_file(saved)
            self.assertEqual(summary2.platform, "zynq7000")

    def test_atomic_overwrite_preserves_existing_dir_on_failure_and_blocks_repo_root(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            session = StudioSession(tmp_path / "session")
            session.load_config_file(ROOT / "configs" / "f2837xs_all_defconfig")

            # DPCK-08: Refusing to overwrite repository root or protected directories.
            with self.assertRaises(ValueError):
                export_project(
                    session,
                    ExportRequest(
                        export_kind="generic",
                        project_name="bad_root",
                        output_dir=ROOT,
                        overwrite=True,
                    ),
                )

            # DPCK-08: When overwrite=True and export fails mid-flight (e.g., verify_build without cl2000),
            # existing destination contents must remain completely intact!
            existing = tmp_path / "important_proj"
            existing.mkdir()
            sentinel = existing / "keep_me.txt"
            sentinel.write_text("precious user data", encoding="utf-8")

            with patch("dpck_tools.studio.exporters.detect_ti_cgt", return_value=None):
                with self.assertRaises(FileNotFoundError):
                    export_project(
                        session,
                        ExportRequest(
                            export_kind="ccs",
                            project_name="fail_midway",
                            output_dir=existing,
                            overwrite=True,
                            verify_build=True,
                        ),
                    )
            self.assertTrue(sentinel.is_file())
            self.assertEqual(sentinel.read_text(encoding="utf-8"), "precious user data")

    def test_make_release_safe_out_dir_and_deterministic_zip(self):
        import importlib.util

        spec = importlib.util.spec_from_file_location("dpck_make_release", ROOT / "tools/release/make_release.py")
        rel_mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(rel_mod)

        # DPCK-07: Repo root and non-empty dir without --force must be rejected.
        with self.assertRaises(ValueError):
            rel_mod.validate_out_dir(ROOT, force=True)
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            non_empty = tmp_path / "existing"
            non_empty.mkdir()
            (non_empty / "a.txt").write_text("data", encoding="utf-8")
            with self.assertRaises(FileExistsError):
                rel_mod.validate_out_dir(non_empty, force=False)
            rel_mod.validate_out_dir(non_empty, force=True)

            # DPCK-16: Deterministic zip_directory produces identical SHA256 across calls.
            src = tmp_path / "src"
            src.mkdir()
            (src / "hello.txt").write_text("deterministic", encoding="utf-8")
            z1 = tmp_path / "z1.zip"
            z2 = tmp_path / "z2.zip"
            rel_mod.zip_directory(src, z1, "pkg", date_time=(2026, 1, 1, 0, 0, 0))
            rel_mod.zip_directory(src, z2, "pkg", date_time=(2026, 1, 1, 0, 0, 0))
            self.assertEqual(rel_mod.sha256_file(z1), rel_mod.sha256_file(z2))

    def test_example_catalog_auto_deps_and_host_compile_run(self):
        from dpck_tools.studio.catalog import get_example, list_examples_for_platform, missing_symbols
        from dpck_tools.studio.exporters import _can_run_exe

        host_examples = list_examples_for_platform("host")
        stm32_examples = list_examples_for_platform("cortex_m")
        self.assertGreaterEqual(len(host_examples), 15)
        self.assertGreaterEqual(len(stm32_examples), 11)
        # Host-only multi-topology suites should not appear on Cortex-M
        self.assertNotIn("dcdc_suite", {e.id for e in stm32_examples})

        can_compile = bool(_can_run_exe("cmake") and _can_run_exe("gcc") and _can_run_exe("mingw32-make"))

        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            session = StudioSession(tmp_path / "session")
            summary = session.load_config_file(ROOT / "configs" / "host_sim_defconfig")

            # Starting from minimal host_sim_defconfig, common_framework should report missing deps.
            ex_cf = get_example("common_framework")
            self.assertTrue(missing_symbols(ex_cf, summary))
            with self.assertRaises(ValueError):
                export_project(
                    session,
                    ExportRequest(
                        export_kind="host_cmake",
                        project_name="fail_missing_deps",
                        output_dir=tmp_path / "fail_cf",
                        example_id="common_framework",
                        auto_enable_deps=False,
                    ),
                )

            # With auto_enable_deps=True, Studio auto-enables deps, copies host_common_framework + dpc_dbg_proto.h, and builds+runs!
            out_cf = tmp_path / "host_common_fw"
            res_cf = export_project(
                session,
                ExportRequest(
                    export_kind="host_cmake",
                    project_name="my_common_fw",
                    output_dir=out_cf,
                    example_id="common_framework",
                    auto_enable_deps=True,
                    verify_build=can_compile,
                ),
            )
            self.assertTrue((out_cf / "src" / "main.c").is_file())
            self.assertTrue((out_cf / "src" / "dpc_dbg_proto.h").is_file())
            self.assertIn("common_framework", res_cf.guide_text + (out_cf / "src" / "main.c").read_text(encoding="utf-8"))
            if can_compile:
                self.assertTrue(res_cf.verified)

            # Single-topology rendered Host example (vienna_pfc) also auto-enables deps and compiles+runs!
            session2 = StudioSession(tmp_path / "session2")
            session2.load_config_file(ROOT / "configs" / "host_sim_defconfig")
            out_vn = tmp_path / "host_vienna"
            res_vn = export_project(
                session2,
                ExportRequest(
                    export_kind="host_cmake",
                    project_name="my_vienna_pfc",
                    output_dir=out_vn,
                    example_id="vienna_pfc",
                    auto_enable_deps=True,
                    verify_build=can_compile,
                ),
            )
            self.assertIn("dpc_vienna_pfc_fast_step_f32", (out_vn / "src" / "main.c").read_text(encoding="utf-8"))
            if can_compile:
                self.assertTrue(res_vn.verified)

    def test_all_embedded_example_profiles_syntax_clean(self):
        import subprocess
        from dpck_tools.studio.catalog import list_examples_for_platform
        from dpck_tools.studio.example_templates import render_host_profile_main_c
        from dpck_tools.studio.exporters import _can_run_exe, detect_arm_gcc

        has_gcc = _can_run_exe("gcc")
        arm_gcc = detect_arm_gcc()
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            # 1. Verify every single rendered profile (_core_profile_body) compiles with -std=c99 -Wall -Wextra -Werror!
            session_host = StudioSession(tmp_path / "sess_host")
            sum_host = session_host.load_config_file(ROOT / "configs" / "host_all_defconfig")
            host_base = tmp_path / "host_base"
            export_project(
                session_host,
                ExportRequest(
                    export_kind="host_cmake",
                    project_name="syntax_base",
                    output_dir=host_base,
                    example_id="minimal",
                ),
            )
            for entry in list_examples_for_platform("cortex_m"):
                if entry.embedded_profile == "minimal":
                    continue
                probe_c = tmp_path / f"probe_{entry.id}.c"
                probe_c.write_text(
                    render_host_profile_main_c(f"probe_{entry.id}", sum_host, entry),
                    encoding="utf-8",
                )
                if has_gcc:
                    proc = subprocess.run(
                        [
                            "gcc",
                            "-std=c99",
                            "-Wall",
                            "-Wextra",
                            "-Werror",
                            "-fsyntax-only",
                            f"-I{host_base / 'dpck' / 'include'}",
                            str(probe_c),
                        ],
                        capture_output=True,
                        text=True,
                    )
                    self.assertEqual(proc.returncode, 0, f"Profile {entry.id} failed gcc -Werror:\n{proc.stderr}")

            # 2. Verify STM32 export for all Cortex-M examples (and cross-syntax check if arm-none-eabi-gcc is present).
            session_cm = StudioSession(tmp_path / "sess_cm")
            session_cm.load_config_file(ROOT / "configs" / "cortex_m4f_all_defconfig")
            for entry in list_examples_for_platform("cortex_m"):
                out_dir = tmp_path / f"stm32_{entry.id}"
                export_project(
                    session_cm,
                    ExportRequest(
                        export_kind="stm32_cmake",
                        project_name=f"app_{entry.id}",
                        output_dir=out_dir,
                        example_id=entry.id,
                    ),
                )
                app_c = out_dir / "src" / "dpck_stm32_app.c"
                self.assertTrue(app_c.is_file())
                if arm_gcc is not None:
                    proc = subprocess.run(
                        [
                            str(arm_gcc),
                            "-mcpu=cortex-m4",
                            "-mthumb",
                            "-mfpu=fpv4-sp-d16",
                            "-mfloat-abi=hard",
                            "-std=c99",
                            "-Wall",
                            "-Wextra",
                            "-Werror",
                            "-fsyntax-only",
                            f"-I{out_dir / 'dpck' / 'include'}",
                            f"-I{out_dir / 'src'}",
                            str(app_c),
                        ],
                        capture_output=True,
                        text=True,
                    )
                    self.assertEqual(proc.returncode, 0, f"STM32 profile {entry.id} failed arm-gcc:\n{proc.stderr}")

            # Verify CCS & Vitis portable also render topology-specific main.c cleanly.
            session_ccs = StudioSession(tmp_path / "sess_ccs")
            session_ccs.load_config_file(ROOT / "configs" / "f2837xs_all_defconfig")
            out_ccs = tmp_path / "ccs_cf"
            export_project(
                session_ccs,
                ExportRequest(
                    export_kind="ccs",
                    project_name="ccs_common_fw",
                    output_dir=out_ccs,
                    example_id="common_framework",
                ),
            )
            self.assertIn("dpc_app_lifecycle_step", (out_ccs / "src" / "main.c").read_text(encoding="utf-8"))

            session_z = StudioSession(tmp_path / "sess_zynq")
            session_z.load_config_file(ROOT / "configs" / "zynq7000_cpu0_all_defconfig")
            out_z = tmp_path / "zynq_servo"
            export_project(
                session_z,
                ExportRequest(
                    export_kind="vitis_portable",
                    project_name="zynq_servo_app",
                    output_dir=out_z,
                    example_id="mc_servo",
                ),
            )
            self.assertIn("dpc_mc_servo_fast_step_f32", (out_z / "src" / "main.c").read_text(encoding="utf-8"))

    def test_power_topologies_llc_and_boost_pfc_compile_run(self):
        from dpck_tools.studio.exporters import _can_run_exe

        can_compile = bool(_can_run_exe("cmake") and _can_run_exe("gcc") and _can_run_exe("mingw32-make"))
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            for ex_id, expected_sym in (("llc", "dpc_llc_fast_step_f32"), ("boost_pfc", "dpc_boost_pfc_fast_step_f32")):
                sess = StudioSession(tmp_path / f"sess_{ex_id}")
                sess.load_config_file(ROOT / "configs" / "host_sim_defconfig")
                out_dir = tmp_path / f"proj_{ex_id}"
                res = export_project(
                    sess,
                    ExportRequest(
                        export_kind="host_cmake",
                        project_name=f"demo_{ex_id}",
                        output_dir=out_dir,
                        example_id=ex_id,
                        auto_enable_deps=True,
                        verify_build=can_compile,
                    ),
                )
                self.assertIn(expected_sym, (out_dir / "src" / "main.c").read_text(encoding="utf-8"))
                self.assertTrue((out_dir / ".dpck_project.json").is_file())
                if can_compile:
                    self.assertTrue(res.verified)

    def test_lossless_update_preserves_user_code_and_syncs_config(self):
        from dpck_tools.studio.exporters import _can_run_exe
        from dpck_tools.studio.updater import inspect_existing_project, update_existing_project

        can_compile = bool(_can_run_exe("cmake") and _can_run_exe("gcc") and _can_run_exe("mingw32-make"))
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)

            # 1. Host CMake: export LLC -> edit user main.c & CMakeLists.txt -> enable MOD_NOTCH -> lossless update!
            sess_h = StudioSession(tmp_path / "sess_h")
            sess_h.load_config_file(ROOT / "configs" / "host_sim_defconfig")
            proj_h = tmp_path / "my_llc"
            export_project(
                sess_h,
                ExportRequest(
                    export_kind="host_cmake",
                    project_name="my_llc",
                    output_dir=proj_h,
                    example_id="llc",
                    auto_enable_deps=True,
                ),
            )
            main_c = proj_h / "src" / "main.c"
            user_marker = "/* USER_CUSTOM_BOARD_CODE_DO_NOT_OVERWRITE */\n"
            main_c.write_text(user_marker + main_c.read_text(encoding="utf-8"), encoding="utf-8")
            cm_path = proj_h / "CMakeLists.txt"
            cm_custom = "\n# USER_CUSTOM_CMAKE_LINE\n"
            cm_path.write_text(cm_path.read_text(encoding="utf-8") + cm_custom, encoding="utf-8")

            info_h = inspect_existing_project(proj_h)
            self.assertEqual(info_h.export_kind, "host_cmake")
            self.assertIn("src/main.c", info_h.preserved_user_files)

            sess_h.apply_symbol_overrides({"MOD_NOTCH": "y"})
            upd_h = update_existing_project(sess_h, proj_h, verify_build=can_compile)
            self.assertIn("src/L2/ctrl/controller/dpc_notch_f32.c", upd_h.added_sources)
            self.assertTrue(main_c.read_text(encoding="utf-8").startswith(user_marker))
            self.assertIn("# USER_CUSTOM_CMAKE_LINE", cm_path.read_text(encoding="utf-8"))
            self.assertIn("dpc_notch_f32.c", cm_path.read_text(encoding="utf-8"))
            self.assertIn("#define DPC_CFG_MOD_NOTCH 1", (proj_h / "dpck/include/L0/core/dpc_autoconf.h").read_text(encoding="utf-8"))
            if can_compile:
                self.assertTrue(upd_h.verified)

            # 2. STM32 CMake: lossless update + legacy fallback (no .dpck_project.json) + platform mismatch guard!
            sess_cm = StudioSession(tmp_path / "sess_cm")
            sess_cm.load_config_file(ROOT / "configs" / "cortex_m4f_defconfig")
            proj_cm = tmp_path / "my_stm32"
            export_project(
                sess_cm,
                ExportRequest(
                    export_kind="stm32_cmake",
                    project_name="my_stm32",
                    output_dir=proj_cm,
                    example_id="boost_pfc",
                    auto_enable_deps=True,
                ),
            )
            app_c = proj_cm / "src" / "dpck_stm32_app.c"
            app_c.write_text(user_marker + app_c.read_text(encoding="utf-8"), encoding="utf-8")
            user_extra = proj_cm / "src" / "my_board_adc.c"
            user_extra.write_text("/* board adc */\n", encoding="utf-8")
            # Remove .dpck_project.json to prove legacy auto-detection works too!
            (proj_cm / ".dpck_project.json").unlink()

            sess_cm.apply_symbol_overrides({"CORTEX_M_M7F_DP": "y", "ENABLE_F64": "y"})
            upd_cm = update_existing_project(sess_cm, proj_cm)
            self.assertTrue(app_c.read_text(encoding="utf-8").startswith(user_marker))
            self.assertTrue(user_extra.is_file())
            self.assertIn("my_board_adc.c", " ".join(upd_cm.preserved_user_files))
            self.assertIn("-mcpu=cortex-m7", (proj_cm / "cmake/arm-cortex-m.cmake").read_text(encoding="utf-8"))
            self.assertTrue((proj_cm / ".dpck_project.json").is_file())

            # Updating STM32 project with a Host session must raise ValueError!
            with self.assertRaises(ValueError):
                update_existing_project(sess_h, proj_cm)


if __name__ == "__main__":
    unittest.main()
