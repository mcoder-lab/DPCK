# SPDX-License-Identifier: Apache-2.0
"""Package an official DPCK release (source archive, CCS/Vitis exports, CHM manual, notes, SHA256SUMS)."""

import argparse
from datetime import datetime, timezone
import hashlib
import importlib.util
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
APP_COMMON_MODS = (
    "MOD_FSM",
    "MOD_RATEDIV",
    "MOD_PARAM_SHADOW",
    "MOD_SEQ",
    "MOD_SCOPE",
    "MOD_APP_COMMON",
    "MOD_DIAG_MAILBOX",
)
APP_POWER_EXT_MODS = ("APP_FSBB", "APP_BUCK_IL", "APP_PSFB", "APP_INV_1PH", "APP_VSG_PCS")
APP_ENERGY_VIENNA_MODS = ("APP_MPPT", "APP_CHARGER", "APP_BIDIR_DCDC", "APP_VIENNA_PFC")
APP_MOTOR_EXT_MODS = ("APP_MC_MTPA_FW", "APP_MC_SERVO", "APP_MC_HFI", "APP_MC_BLDC")


def read_versions():
    hdr = (ROOT / "include/L0/core/dpc_version.h").read_text(encoding="utf-8")
    major = re.search(r"#define\s+DPC_VERSION_MAJOR\s+(\d+)", hdr)
    minor = re.search(r"#define\s+DPC_VERSION_MINOR\s+(\d+)", hdr)
    patch = re.search(r"#define\s+DPC_VERSION_PATCH\s+(\d+)", hdr)
    if not (major and minor and patch):
        raise ValueError("unable to parse version macros from include/L0/core/dpc_version.h")
    ver = f"{major.group(1)}.{minor.group(1)}.{patch.group(1)}"

    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    cm_ver = re.search(r"project\(\s*dpck\s+VERSION\s+(\d+\.\d+\.\d+)", cmake)
    if not cm_ver or cm_ver.group(1) != ver:
        raise ValueError(
            f"version mismatch: dpc_version.h={ver}, CMakeLists.txt={cm_ver.group(1) if cm_ver else 'missing'}"
        )
    return ver


def run_checked(cmd, cwd=ROOT):
    proc = subprocess.run([str(c) for c in cmd], cwd=cwd, capture_output=True, text=True)
    if proc.returncode != 0:
        sys.exit(
            "Command failed: "
            + " ".join(str(c) for c in cmd)
            + "\n"
            + proc.stdout[-4000:]
            + "\n"
            + proc.stderr[-4000:]
        )
    return proc.stdout.strip()


def load_kconfig():
    spec = importlib.util.spec_from_file_location("dpc_kconfig_rel", ROOT / "tools/kconfig/dpc_kconfig.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def get_head_zip_date_time(cwd=ROOT):
    """Return a deterministic UTC zip timestamp tuple derived from HEAD commit time."""
    ts_str = run_checked(["git", "show", "-s", "--format=%ct", "HEAD"], cwd=cwd)
    ts = int(ts_str)
    dt = datetime.fromtimestamp(ts, tz=timezone.utc)
    if dt.year < 1980:
        return (1980, 1, 1, 0, 0, 0)
    return (dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second)


def validate_out_dir(out_dir: Path, *, force: bool, root: Path = ROOT) -> None:
    """Block dangerous targets and require --force before replacing an existing non-empty directory."""
    resolved = out_dir.resolve()
    root_res = root.resolve()
    home_res = Path.home().resolve()
    if (
        resolved == resolved.parent
        or resolved == home_res
        or resolved == root_res
        or resolved in root_res.parents
    ):
        raise ValueError(f"Refusing to use protected path as --out-dir: {resolved}")
    if resolved.exists():
        if not resolved.is_dir():
            raise ValueError(f"--out-dir exists and is not a directory: {resolved}")
        if any(resolved.iterdir()) and not force:
            raise FileExistsError(
                f"Output directory is not empty: {resolved}. Pass --force to replace it or choose a new directory."
            )


def commit_release_dir(stage_out: Path, out_dir: Path) -> None:
    """Atomically swap staged release bundle into out_dir with rollback on failure."""
    out_dir.parent.mkdir(parents=True, exist_ok=True)
    backup: Path | None = None
    if out_dir.exists():
        backup = out_dir.parent / f".dpck-rel-bak-{out_dir.name}-{os.getpid()}"
        if backup.exists():
            shutil.rmtree(backup)
        out_dir.rename(backup)
    try:
        stage_out.rename(out_dir)
    except Exception:
        if backup is not None and backup.exists() and not out_dir.exists():
            backup.rename(out_dir)
        raise
    else:
        if backup is not None and backup.exists():
            shutil.rmtree(backup)


def zip_directory(src_dir, zip_path, prefix, date_time=(2026, 1, 1, 0, 0, 0)):
    """Deterministically pack src_dir into zip_path under top-level prefix/."""
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for path in sorted(src_dir.rglob("*")):
            if path.is_file():
                arcname = f"{prefix}/{path.relative_to(src_dir).as_posix()}"
                info = zipfile.ZipInfo(filename=arcname, date_time=date_time)
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = 0o644 << 16
                zf.writestr(info, path.read_bytes())


def zip_working_tree(zip_path, prefix, date_time, cwd=ROOT):
    """Pack tracked working-tree files deterministically (used with --allow-dirty for bundle consistency)."""
    tracked = run_checked(["git", "ls-files"], cwd=cwd).splitlines()
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for rel in sorted(tracked):
            path = cwd / rel
            if path.is_file():
                arcname = f"{prefix}/{Path(rel).as_posix()}"
                info = zipfile.ZipInfo(filename=arcname, date_time=date_time)
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = 0o644 << 16
                zf.writestr(info, path.read_bytes())


def export_platform_zip(kconf_mod, stage_dir, platform, extra_syms, out_zip, prefix, date_time):
    cfg_dir = stage_dir / f"cfg_{prefix}"
    cfg_dir.mkdir(parents=True, exist_ok=True)
    cfg = kconf_mod.new_config()
    all_mods = kconf_mod.l0_l2_modules(cfg)
    cfg.syms[platform].set_value("y")
    for sym in extra_syms:
        if sym.endswith("=n"):
            cfg.syms[sym[:-2]].set_value("n")
        else:
            cfg.syms[sym].set_value("y")
    all_apps = sorted(
        sym.name for sym in cfg.unique_defined_syms
        if sym.name.startswith("APP_")
    )
    all_target_syms = (*all_mods, *APP_COMMON_MODS, *all_apps)
    for name in all_target_syms:
        cfg.syms[name].set_value("y")
    kconf_mod.generate(cfg, cfg_dir)
    cfg_file = cfg_dir / ".config"
    cfg.write_config(str(cfg_file), save_old=False)
    for name in all_target_syms:
        if cfg.syms[name].str_value != "y":
            raise AssertionError(f"{platform}: failed to enable {name}")

    export_dir = stage_dir / prefix
    run_checked([sys.executable, "-B", ROOT / "tools/export/dpc_export.py", "-c", cfg_file, "-o", export_dir])
    zip_directory(export_dir, out_zip, prefix, date_time=date_time)


def extract_changelog_section(ver):
    text = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    pattern = re.compile(rf"^## \[{re.escape(ver)}\].*?(?=^## \[|\Z)", re.MULTILINE | re.DOTALL)
    match = pattern.search(text)
    if not match:
        raise ValueError(f"CHANGELOG.md missing section for version [{ver}]")
    return match.group(0).strip()


def sha256_file(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def main():
    ver = read_versions()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out-dir", default=f"build/release/dpck-v{ver}", help="Release output directory")
    parser.add_argument("--skip-checks", action="store_true", help="Skip fast tree/style/plan checks")
    parser.add_argument("--skip-chm", action="store_true", help="Skip Windows CHM manual generation")
    parser.add_argument("--allow-dirty", action="store_true", help="Allow local preview packaging with uncommitted changes")
    parser.add_argument("--force", action="store_true", help="Allow replacing an existing non-empty --out-dir")
    args = parser.parse_args()

    dirty = run_checked(["git", "status", "--porcelain"])
    if dirty and not args.allow_dirty:
        sys.exit("Working tree is not clean. Commit changes first or pass --allow-dirty.")

    head_sha = run_checked(["git", "rev-parse", "HEAD"])
    zip_dt = get_head_zip_date_time()

    if not args.skip_checks:
        for script_cmd in (
            [sys.executable, "-B", ROOT / "tools/ci/check_tree.py"],
            [sys.executable, "-B", ROOT / "tools/ci/check_code_style.py", "--check"],
            [sys.executable, "-B", ROOT / "tools/codegen/gen_precision.py", "--check"],
            [sys.executable, "-B", ROOT / "tools/meta/sync_modules.py", "--check"],
        ):
            run_checked(script_cmd)

    out_dir = (ROOT / args.out_dir).resolve() if not Path(args.out_dir).is_absolute() else Path(args.out_dir).resolve()
    try:
        validate_out_dir(out_dir, force=args.force)
    except (ValueError, FileExistsError) as exc:
        sys.exit(str(exc))

    out_dir.parent.mkdir(parents=True, exist_ok=True)
    kconf_mod = load_kconfig()
    with tempfile.TemporaryDirectory(prefix=".dpck-release-", dir=out_dir.parent) as tmp:
        stage = Path(tmp)
        stage_out = stage / "bundle"
        stage_out.mkdir(parents=True, exist_ok=True)

        # 1. Source archive: match HEAD when clean; pack working tree consistently when --allow-dirty
        src_zip = stage_out / f"dpck-v{ver}-src.zip"
        if dirty:
            zip_working_tree(src_zip, f"dpck-v{ver}", date_time=zip_dt)
        else:
            run_checked(["git", "archive", "--format=zip", f"--prefix=dpck-v{ver}/", "-o", src_zip, "HEAD"])

        # 2 & 3. Platform export archives (full L1/L2 + L3/common + all L3 apps)
        export_platform_zip(
            kconf_mod,
            stage,
            "PLATFORM_ZYNQ7000",
            ("CORE_CPU0", "ENABLE_F64"),
            stage_out / f"dpck-v{ver}-export-zynq7000.zip",
            f"dpck-v{ver}-export-zynq7000",
            zip_dt,
        )
        export_platform_zip(
            kconf_mod,
            stage,
            "PLATFORM_F2837XS",
            ("ENABLE_CLA", "SECT_RAMFUNC_ENABLE", "CLA_MOD_PI", "CLA_MOD_FOC_CURRENT", "ENABLE_F64=n"),
            stage_out / f"dpck-v{ver}-export-f2837xs.zip",
            f"dpck-v{ver}-export-f2837xs",
            zip_dt,
        )
        export_platform_zip(
            kconf_mod,
            stage,
            "PLATFORM_CORTEX_M",
            ("CORTEX_M_M4F", "SECT_RAMFUNC_ENABLE", "ENABLE_F64=n"),
            stage_out / f"dpck-v{ver}-export-cortex-m4f.zip",
            f"dpck-v{ver}-export-cortex-m4f",
            zip_dt,
        )
        export_platform_zip(
            kconf_mod,
            stage,
            "PLATFORM_CORTEX_M",
            ("CORTEX_M_M7F_DP", "SECT_RAMFUNC_ENABLE", "SECT_FASTDATA_ENABLE", "ENABLE_F64"),
            stage_out / f"dpck-v{ver}-export-cortex-m7f.zip",
            f"dpck-v{ver}-export-cortex-m7f",
            zip_dt,
        )

        # 4. Windows CHM manual
        chm_name = f"dpck-v{ver}-manual.chm"
        if not args.skip_chm:
            tmp_chm = stage / chm_name
            run_checked([sys.executable, "-B", ROOT / "tools/docs/build_chm.py", "--out", tmp_chm])
            shutil.copy2(tmp_chm, stage_out / chm_name)

        # 5. Release Notes
        changelog_sec = extract_changelog_section(ver)
        artifacts = sorted(p for p in stage_out.iterdir() if p.is_file())
        rows = "\n".join(f"| `{p.name}` | {p.stat().st_size:,} B |" for p in artifacts)
        dirty_tag = " (`dirty working tree - local preview only`)" if dirty else ""
        notes = (
            f"# DPCK v{ver} 发布说明（Release Notes）\n\n"
            f"- **发布版本**：`v{ver}`{dirty_tag}\n"
            f"- **Git Commit**：`{head_sha}`\n"
            f"- **许可证**：Apache-2.0\n\n"
            f"## 发布产物清单\n\n"
            f"| 文件名 | 大小 |\n"
            f"|---|---:|\n"
            f"{rows}\n"
            f"| `RELEASE_NOTES.md` | 本说明文件 |\n"
            f"| `SHA256SUMS.txt` | 全部产物 SHA-256 校验清单 |\n\n"
            f"---\n\n"
            f"{changelog_sec}\n"
        )
        (stage_out / "RELEASE_NOTES.md").write_bytes(notes.encode("utf-8"))

        # 6. SHA256SUMS.txt
        final_files = sorted(p for p in stage_out.iterdir() if p.is_file() and p.name != "SHA256SUMS.txt")
        sums = "\n".join(f"{sha256_file(p)}  {p.name}" for p in final_files) + "\n"
        (stage_out / "SHA256SUMS.txt").write_bytes(sums.encode("utf-8"))

        commit_release_dir(stage_out, out_dir)

    final_files = sorted(p for p in out_dir.iterdir() if p.is_file() and p.name != "SHA256SUMS.txt")
    print(f"Packaged DPCK v{ver} release into: {out_dir}")
    for p in [*final_files, out_dir / "SHA256SUMS.txt"]:
        print(f"  {p.name:36s}  {p.stat().st_size:>10,} bytes")


if __name__ == "__main__":
    main()
