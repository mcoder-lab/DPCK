# SPDX-License-Identifier: Apache-2.0
"""Sync self-contained CCS 12.8.0 .projectspec & autoconf from Kconfig, and verify via TI cl2000."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

EX_DIR = Path(__file__).resolve().parent
ROOT = EX_DIR.parents[1]


def collect_dpck_headers(include_root):
    """Collect all f32/common public headers under include/ (skip generated *_f64.h for FPU32)."""
    headers = []
    for path in sorted(include_root.rglob("*.h")):
        if path.name.endswith("_f64.h") or path.name == "dpc_autoconf.h":
            continue
        headers.append(path.relative_to(include_root).as_posix())
    return headers


def generate_projectspec(cpu_sources, cla_sources, headers, standalone=False):
    """Emit a 100% self-contained TI CCS 12.x .projectspec (action=copy, zero DPCK_ROOT pathVariable)."""
    common_flags = (
        "-v28 -ml -mt --abi=eabi --c99 --fp_mode=strict "
        "--cla_support=cla1 --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2 "
        "--gen_func_subsections=on --define=CPU1 "
        "--diag_warning=225 --display_error_number "
        "-I${PROJECT_ROOT}/src -I${PROJECT_ROOT}/dpck/include"
    )
    linker_flags = "--rom_model --entry_point=_c_int00 --stack_size=0x300 --warn_sections"

    lines = [
        "<projectSpec>",
        "  <project",
        '        name="dpck_f28377s_demo"',
        '        device="TMS320F28377S"',
        '        outputFormat="ELF"',
        '        launchWizard="False"',
        '        linkerCommandFile=""',
        "        >",
        f'    <configuration name="CPU1_RAM_Debug" compilerBuildOptions="--opt_level=off -g {common_flags}" linkerBuildOptions="{linker_flags}" />',
        f'    <configuration name="CPU1_RAM_Release" compilerBuildOptions="--opt_level=3 --opt_for_speed=4 {common_flags}" linkerBuildOptions="{linker_flags}" />',
        "",
        '    <file action="copy" path="src/main.c" targetDirectory="src" />',
        '    <file action="copy" path="src/dpck_cla_shared.h" targetDirectory="src" />',
        '    <file action="copy" path="src/dpck_cla_tasks.cla" targetDirectory="src" />',
    ]
    if standalone:
        lines.extend([
            '    <file action="copy" path="src/dpc_dbg_proto.h" targetDirectory="src" />',
            '    <file action="copy" path="cmd/dpck_f28377s_ram.cmd" targetDirectory="cmd" />',
            '    <file action="copy" path="targetConfigs/TMS320F28377S.ccxml" targetDirectory="targetConfigs" />',
            '    <file action="copy" path="dpck/include/L0/core/dpc_autoconf.h" targetDirectory="dpck/include/L0/core" />',
        ])
        for rel in headers:
            parent = Path(rel).parent.as_posix()
            tdir = "dpck/include" if parent == "." else f"dpck/include/{parent}"
            lines.append(f'    <file action="copy" path="dpck/include/{rel}" targetDirectory="{tdir}" />')
        for rel in cpu_sources + cla_sources:
            parent = Path(rel).parent.as_posix()
            lines.append(f'    <file action="copy" path="dpck/{rel}" targetDirectory="dpck/{parent}" />')
    else:
        lines.extend([
            '    <file action="copy" path="../../examples/common/dpc_dbg_proto.h" targetDirectory="src" />',
            '    <file action="copy" path="cmd/dpck_f28377s_ram.cmd" targetDirectory="cmd" />',
            '    <file action="copy" path="targetConfigs/TMS320F28377S.ccxml" targetDirectory="targetConfigs" />',
            '    <file action="copy" path="generated/L0/core/dpc_autoconf.h" targetDirectory="dpck/include/L0/core" />',
        ])
        for rel in headers:
            parent = Path(rel).parent.as_posix()
            tdir = "dpck/include" if parent == "." else f"dpck/include/{parent}"
            lines.append(f'    <file action="copy" path="../../include/{rel}" targetDirectory="{tdir}" />')
        for rel in cpu_sources + cla_sources:
            parent = Path(rel).parent.as_posix()
            lines.append(f'    <file action="copy" path="../../{rel}" targetDirectory="dpck/{parent}" />')

    lines.extend([
        "  </project>",
        "</projectSpec>",
        "",
    ])
    return "\n".join(lines)


def materialize_from_projectspec(spec_path, dest_dir):
    """Simulate CCS 12.8.0 import: copy ONLY files listed in .projectspec into an isolated folder."""
    spec_dir = spec_path.resolve().parent
    tree = ET.parse(spec_path)
    root = tree.getroot()
    if root.findall(".//pathVariable"):
        raise AssertionError("projectspec must not rely on external pathVariable")
    copied = []
    for elem in root.findall(".//file"):
        action = elem.attrib.get("action")
        if action != "copy":
            raise AssertionError(f"expected action='copy' for self-contained CCS import, got {action!r}")
        src = (spec_dir / elem.attrib["path"]).resolve()
        if not src.is_file():
            raise FileNotFoundError(f"missing file referenced by projectspec: {elem.attrib['path']} -> {src}")
        tdir = elem.attrib.get("targetDirectory", "")
        dst = dest_dir / tdir / src.name
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        copied.append(dst)
    return copied


def build_isolated_with_cl2000(cgt_root, spec_path, build_dir):
    """Import .projectspec into an isolated directory and compile/link using ONLY project-local includes."""
    cl2000 = cgt_root / "bin" / ("cl2000.exe" if sys.platform == "win32" else "cl2000")
    if not cl2000.is_file():
        sys.exit(f"cl2000 not found at {cl2000}")

    proj_dir = build_dir / "imported_proj"
    if proj_dir.exists():
        shutil.rmtree(proj_dir)
    proj_dir.mkdir(parents=True, exist_ok=True)
    copied = materialize_from_projectspec(spec_path, proj_dir)

    obj_dir = build_dir / "obj"
    obj_dir.mkdir(parents=True, exist_ok=True)
    includes = [
        cgt_root / "include",
        proj_dir / "src",
        proj_dir / "dpck/include",
    ]
    common = [
        str(cl2000), "-v28", "-ml", "-mt", "--abi=eabi", "--c99", "--fp_mode=strict",
        "--cla_support=cla1", "--float_support=fpu32", "--tmu_support=tmu0", "--vcu_support=vcu2",
        "--gen_func_subsections=on", "--opt_level=3", "--opt_for_speed=4",
        "--define=CPU1", "--emit_warnings_as_errors", "--display_error_number", "--compile_only",
        *(f"--include_path={inc}" for inc in includes),
    ]

    compilable = sorted(p for p in copied if p.suffix in (".c", ".cla"))
    cmd_files = [p for p in copied if p.suffix == ".cmd"]
    if len(cmd_files) != 1:
        raise AssertionError(f"expected exactly 1 .cmd linker file, found {len(cmd_files)}")

    objs = []
    for idx, src in enumerate(compilable):
        obj = obj_dir / f"{idx:03d}_{src.stem}.obj"
        subprocess.run([*common, f"--output_file={obj}", str(src)], cwd=obj_dir, check=True)
        objs.append(obj)

    out_elf = build_dir / "dpck_f28377s_demo.out"
    map_file = build_dir / "dpck_f28377s_demo.map"
    subprocess.run(
        [
            str(cl2000), "--abi=eabi", "--float_support=fpu32", "--run_linker",
            "--rom_model", "--entry_point=_c_int00", "--stack_size=0x300",
            "--warn_sections", "--emit_warnings_as_errors",
            f"--output_file={out_elf}", f"--map_file={map_file}",
            f"--search_path={cgt_root / 'lib'}",
            *(str(o) for o in objs),
            "--library=rts2800_fpu32_eabi.lib",
            str(cmd_files[0]),
        ],
        cwd=build_dir,
        check=True,
    )
    print(f"PASS CCS F28377S isolated import & build: {out_elf} ({out_elf.stat().st_size:,} bytes; "
          f"{len(copied)} copied project files, {len(compilable)} compiled, 0 external deps)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", action="store_true", help="Simulate isolated CCS import and compile/link with cl2000")
    parser.add_argument("--cgt", type=Path, help="TI C2000 CGT root directory (required with --build)")
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build/ccs_f28377s_demo")
    parser.add_argument("--export-standalone", type=Path, help="Export a fully standalone CCS 12.8.0 project folder")
    args = parser.parse_args()

    with tempfile.TemporaryDirectory(prefix="dpck-ccs-sync-") as tmp:
        stage = Path(tmp)
        subprocess.run(
            [
                sys.executable, "-B", str(ROOT / "tools/kconfig/dpc_kconfig.py"),
                "defconfig", str(EX_DIR / "config/f28377s_demo_defconfig"),
                "-o", str(stage),
            ],
            check=True,
        )
        gen_hdr = stage / "generated/L0/core/dpc_autoconf.h"
        dst_hdr = EX_DIR / "generated/L0/core/dpc_autoconf.h"
        dst_hdr.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(gen_hdr, dst_hdr)

        cpu_sources = (stage / "generated/dpc_sources.txt").read_text(encoding="utf-8").splitlines()
        cla_sources = (stage / "generated/dpc_sources_cla.txt").read_text(encoding="utf-8").splitlines()

    headers = collect_dpck_headers(ROOT / "include")
    spec_path = EX_DIR / "dpck_f28377s_demo.projectspec"
    spec_path.write_bytes(generate_projectspec(cpu_sources, cla_sources, headers, standalone=False).encode("utf-8"))
    print(f"Synced self-contained CCS 12.8.0 projectspec: {spec_path} "
          f"({len(cpu_sources)} CPU + {len(cla_sources)} CLA + {len(headers)} headers)")

    if args.export_standalone:
        out_dir = args.export_standalone.resolve()
        if out_dir.exists():
            shutil.rmtree(out_dir)
        out_dir.mkdir(parents=True, exist_ok=True)
        materialize_from_projectspec(spec_path, out_dir)
        standalone_spec = out_dir / "dpck_f28377s_demo.projectspec"
        standalone_spec.write_bytes(
            generate_projectspec(cpu_sources, cla_sources, headers, standalone=True).encode("utf-8")
        )
        shutil.copy2(EX_DIR / "README.md", out_dir / "README.md")
        print(f"Exported standalone CCS 12.8.0 project folder: {out_dir}")
        spec_to_build = standalone_spec
    else:
        spec_to_build = spec_path

    if args.build:
        if not args.cgt:
            sys.exit("--cgt <TI_CGT_ROOT> is required with --build")
        build_dir = args.build_dir.resolve()
        build_dir.mkdir(parents=True, exist_ok=True)
        build_isolated_with_cl2000(args.cgt.resolve(), spec_to_build, build_dir)


if __name__ == "__main__":
    main()
