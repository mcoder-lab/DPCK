# SPDX-License-Identifier: Apache-2.0
"""Build a self-contained offline Windows portable bundle (DPCK_Studio.exe + DPCK sources)."""

from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "release"))

from make_release import get_head_zip_date_time, read_versions, zip_directory  # noqa: E402

ENTRY_SOURCE = """\
# SPDX-License-Identifier: Apache-2.0
import sys
from dpck_tools.studio.__main__ import main

if __name__ == "__main__":
    raise SystemExit(main())
"""

HIDDEN_IMPORTS = (
    "kconfiglib",
    "guiconfig",
    "menuconfig",
    "numpy",
    "tkinter",
    "tkinter.ttk",
    "tkinter.filedialog",
    "tkinter.messagebox",
    "tkinter.scrolledtext",
    "dpck_tools.studio",
    "dpck_tools.studio.app",
    "dpck_tools.studio.catalog",
    "dpck_tools.studio.exporters",
    "dpck_tools.studio.session",
    "dpck_tools.studio.templates",
    "dpck_tools.studio.updater",
    "dpck_tools.lab",
    "dpck_tools.lab.runner",
    "dpck_tools.lab.stress",
    "dpck_tools.lab.robust",
    "dpck_tools.design",
    "dpck_tools.debug",
)


def _run(cmd: list[str], *, cwd: Path = ROOT, env: dict[str, str] | None = None) -> str:
    proc = subprocess.run(
        cmd,
        cwd=str(cwd),
        env=env,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"Command failed ({proc.returncode}): {' '.join(cmd)}\n"
            f"STDOUT:\n{proc.stdout[-3000:]}\n"
            f"STDERR:\n{proc.stderr[-3000:]}"
        )
    return proc.stdout


def _export_clean_source_tree(dest_dir: Path) -> None:
    """Extract clean tracked HEAD files into dest_dir using git archive."""
    dest_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="dpck-archive-") as tmp:
        archive_zip = Path(tmp) / "head.zip"
        _run(["git", "archive", "--format=zip", "-o", str(archive_zip), "HEAD"], cwd=ROOT)
        with zipfile.ZipFile(archive_zip, "r") as zf:
            zf.extractall(dest_dir)


def _build_pyinstaller_onedir(work_dir: Path) -> Path:
    """Run PyInstaller --onedir --windowed and return the dist/DPCK_Studio directory."""
    work_dir.mkdir(parents=True, exist_ok=True)
    entry_py = work_dir / "dpck_studio_entry.py"
    entry_py.write_text(ENTRY_SOURCE, encoding="utf-8")

    dist_dir = work_dir / "dist"
    build_dir = work_dir / "build"
    spec_dir = work_dir / "spec"

    cmd = [
        sys.executable,
        "-m",
        "PyInstaller",
        "--noconfirm",
        "--clean",
        "--onedir",
        "--windowed",
        "--name",
        "DPCK_Studio",
        "--paths",
        str(ROOT / "tools"),
        "--distpath",
        str(dist_dir),
        "--workpath",
        str(build_dir),
        "--specpath",
        str(spec_dir),
        "--collect-submodules",
        "dpck_tools",
    ]
    for mod in HIDDEN_IMPORTS:
        cmd.extend(["--hidden-import", mod])
    cmd.append(str(entry_py))

    pyinst_env = os.environ.copy()
    pyinst_env["PYTHONPATH"] = str(ROOT / "tools")
    _run(cmd, cwd=ROOT, env=pyinst_env)
    out_dir = dist_dir / "DPCK_Studio"
    if not (out_dir / "DPCK_Studio.exe").is_file():
        raise RuntimeError(f"Expected PyInstaller output not found: {out_dir / 'DPCK_Studio.exe'}")
    return out_dir


def _smoke_test_bundle(bundle_dir: Path) -> None:
    """Verify the packaged DPCK_Studio.exe works offline without PYTHONPATH or system Python."""
    exe = bundle_dir / "DPCK_Studio.exe"
    clean_env = {
        k: v
        for k, v in os.environ.items()
        if k.upper() not in ("PYTHONPATH", "PYTHONHOME", "DPCK_ROOT")
    }
    clean_env["PYTHONUTF8"] = "1"

    _run([str(exe), "--check"], cwd=bundle_dir, env=clean_env)
    _run([str(exe), "--list-examples"], cwd=bundle_dir, env=clean_env)

    with tempfile.TemporaryDirectory(prefix="dpck-exe-smoke-") as tmp:
        tmp_path = Path(tmp)
        kcfg_out = tmp_path / "kcfg"
        _run(
            [
                str(exe),
                "--run-kconfig",
                "defconfig",
                str(bundle_dir / "configs" / "host_all_defconfig"),
                "-o",
                str(kcfg_out),
            ],
            cwd=bundle_dir,
            env=clean_env,
        )
        if not (kcfg_out / "generated" / "L0" / "core" / "dpc_autoconf.h").is_file():
            raise RuntimeError("Frozen --run-kconfig smoke test did not generate dpc_autoconf.h")

        ccs_out = tmp_path / "ccs_smoke"
        _run(
            [
                str(exe),
                "--export",
                "-c",
                str(bundle_dir / "configs" / "f2837xs_all_defconfig"),
                "-k",
                "ccs",
                "-e",
                "board_f28377s_buck_cvcc",
                "-n",
                "smoke_buck",
                "-o",
                str(ccs_out),
            ],
            cwd=bundle_dir,
            env=clean_env,
        )
        if not (ccs_out / "smoke_buck.projectspec").is_file():
            raise RuntimeError("Frozen --export smoke test did not generate CCS projectspec")


def build_studio_bundle(out_dir: Path, *, skip_smoke: bool = False) -> tuple[Path, Path]:
    """Assemble dpck-vX.Y.Z-studio-win64.zip and its .sha256 file inside out_dir."""
    if sys.platform != "win32":
        raise RuntimeError("build_studio_win.py must be run on Windows to build DPCK_Studio.exe")

    ver = read_versions()
    prefix = f"dpck-v{ver}-studio-win64"
    zip_dt = get_head_zip_date_time(ROOT)
    out_dir = out_dir.resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="dpck-studio-build-") as tmp:
        tmp_path = Path(tmp)
        bundle_root = tmp_path / prefix
        print(f"[1/4] Exporting clean DPCK v{ver} source tree...")
        _export_clean_source_tree(bundle_root)

        print("[2/4] Building DPCK_Studio.exe (PyInstaller --onedir --windowed)...")
        pyinst_dir = _build_pyinstaller_onedir(tmp_path / "pyinstaller")

        for item in pyinst_dir.iterdir():
            dst = bundle_root / item.name
            if item.is_dir():
                shutil.copytree(item, dst, dirs_exist_ok=True)
            else:
                shutil.copy2(item, dst)

        if not skip_smoke:
            print("[3/4] Running offline smoke tests on DPCK_Studio.exe...")
            _smoke_test_bundle(bundle_root)
        else:
            print("[3/4] Skipping smoke tests (--skip-smoke).")

        zip_path = out_dir / f"{prefix}.zip"
        print(f"[4/4] Packing deterministic archive: {zip_path.name} ...")
        zip_directory(bundle_root, zip_path, prefix, date_time=zip_dt)

    digest = hashlib.sha256(zip_path.read_bytes()).hexdigest()
    sha_path = out_dir / f"{prefix}.zip.sha256"
    sha_path.write_text(f"{digest}  {zip_path.name}\n", encoding="utf-8")
    print(f"Done: {zip_path} ({zip_path.stat().st_size:,} bytes, SHA256={digest[:16]}...)")
    return zip_path, sha_path


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=ROOT / "build" / "studio_release",
        help="Directory to write dpck-vX.Y.Z-studio-win64.zip and .sha256",
    )
    parser.add_argument(
        "--skip-smoke",
        action="store_true",
        help="Skip post-build DPCK_Studio.exe smoke verification",
    )
    args = parser.parse_args(argv)
    build_studio_bundle(args.out_dir, skip_smoke=args.skip_smoke)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
