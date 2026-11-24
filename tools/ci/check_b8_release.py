# SPDX-License-Identifier: Apache-2.0
"""B8 cross-platform, full-library install, and multi-toolchain regression runner."""

import argparse
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def load_kconfig():
    spec = importlib.util.spec_from_file_location("dpc_kconfig_b8", ROOT / "tools/kconfig/dpc_kconfig.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def invoke(*args, env=None):
    cmd = [str(a) for a in args]
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, env=env)
    if proc.returncode:
        sys.exit("failed: " + " ".join(cmd) + "\n" + proc.stdout[-6000:] + "\n" + proc.stderr[-4000:])
    return proc.stdout


APP_COMMON_MODS = ("MOD_FSM", "MOD_RATEDIV", "MOD_PARAM_SHADOW", "MOD_SEQ", "MOD_SCOPE", "MOD_APP_COMMON")
APP_POWER_EXT_MODS = ("APP_FSBB", "APP_BUCK_IL", "APP_PSFB", "APP_INV_1PH", "APP_VSG_PCS")
APP_ENERGY_VIENNA_MODS = ("APP_MPPT", "APP_CHARGER", "APP_BIDIR_DCDC", "APP_VIENNA_PFC")
APP_MOTOR_EXT_MODS = ("APP_MC_MTPA_FW", "APP_MC_SERVO", "APP_MC_HFI", "APP_MC_BLDC")


def write_full_config(kconf_mod, directory, platform, extra_syms):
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
    kconf_mod.generate(cfg, directory)
    cfg.write_config(str(directory / ".config"), save_old=False)
    for name in (*all_mods, *APP_COMMON_MODS, *APP_POWER_EXT_MODS, *APP_ENERGY_VIENNA_MODS, *APP_MOTOR_EXT_MODS):
        if cfg.syms[name].str_value != "y":
            raise AssertionError(f"{platform}: failed to select {name}")
    return directory / ".config", len(all_mods)


def run_zynq(kconf_mod, args):
    if not args.arm_gcc:
        sys.exit("--arm-gcc is required for zynq target")
    arm_gcc = Path(args.arm_gcc).resolve()
    arm_size = arm_gcc.with_name(arm_gcc.name.replace("gcc", "size"))
    toolchain = ROOT / "cmake/toolchains/arm-cortex-a9-none-eabi.cmake"
    with tempfile.TemporaryDirectory(prefix="dpck-b8-zynq-") as tmp:
        base = Path(tmp)
        for core in ("CORE_CPU0", "CORE_CPU1"):
            d = base / core.lower()
            d.mkdir()
            cfg_file, count = write_full_config(kconf_mod, d, "PLATFORM_ZYNQ7000", (core, "M3", "ENABLE_F64"))
            build = d / "build"
            cmake_cmd = [
                "cmake", "-S", ROOT, "-B", build, "-G", args.generator,
                f"-DDPC_CONFIG_FILE={cfg_file}",
                "-DCMAKE_BUILD_TYPE=Release",
                f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
                f"-DDPC_ARM_GCC={arm_gcc}",
            ]
            if core == "CORE_CPU0" and args.qemu:
                cmake_cmd.append(f"-DDPC_QEMU={Path(args.qemu).resolve()}")
            invoke(*cmake_cmd)
            invoke("cmake", "--build", build, "--parallel", "4")
            if core == "CORE_CPU0" and args.qemu:
                out = invoke("ctest", "--test-dir", build, "-V", "--no-tests=error")
                print(out[-2000:].strip(), flush=True)
            size_info = ""
            if arm_size.is_file():
                target_file = build / ("dpck_zynq_qemu.elf" if core == "CORE_CPU0" else "lib/libdpck.a")
                if core == "CORE_CPU0":
                    size_out = invoke(arm_size, build / "dpck_zynq_qemu.elf", build / "dpck_zynq_pil.elf")
                    size_info = "\n" + size_out.strip()
                else:
                    size_out = invoke(arm_size, "-t", target_file)
                    size_info = "\n" + "\n".join(size_out.strip().splitlines()[-3:])
            print(f"PASS B8 Zynq {core}: {count} L1/L2 + M3 + f64 built"
                  + (" & QEMU verified" if (core == "CORE_CPU0" and args.qemu) else "")
                  + size_info, flush=True)


def run_cortex_m(kconf_mod, args):
    if not args.arm_gcc:
        sys.exit("--arm-gcc is required for cortex-m target")
    arm_gcc = Path(args.arm_gcc).resolve()
    arm_size = arm_gcc.with_name(arm_gcc.name.replace("gcc", "size"))
    variants = (
        ("m4f", "cmake/toolchains/arm-cortex-m4f-none-eabi.cmake",
         ("CORTEX_M_M4F", "SECT_RAMFUNC_ENABLE", "M3", "ENABLE_F64=n")),
        ("m7f", "cmake/toolchains/arm-cortex-m7f-none-eabi.cmake",
         ("CORTEX_M_M7F_DP", "SECT_RAMFUNC_ENABLE", "SECT_FASTDATA_ENABLE", "M3", "ENABLE_F64")),
    )
    with tempfile.TemporaryDirectory(prefix="dpck-b8-cortexm-") as tmp:
        base = Path(tmp)
        for tag, tc_rel, syms in variants:
            d = base / tag
            d.mkdir()
            cfg_file, count = write_full_config(kconf_mod, d, "PLATFORM_CORTEX_M", syms)
            build = d / "build"
            invoke(
                "cmake", "-S", ROOT, "-B", build, "-G", args.generator,
                f"-DDPC_CONFIG_FILE={cfg_file}",
                "-DCMAKE_BUILD_TYPE=Release",
                f"-DCMAKE_TOOLCHAIN_FILE={ROOT / tc_rel}",
                f"-DDPC_ARM_GCC={arm_gcc}",
            )
            invoke("cmake", "--build", build, "--parallel", "4")
            lib_file = build / "lib/libdpck.a"
            if not lib_file.is_file():
                raise AssertionError(f"missing Cortex-M {tag} artifact: {lib_file}")
            size_info = ""
            if arm_size.is_file():
                size_out = invoke(arm_size, "-t", lib_file)
                size_info = "\n" + "\n".join(size_out.strip().splitlines()[-3:])
            print(f"PASS B8 Cortex-M ({tag}): {count} L1/L2 + M3 built{size_info}", flush=True)


def run_f2837xs(kconf_mod, args):
    if not args.cgt:
        sys.exit("--cgt is required for f2837xs target")
    with tempfile.TemporaryDirectory(prefix="dpck-b8-f2837xs-") as tmp:
        base = Path(tmp)
        cfg_file, count = write_full_config(
            kconf_mod, base, "PLATFORM_F2837XS",
            ("ENABLE_CLA", "SECT_RAMFUNC_ENABLE", "M3", "CLA_MOD_PI", "CLA_MOD_FOC_CURRENT", "ENABLE_F64=n"),
        )
        build = base / "build"
        cmake_cmd = [
            "cmake", "-S", ROOT, "-B", build, "-G", args.generator,
            f"-DDPC_CONFIG_FILE={cfg_file}",
            f"-DTI_CGT_ROOT={Path(args.cgt).resolve()}",
        ]
        if args.ware:
            cmake_cmd.append(f"-DC2000WARE_ROOT={Path(args.ware).resolve()}")
        invoke(*cmake_cmd)
        invoke("cmake", "--build", build)
        for artifact in ("lib/dpck.lib", "lib/dpck_cla.lib"):
            if not (build / artifact).is_file():
                raise AssertionError(f"missing F28377S artifact: {artifact}")
        pil_note = ""
        if args.ware:
            out_file = build / "dpck_f28377s.out"
            if not out_file.is_file():
                raise AssertionError("missing F28377S RAM PIL dpck_f28377s.out")
            pil_note = f" + RAM PIL ({out_file.stat().st_size} bytes)"
        print(f"PASS B8 F28377S C28x+CLA1: {count} L1/L2 + M3 built{pil_note}", flush=True)


def run_msvc(kconf_mod, args):
    with tempfile.TemporaryDirectory(prefix="dpck-b8-msvc-") as tmp:
        base = Path(tmp)
        cfg_file, count = write_full_config(
            kconf_mod, base, "PLATFORM_HOST",
            ("M3", "HOST_BUILD_TESTS", "ENABLE_F64"),
        )
        build = base / "build"
        invoke("cmake", "-S", ROOT, "-B", build, "-G", args.msvc_generator, "-A", "x64",
               f"-DDPC_CONFIG_FILE={cfg_file}")
        invoke("cmake", "--build", build, "--config", "Release", "--parallel", "4")
        out = invoke("ctest", "--test-dir", build, "-C", "Release", "--output-on-failure", "--no-tests=error")
        print(out[-1200:].strip(), flush=True)
        print(f"PASS B8 MSVC ({args.msvc_generator}): {count} L1/L2 + M3 + f64 built & CTest passed", flush=True)


def run_install(kconf_mod, args):
    with tempfile.TemporaryDirectory(prefix="dpck-b8-install-") as tmp:
        base = Path(tmp)
        for f64 in (False, True):
            tag = "f64" if f64 else "f32"
            d = base / tag
            d.mkdir()
            cfg_file, count = write_full_config(
                kconf_mod, d, "PLATFORM_HOST",
                ("ENABLE_F64" if f64 else "ENABLE_F64=n",),
            )
            build = d / "build"
            prefix = d / "install"
            invoke("cmake", "-S", ROOT, "-B", build, "-G", args.generator,
                   "-DCMAKE_BUILD_TYPE=Release", f"-DDPC_CONFIG_FILE={cfg_file}",
                   f"-DCMAKE_INSTALL_PREFIX={prefix}")
            invoke("cmake", "--build", build, "--parallel", "4")
            invoke("cmake", "--install", build)
            f64_headers = list((prefix / "include").rglob("*_f64.h"))
            if not f64 and f64_headers:
                raise AssertionError(f"f32 install leaked f64 headers: {f64_headers[:3]}")
            if f64 and not f64_headers:
                raise AssertionError("f64 install missing f64 headers")
            consumer_src = d / "consumer"
            consumer_src.mkdir()
            (consumer_src / "CMakeLists.txt").write_text(
                "cmake_minimum_required(VERSION 3.20)\n"
                "project(dpck_consumer LANGUAGES C)\n"
                "find_package(dpck CONFIG REQUIRED)\n"
                "add_executable(app main.c)\n"
                "target_link_libraries(app PRIVATE dpck::dpck)\n",
                encoding="utf-8",
            )
            lit = "" if f64 else "f"
            suf = "f64" if f64 else "f32"
            (consumer_src / "main.c").write_text(
                '#include "dpck.h"\n'
                "int main(void) {\n"
                f"  const dpc_ab_{suf}_t v = {{0.4{lit}, 0.1{lit}}};\n"
                f"  dpc_abc_{suf}_t duty;\n"
                f"  if (dpc_svpwm_run_checked_{suf}(&v, 0.02{lit}, DPC_SVPWM_MODE_7SEG, &duty) != DPC_OK) return 1;\n"
                f"  dpc_overmod_{suf}_t om;\n"
                f"  const dpc_overmod_cfg_{suf}_t oc = {{1.0{lit}, 1u, 0u}};\n"
                f"  dpc_overmod_out_{suf}_t ores;\n"
                f"  if (dpc_overmod_init_{suf}(&om, &oc) != DPC_OK) return 2;\n"
                f"  if (dpc_overmod_run_{suf}(&om, &v, &ores) != DPC_OK) return 3;\n"
                "  return (dpc_version_get() > 0u) ? 0 : 4;\n"
                "}\n",
                encoding="utf-8",
            )
            cbuild = d / "cbuild"
            invoke("cmake", "-S", consumer_src, "-B", cbuild, "-G", args.generator,
                   "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_PREFIX_PATH={prefix}")
            invoke("cmake", "--build", cbuild)
            exe = cbuild / ("app.exe" if sys.platform == "win32" else "app")
            invoke(exe)
            print(f"PASS B8 install + find_package(dpck) [{tag}]: {count} L1/L2 modules verified", flush=True)


def run_host_full(kconf_mod, args):
    invoke(sys.executable, ROOT / "tools/codegen/gen_precision.py", "--check")
    with tempfile.TemporaryDirectory(prefix="dpck-b8-host-full-") as tmp:
        base = Path(tmp)
        cfg_file, count = write_full_config(
            kconf_mod, base, "PLATFORM_HOST",
            ("M3", "HOST_BUILD_TESTS", "ENABLE_F64"),
        )
        build = base / "build"
        invoke("cmake", "-S", ROOT, "-B", build, "-G", args.generator,
               f"-DDPC_CONFIG_FILE={cfg_file}",
               "-DCMAKE_BUILD_TYPE=Debug", "-DDPC_FLOAT_TRAPS=ON",
               f"-DDPC_COVERAGE={'ON' if args.coverage else 'OFF'}")
        invoke("cmake", "--build", build, "--parallel", "4")
        out = invoke("ctest", "--test-dir", build, "--output-on-failure", "--no-tests=error")
        print(out[-1200:].strip(), flush=True)
        if args.coverage:
            cov = invoke(sys.executable, ROOT / "tools/ci/check_coverage.py", build,
                         "--gcov", args.gcov, "--b4-details", "--b5-details",
                         "--b6-details", "--b7-details")
            for line in cov.splitlines():
                if line.startswith(("L0-L2 ", "L3 ", "B4 touched", "B5 touched",
                                    "B6 touched", "B7 touched")):
                    print(line, flush=True)
        print(f"PASS B8 Host full ({count} L1/L2 + M3 + f64)"
              + (" with full B4-B7 gcov gates" if args.coverage else ""), flush=True)


def run_analyzer(kconf_mod, args):
    with tempfile.TemporaryDirectory(prefix="dpck-b8-analyzer-") as tmp:
        base = Path(tmp)
        cfg_file, count = write_full_config(
            kconf_mod, base, "PLATFORM_HOST",
            ("M3", "ENABLE_F64"),
        )
        build = base / "build"
        invoke("cmake", "-S", ROOT, "-B", build, "-G", args.generator,
               f"-DDPC_CONFIG_FILE={cfg_file}",
               "-DCMAKE_BUILD_TYPE=Release",
               "-DCMAKE_C_FLAGS=-fanalyzer -Werror=analyzer-null-dereference "
               "-Werror=analyzer-use-of-uninitialized-value "
               "-Werror=analyzer-out-of-bounds")
        invoke("cmake", "--build", build, "--parallel", "4")
        print(f"PASS B8 GCC -fanalyzer: {count} L1/L2 + M3 + f64 clean", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--target",
        choices=("zynq", "cortex-m", "f2837xs", "msvc", "install", "host-full", "analyzer"),
        required=True,
    )
    parser.add_argument("--generator", default="MinGW Makefiles")
    parser.add_argument("--msvc-generator", default="Visual Studio 16 2019")
    parser.add_argument("--arm-gcc", default="")
    parser.add_argument("--qemu", default="")
    parser.add_argument("--cgt", default="")
    parser.add_argument("--ware", default="")
    parser.add_argument("--coverage", action="store_true")
    parser.add_argument("--gcov", default="gcov")
    args = parser.parse_args()
    kconf_mod = load_kconfig()
    if args.target == "zynq":
        run_zynq(kconf_mod, args)
    elif args.target == "cortex-m":
        run_cortex_m(kconf_mod, args)
    elif args.target == "f2837xs":
        run_f2837xs(kconf_mod, args)
    elif args.target == "msvc":
        run_msvc(kconf_mod, args)
    elif args.target == "host-full":
        run_host_full(kconf_mod, args)
    elif args.target == "analyzer":
        run_analyzer(kconf_mod, args)
    else:
        run_install(kconf_mod, args)


if __name__ == "__main__":
    main()
