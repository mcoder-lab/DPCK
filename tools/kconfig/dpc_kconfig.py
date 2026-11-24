# SPDX-License-Identifier: Apache-2.0
"""DPCK configuration, source manifests and canonical defconfig generation."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import sys

import kconfiglib as kcl

ROOT = Path(__file__).resolve().parents[2]
PORT_SOURCES = {
    "ARCH_HOST": "port/host/dpc_barrier.c",
    "ARCH_ARMV7A": "port/armv7a/dpc_barrier.c",
    "ARCH_ARMV7M": "port/cortex_m/dpc_barrier.c",
    "ARCH_C28X": "port/c28x/dpc_barrier.c",
}
HEADER_ONLY = {"MOD_CONST", "MOD_ANGLE", "MOD_TRANSFORM"}
NON_NUMERIC_MODS = {
    "MOD_FAULT",
    "MOD_FSM",
    "MOD_SEQ",
    "MOD_RATEDIV",
    "MOD_PARAM_SHADOW",
    "MOD_APP_COMMON",
    "MOD_QMATH",
    "MOD_PI_Q31",
    "MOD_SVPWM_Q15",
}


def new_config():
    os.environ["CONFIG_"] = "DPC_CFG_"
    os.environ["srctree"] = str(ROOT)
    return kcl.Kconfig(str(ROOT / "Kconfig"), suppress_traceback=True, encoding="utf-8")


def verify(kconf):
    if kconf.warnings:
        raise ValueError("\n".join(kconf.warnings))

    # 显式请求被依赖关系拒绝时直接报错，避免生成与请求不一致的固件。
    for symbol in kconf.unique_defined_syms:
        requested = symbol.user_value
        if requested is None:
            continue
        if symbol.orig_type == kcl.BOOL:
            # kconfiglib 会保存当前平台看不到的默认 n 项。
            if requested == 2 and symbol.tri_value != 2:
                raise ValueError(f"{symbol.name} was enabled but its dependencies are unsatisfied")
        elif symbol.visibility and str(requested) != symbol.str_value:
            raise ValueError(f"{symbol.name} is outside its configured range")


def write_text(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file() and path.read_bytes() == content.encode("utf-8"):
        return
    path.write_text(content, encoding="utf-8", newline="\n")


def config_values(kconf):
    values = {}
    for symbol in kconf.unique_defined_syms:
        if symbol.orig_type == kcl.BOOL:
            values[symbol.name] = int(symbol.tri_value == 2)
        elif symbol.orig_type == kcl.INT:
            values[symbol.name] = int(symbol.str_value)
        elif symbol.orig_type == kcl.STRING:
            values[symbol.name] = symbol.str_value
        else:
            raise ValueError(f"unsupported symbol type for {symbol.name}")
    return values


def sources(values):
    cpu = ["src/L0/core/dpc_version.c"]
    cpu.extend(source for symbol, source in PORT_SOURCES.items() if values[symbol])
    if values["BACKEND_TRIG_TMU"]:
        cpu.append("port/c28x/dpc_math_f32.c")
    elif values["BACKEND_TRIG_POLY"]:
        cpu.append("port/generic/dpc_math_poly_f32.c")
    else:
        cpu.append("port/generic/dpc_math_f32.c")
    cla = []
    for symbol, selected in values.items():
        if selected and symbol.startswith(("MOD_", "APP_")):
            module = symbol[4:].lower()
            stem = f"dpc_{module}" if symbol in NON_NUMERIC_MODS else f"dpc_{module}_f32"
            source = module_source(stem, ".c")
            if symbol not in HEADER_ONLY:
                cpu.append(source)
        elif selected and symbol.startswith("CLA_MOD_"):
            module = symbol.removeprefix("CLA_MOD_").lower()
            cla.append(module_source(f"dpc_cla_{module}_f32", ".cla"))
    if values["ENABLE_F64"]:
        cpu.append("port/generic/dpc_math_f64.c")
        cpu.extend(source.replace("_f32.c", "_f64.c")
                   for source in tuple(cpu)
                   if source.startswith(("src/L1/", "src/L2/")) and source.endswith("_f32.c"))
    for source in cpu + cla:
        if not (ROOT / source).is_file():
            raise ValueError(f"configuration selected missing source: {source}")
    return cpu, cla


def module_source(stem, suffix):
    public = ROOT / "include"
    headers = sorted(public.rglob(stem + ".h"))
    if len(headers) != 1:
        raise ValueError(f"{stem} must map to exactly one f32 header")
    relative = headers[0].relative_to(public).with_suffix(suffix)
    return (Path("src") / relative).as_posix()


def l0_l2_modules(kconf):
    """Discover L1/L2 module symbols from their Kconfig definitions, not name alone."""
    return sorted(
        symbol.name
        for symbol in kconf.unique_defined_syms
        if symbol.name.startswith("MOD_")
        and any(node.filename.replace("\\", "/").startswith(("src/L1/", "src/L2/"))
                for node in symbol.nodes)
    )


def generate(kconf, output):
    verify(kconf)
    values = config_values(kconf)
    digest = hashlib.sha256(json.dumps(values, sort_keys=True).encode("ascii")).hexdigest()
    cpu, cla = sources(values)
    generated = output / "generated"
    header = [
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/* 由 tools/kconfig/dpc_kconfig.py 生成。 */",
        "#ifndef DPC_AUTOCONF_H", "#define DPC_AUTOCONF_H",
        f'#define DPC_CONFIG_SHA256 "{digest}"',
    ]
    for symbol, value in sorted(values.items()):
        header.append(f"#define DPC_CFG_{symbol} {json.dumps(value)}")
    header.append("#endif")
    write_text(generated / "L0/core/dpc_autoconf.h", "\n".join(header) + "\n")
    cmake = ["# Generated by dpc_kconfig.py"]
    cmake.extend(f"set(DPC_CFG_{name} {json.dumps(val)})" for name, val in values.items())
    for name, entries in [("DPC_CPU_SOURCES", cpu), ("DPC_CLA_SOURCES", cla)]:
        cmake.extend([f"set({name}", *(f'    "{entry}"' for entry in entries), ")"])
    write_text(generated / "dpc_sources.cmake", "\n".join(cmake) + "\n")
    write_text(generated / "dpc_sources.txt", "".join(f"{entry}\n" for entry in cpu))
    write_text(generated / "dpc_sources_cla.txt", "".join(f"{entry}\n" for entry in cla))
    modules = l0_l2_modules(kconf)
    write_text(generated / "dpc_l0_l2_modules.cmake",
               "set(DPC_L0_L2_MODULES\n" +
               "".join(f"    {name}\n" for name in modules) + ")\n")



def stable_defconfig_order(contents):
    """Keep preset files reviewable when menu placement changes.

    Minimal Kconfig files contain assignments and optional '# ... is not set'
    lines. Sort only by stable functional groups; keep source order within a
    group, so adding/rearranging UI menus cannot churn all existing presets.
    """
    import re

    def group(line):
        match = re.match(r"(?:# )?DPC_CFG_([A-Z0-9_]+)(?:=| is not set)", line)
        if match is None:
            return (99, 0)
        symbol = match.group(1)
        if symbol.startswith("PLATFORM_"):
            return (0, 0)
        if symbol.startswith("CORE_"):
            return (1, 0)
        if symbol.startswith("CORTEX_M_"):
            return (1, 1)
        if symbol.startswith("BACKEND_"):
            return (2, 0)
        if symbol == "ENABLE_CLA":
            return (3, 0)
        if symbol.startswith("SECT_RAMFUNC"):
            return (4, 0)
        if symbol.startswith("SECT_FASTDATA"):
            return (4, 1)
        if symbol == "ENABLE_F64":
            return (5, 0)
        if symbol.startswith("DEBUG_"):
            return (6, 0)
        if symbol.startswith("MOD_"):
            return (7, 0)
        if symbol.startswith("APP_"):
            return (8, 0)
        if symbol.startswith("CLA_MOD_"):
            return (9, 0)
        if symbol.startswith("HOST_"):
            return (10, 0)
        if symbol == "M1" or symbol.startswith("M2"):
            return (11, 0)
        return (12, 0)

    lines = contents.splitlines()
    return "\n".join(sorted(lines, key=group)) + ("\n" if lines else "")


def save_min_config(kconf, path):
    """Export a compact, stable config without rewriting an identical seed."""
    import tempfile

    with tempfile.TemporaryDirectory() as temporary:
        draft = Path(temporary) / "defconfig"
        kconf.write_min_config(str(draft))
        content = stable_defconfig_order(draft.read_text(encoding="utf-8"))
    write_text(path, content)


def automatic(kconf, mode, seed):
    kconf.syms["PLATFORM_HOST"].set_value(2)
    rng = random.Random(seed)
    for symbol in kconf.unique_defined_syms:
        if symbol.orig_type == kcl.BOOL and symbol.choice is None:
            if symbol.name.startswith(("MOD_", "APP_", "HOST_")):
                value = mode == "allyesconfig" or (mode == "randomconfig" and rng.randrange(2))
                # 先尊重可见性，再启用主机子功能，保证自动配置合法。
                if symbol.visibility and value:
                    symbol.set_value(2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["defconfig", "generate", "savedefconfig", "menuconfig",
                                            "guiconfig", "allyesconfig", "allnoconfig", "randomconfig"])
    parser.add_argument("file", nargs="?", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=ROOT / "build" / "config")
    parser.add_argument("--seed", type=int, default=0)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    dotconfig = output / ".config"
    kconf = new_config()
    config_file = args.file or dotconfig

    if args.command in ("allyesconfig", "allnoconfig", "randomconfig"):
        automatic(kconf, args.command, args.seed)
    elif args.command != "savedefconfig":
        kconf.load_config(str(config_file))
    else:
        kconf.load_config(str(dotconfig))

    if args.command in ("menuconfig", "guiconfig"):
        os.environ["KCONFIG_CONFIG"] = str(dotconfig)
        if args.command == "menuconfig":
            import menuconfig
            menuconfig.menuconfig(kconf)
        else:
            import guiconfig
            guiconfig.menuconfig(kconf)
        kconf = new_config()
        kconf.load_config(str(dotconfig))
        print(f"DPCK {args.command}: configuration saved to {dotconfig}")
        print("To export without editing tracked presets, run the exportdefconfig CMake target.")

    if args.command == "savedefconfig":
        if args.file is None:
            parser.error("savedefconfig requires an output file")
        verify(kconf)
        save_min_config(kconf, args.file)
    else:
        generate(kconf, output)
        kconf.write_config(str(dotconfig), save_old=False)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(f"DPCK config: {error}")
