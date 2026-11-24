# SPDX-License-Identifier: Apache-2.0
"""Package an official DPCK release (source archive, CCS/Vitis exports, CHM manual, notes, SHA256SUMS)."""

import argparse
import hashlib
import importlib.util
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
APP_COMMON_MODS = ("MOD_FSM", "MOD_RATEDIV", "MOD_PARAM_SHADOW", "MOD_SEQ", "MOD_SCOPE", "MOD_APP_COMMON")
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


def zip_directory(src_dir, zip_path, prefix):
    """Deterministically pack src_dir into zip_path under top-level prefix/."""
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for path in sorted(src_dir.rglob("*")):
            if path.is_file():
                arcname = f"{prefix}/{path.relative_to(src_dir).as_posix()}"
                zf.write(path, arcname)


def export_platform_zip(kconf_mod, stage_dir, platform, extra_syms, out_zip, prefix):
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
    for name in (*all_mods, *APP_COMMON_MODS, *APP_POWER_EXT_MODS, *APP_ENERGY_VIENNA_MODS, *APP_MOTOR_EXT_MODS):
        cfg.syms[name].set_value("y")
    kconf_mod.generate(cfg, cfg_dir)
    cfg_file = cfg_dir / ".config"
    cfg.write_config(str(cfg_file), save_old=False)
    for name in (*all_mods, *APP_COMMON_MODS, *APP_POWER_EXT_MODS, *APP_ENERGY_VIENNA_MODS, *APP_MOTOR_EXT_MODS):
        if cfg.syms[name].str_value != "y":
            raise AssertionError(f"{platform}: failed to enable {name}")

    export_dir = stage_dir / prefix
    run_checked([sys.executable, "-B", ROOT / "tools/export/dpc_export.py", "-c", cfg_file, "-o", export_dir])
    zip_directory(export_dir, out_zip, prefix)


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
    parser.add_argument("--allow-dirty", action="store_true", help="Allow packaging with uncommitted changes")
    args = parser.parse_args()

    dirty = run_checked(["git", "status", "--porcelain"])
    if dirty and not args.allow_dirty:
        sys.exit("Working tree is not clean. Commit changes first or pass --allow-dirty.")

    head_sha = run_checked(["git", "rev-parse", "HEAD"])

    if not args.skip_checks:
        for script_cmd in (
            [sys.executable, "-B", ROOT / "tools/ci/check_tree.py"],
            [sys.executable, "-B", ROOT / "tools/ci/check_code_style.py", "--check"],
            [sys.executable, "-B", ROOT / "tools/codegen/gen_precision.py", "--check"],
            [sys.executable, "-B", ROOT / "tools/meta/sync_modules.py", "--check"],
        ):
            run_checked(script_cmd)

    out_dir = (ROOT / args.out_dir).resolve() if not Path(args.out_dir).is_absolute() else Path(args.out_dir).resolve()
    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    # 1. Source archive from git HEAD
    src_zip = out_dir / f"dpck-v{ver}-src.zip"
    run_checked(["git", "archive", "--format=zip", f"--prefix=dpck-v{ver}/", "-o", src_zip, "HEAD"])

    # 2 & 3. Platform export archives (full 79 L1/L2 + 5 L3/common + M3)
    kconf_mod = load_kconfig()
    with tempfile.TemporaryDirectory(prefix="dpck-release-") as tmp:
        stage = Path(tmp)
        export_platform_zip(
            kconf_mod,
            stage,
            "PLATFORM_ZYNQ7000",
            ("CORE_CPU0", "M3", "ENABLE_F64"),
            out_dir / f"dpck-v{ver}-export-zynq7000.zip",
            f"dpck-v{ver}-export-zynq7000",
        )
        export_platform_zip(
            kconf_mod,
            stage,
            "PLATFORM_F2837XS",
            ("ENABLE_CLA", "SECT_RAMFUNC_ENABLE", "M3", "CLA_MOD_PI", "CLA_MOD_FOC_CURRENT", "ENABLE_F64=n"),
            out_dir / f"dpck-v{ver}-export-f2837xs.zip",
            f"dpck-v{ver}-export-f2837xs",
        )
        export_platform_zip(
            kconf_mod,
            stage,
            "PLATFORM_CORTEX_M",
            ("CORTEX_M_M4F", "SECT_RAMFUNC_ENABLE", "M3", "ENABLE_F64=n"),
            out_dir / f"dpck-v{ver}-export-cortex-m4f.zip",
            f"dpck-v{ver}-export-cortex-m4f",
        )
        export_platform_zip(
            kconf_mod,
            stage,
            "PLATFORM_CORTEX_M",
            ("CORTEX_M_M7F_DP", "SECT_RAMFUNC_ENABLE", "SECT_FASTDATA_ENABLE", "M3", "ENABLE_F64"),
            out_dir / f"dpck-v{ver}-export-cortex-m7f.zip",
            f"dpck-v{ver}-export-cortex-m7f",
        )

        # 4. Windows CHM manual (built in temp dir so chm_stage does not pollute out_dir)
        chm_name = f"dpck-v{ver}-manual.chm"
        if not args.skip_chm:
            tmp_chm = stage / chm_name
            run_checked([sys.executable, "-B", ROOT / "tools/docs/build_chm.py", "--out", tmp_chm])
            shutil.copy2(tmp_chm, out_dir / chm_name)

    # 5. Release Notes
    changelog_sec = extract_changelog_section(ver)
    artifacts = sorted(p for p in out_dir.iterdir() if p.is_file())
    rows = "\n".join(f"| `{p.name}` | {p.stat().st_size:,} B |" for p in artifacts)
    notes = (
        f"# DPCK v{ver} 发布说明（Release Notes）\n\n"
        f"- **发布版本**：`v{ver}`\n"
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
    (out_dir / "RELEASE_NOTES.md").write_bytes(notes.encode("utf-8"))

    # 6. SHA256SUMS.txt
    final_files = sorted(p for p in out_dir.iterdir() if p.is_file() and p.name != "SHA256SUMS.txt")
    sums = "\n".join(f"{sha256_file(p)}  {p.name}" for p in final_files) + "\n"
    (out_dir / "SHA256SUMS.txt").write_bytes(sums.encode("utf-8"))

    print(f"Packaged DPCK v{ver} release into: {out_dir}")
    for p in [*final_files, out_dir / "SHA256SUMS.txt"]:
        print(f"  {p.name:36s}  {p.stat().st_size:>10,} bytes")


if __name__ == "__main__":
    main()
