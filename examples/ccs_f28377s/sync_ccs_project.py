# SPDX-License-Identifier: Apache-2.0
"""Sync CCS 12.8.0 .projectspec & autoconf from Kconfig, and optionally compile/link via TI cl2000."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

EX_DIR = Path(__file__).resolve().parent
ROOT = EX_DIR.parents[1]


def generate_projectspec(cpu_sources, cla_sources):
    """Emit TI CCS 12.x portable .projectspec (EABI + C99 + FPU32 + TMU0 + VCU2 + CLA1)."""
    common_flags = (
        "-v28 -ml -mt --abi=eabi --c99 --fp_mode=strict "
        "--cla_support=cla1 --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2 "
        "--gen_func_subsections=on --define=CPU1 "
        "--diag_warning=225 --display_error_number "
        "-I${PROJECT_ROOT}/src -I${PROJECT_ROOT}/generated "
        "-I${DPCK_ROOT}/include -I${DPCK_ROOT}/examples/common"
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
        '    <pathVariable name="DPCK_ROOT" path="../.." scope="project" />',
        "",
        '    <file action="copy" path="src/main.c" targetDirectory="src" />',
        '    <file action="copy" path="src/dpck_cla_shared.h" targetDirectory="src" />',
        '    <file action="copy" path="src/dpck_cla_tasks.cla" targetDirectory="src" />',
        '    <file action="copy" path="generated/L0/core/dpc_autoconf.h" targetDirectory="generated/L0/core" />',
        '    <file action="copy" path="cmd/dpck_f28377s_ram.cmd" targetDirectory="cmd" />',
        '    <file action="copy" path="targetConfigs/TMS320F28377S.ccxml" targetDirectory="targetConfigs" />',
    ]
    for rel in cpu_sources:
        parent = Path(rel).parent.as_posix()
        lines.append(f'    <file action="link" path="../../{rel}" targetDirectory="dpck/{parent}" />')
    for rel in cla_sources:
        parent = Path(rel).parent.as_posix()
        lines.append(f'    <file action="link" path="../../{rel}" targetDirectory="dpck/{parent}" />')
    lines.extend([
        "  </project>",
        "</projectSpec>",
        "",
    ])
    return "\n".join(lines)


def build_with_cl2000(cgt_root, cpu_sources, cla_sources, build_dir):
    cl2000 = cgt_root / "bin" / ("cl2000.exe" if sys.platform == "win32" else "cl2000")
    if not cl2000.is_file():
        sys.exit(f"cl2000 not found at {cl2000}")

    obj_dir = build_dir / "obj"
    obj_dir.mkdir(parents=True, exist_ok=True)
    includes = [
        cgt_root / "include",
        EX_DIR / "src",
        EX_DIR / "generated",
        ROOT / "include",
        ROOT / "examples/common",
    ]
    common = [
        str(cl2000), "-v28", "-ml", "-mt", "--abi=eabi", "--c99", "--fp_mode=strict",
        "--cla_support=cla1", "--float_support=fpu32", "--tmu_support=tmu0", "--vcu_support=vcu2",
        "--gen_func_subsections=on", "--opt_level=3", "--opt_for_speed=4",
        "--define=CPU1", "--emit_warnings_as_errors", "--display_error_number", "--compile_only",
        *(f"--include_path={inc}" for inc in includes),
    ]

    all_srcs = [
        EX_DIR / "src/main.c",
        EX_DIR / "src/dpck_cla_tasks.cla",
        *(ROOT / s for s in cpu_sources),
        *(ROOT / s for s in cla_sources),
    ]
    objs = []
    for idx, src in enumerate(all_srcs):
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
            str(EX_DIR / "cmd/dpck_f28377s_ram.cmd"),
        ],
        cwd=build_dir,
        check=True,
    )
    print(f"PASS CCS F28377S demo build: {out_elf} ({out_elf.stat().st_size:,} bytes; "
          f"{len(cpu_sources)} CPU + {len(cla_sources)} CLA DPCK files)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", action="store_true", help="Compile and link with TI C2000 CGT cl2000")
    parser.add_argument("--cgt", type=Path, help="TI C2000 CGT root directory (required with --build)")
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build/ccs_f28377s_demo")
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

    spec_path = EX_DIR / "dpck_f28377s_demo.projectspec"
    spec_path.write_bytes(generate_projectspec(cpu_sources, cla_sources).encode("utf-8"))
    print(f"Synced CCS 12.8.0 projectspec: {spec_path} ({len(cpu_sources)} CPU + {len(cla_sources)} CLA sources)")

    if args.build:
        if not args.cgt:
            sys.exit("--cgt <TI_CGT_ROOT> is required with --build")
        build_dir = args.build_dir.resolve()
        build_dir.mkdir(parents=True, exist_ok=True)
        build_with_cl2000(args.cgt.resolve(), cpu_sources, cla_sources, build_dir)


if __name__ == "__main__":
    main()
