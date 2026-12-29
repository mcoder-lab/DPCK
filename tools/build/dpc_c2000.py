# SPDX-License-Identifier: Apache-2.0
"""Build independent TI C28x/CLA archives and, with C2000Ware, the RAM PIL image."""

import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
PIL = ROOT / "test/pil/f2837xs"
UNIT = ROOT / "test/unit/L2/ctrl/controller"
GOLDEN = ROOT / "test/golden/L2/ctrl/controller"

COMMON = ("--abi=eabi", "--c99", "--fp_mode=strict", "--gen_func_subsections=on",
          "--emit_warnings_as_errors", "--display_error_number")
CPU_FLAGS = ("--float_support=fpu32", "--tmu_support=tmu0", "--vcu_support=vcu2")
CLA_FLAGS = ("--cla_support=cla1",)


def run(args, cwd):
    subprocess.run([str(arg) for arg in args], cwd=cwd, check=True)


def tool(cgt, name):
    suffix = ".exe" if os.name == "nt" else ""
    path = cgt / "bin" / (name + suffix)
    if not path.is_file():
        raise ValueError(f"missing TI tool: {path}")
    return path


def objects(cgt, build, role, source_files, flags, includes):
    output = build / "obj" / role
    output.mkdir(parents=True, exist_ok=True)
    compiler = tool(cgt, "cl2000")
    args = [compiler, *COMMON, *flags, "--compile_only"]
    args.extend(f"--include_path={path}" for path in (cgt / "include", *includes))

    produced = []
    for path in source_files:
        obj = output / (path.stem + ".obj")
        run([*args, f"--output_file={obj}", path], output)
        produced.append(obj)
    return produced


def archive(cgt, output, inputs):
    # 用新归档替换旧文件。关闭某模块后，不会保留旧归档中的对象。
    pending = output.with_name(output.stem + ".pending" + output.suffix)
    pending.unlink(missing_ok=True)
    run([tool(cgt, "ar2000"), "rq", pending, *inputs], output.parent)
    pending.replace(output)


def build_pil(cgt, ware, build, flags, common_includes, cpu_lib, cla_lib):
    driver = ware / "driverlib/f2837xs/driverlib"
    driverlib = driver / "ccs/Release/driverlib.lib"
    if not driverlib.is_file():
        raise ValueError(f"missing C2000Ware F2837xS driverlib: {driverlib}")
    includes = (*common_includes, UNIT, GOLDEN, PIL, ROOT / "test/support")
    checks = [UNIT / "dpc_pi_checks.c"]
    cfg_lines = set((build / ".config").read_text(encoding="utf-8").splitlines())
    m1_req = {
        "DPC_CFG_MOD_INTERP1D=y", "DPC_CFG_MOD_BIQUAD=y", "DPC_CFG_MOD_3P3Z=y",
        "DPC_CFG_MOD_ADC_CAL=y", "DPC_CFG_MOD_THRESH=y",
        "DPC_CFG_APP_MC_FOC=y", "DPC_CFG_APP_BUCK=y",
    }
    if m1_req.issubset(cfg_lines):
        checks.extend((ROOT / "test/unit/dpc_m1_checks.c", ROOT / "test/sil/dpc_m1_sil.c"))
        includes += tuple(ROOT / path for path in ("test/unit", "test/sil", "test/golden/L1"))
    cpu_objects = objects(cgt, build, "pil-cpu",
                          [PIL / "dpc_f2837xs_pil.c", *checks,
                           ROOT / "test/support/dpc_test_assert.c"],
                          (*flags, *CPU_FLAGS), (*includes, driver))
    cla_objects = objects(cgt, build, "pil-cla", [PIL / "dpc_f2837xs_pil_task.cla"],
                          (*flags, *CLA_FLAGS), includes)

    image = build / "dpck_f28377s.out"
    map_file = build / "dpck_f28377s.map"
    run([tool(cgt, "cl2000"), "--abi=eabi", "--float_support=fpu32", "--run_linker",
         "--rom_model", "--entry_point=_c_int00", "--stack_size=0x300", "--warn_sections",
         "--emit_warnings_as_errors", f"--output_file={image}", f"--map_file={map_file}",
         f"--search_path={cgt / 'lib'}", *cpu_objects, *cla_objects,
         f"--library={cpu_lib}", f"--library={cla_lib}", f"--library={driverlib}",
         "--library=rts2800_fpu32_eabi.lib", PIL / "dpck_f2837xs_ram.cmd"], build)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--cgt", required=True, type=Path)
    parser.add_argument("--ware", type=Path)
    parser.add_argument("--config", choices=["Debug", "Release"], default="Release")
    args = parser.parse_args()

    build, cgt = args.build.resolve(), args.cgt.resolve()
    generated = build / "generated"
    lib = build / "lib"
    lib.mkdir(parents=True, exist_ok=True)
    flags = ("--opt_level=3", "--opt_for_speed=4") if args.config == "Release" else ()
    includes = (ROOT / "include", generated)

    cpu_sources = [ROOT / path for path in (generated / "dpc_sources.txt").read_text().splitlines()]
    cla_sources = [ROOT / path for path in (generated / "dpc_sources_cla.txt").read_text().splitlines()]
    cpu_lib, cla_lib = lib / "dpck.lib", lib / "dpck_cla.lib"
    archive(cgt, cpu_lib, objects(cgt, build, "c28x", cpu_sources, (*flags, *CPU_FLAGS), includes))
    if cla_sources:
        archive(cgt, cla_lib, objects(cgt, build, "cla", cla_sources, (*flags, *CLA_FLAGS), includes))
    elif cla_lib.exists():
        cla_lib.unlink()

    if args.ware:
        if not cla_sources:
            raise ValueError("PIL requires CLA PI in the active configuration")
        build_pil(cgt, args.ware.resolve(), build, flags, includes, cpu_lib, cla_lib)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"DPCK C2000 build: {error}")
