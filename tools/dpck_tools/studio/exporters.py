# SPDX-License-Identifier: Apache-2.0
"""Turnkey project exporters and local toolchain auto-detection for DPCK Studio."""

from __future__ import annotations

from dataclasses import dataclass
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from typing import Callable
import xml.etree.ElementTree as ET

from dpck_tools.studio.catalog import (
    ExampleEntry,
    NO_STARTER_ID,
    compute_dependency_overrides,
    get_example,
    missing_symbols,
)
from dpck_tools.studio.session import ConfigSummary, ROOT, StudioSession
from dpck_tools.studio.updater import write_project_metadata
from dpck_tools.studio.templates import (
    ECLIPSE_UTF8_PROJECT_PREFS,
    ECLIPSE_UTF8_WORKSPACE_PREFS,
    render_ccs_cla_shared_h,
    render_ccs_cla_tasks_cla,
    render_ccs_projectspec,
    render_host_cmakelists,
    render_open_guide_zh,
    render_open_vitis_bat,
    render_stm32_build_bat,
    render_stm32_cmakelists,
    render_stm32_keil_iar_guide,
    render_stm32_sources_cmake,
    render_stm32_toolchain_cmake,
    render_vitis_portable_bat,
    render_vitis_tcl,
    sanitize_project_name,
)

LogFn = Callable[[str], None]

CCS_CMD_TEMPLATE = ROOT / "examples" / "ccs_f28377s" / "cmd" / "dpck_f28377s_ram.cmd"
CCS_CCXML_TEMPLATE = ROOT / "examples" / "ccs_f28377s" / "targetConfigs" / "TMS320F28377S.ccxml"


@dataclass(frozen=True)
class ExportRequest:
    """User export parameters collected from the Studio UI or CLI."""

    export_kind: str  # "ccs" | "vitis_ws" | "vitis_portable" | "stm32_cmake" | "host_cmake" | "generic"
    project_name: str
    output_dir: Path
    include_starter: bool = True
    example_id: str = "minimal"
    auto_enable_deps: bool = False
    overwrite: bool = False
    verify_build: bool = False
    # Zynq Vitis options
    xsa_path: Path | None = None
    xsct_path: Path | None = None
    vitis_auto_build: bool = True
    # TI CCS options
    ti_cgt_root: Path | None = None
    # ARM Cortex-M / STM32 options
    arm_gcc_path: Path | None = None


@dataclass
class ExportResult:
    """Result metadata returned after a successful export."""

    export_kind: str
    project_name: str
    output_dir: Path
    guide_path: Path
    guide_text: str
    cpu_source_count: int
    cla_source_count: int
    header_count: int
    verified: bool = False
    verify_detail: str = ""
    vitis_exe: Path | None = None


def _safe_glob(base: Path, pattern: str) -> list[Path]:
    try:
        if not base.is_dir():
            return []
        return sorted(base.glob(pattern), reverse=True)
    except OSError:
        return []


def detect_xsct() -> Path | None:
    """Auto-detect Xilinx Vitis xsct executable on the local machine."""
    env_vitis = os.environ.get("XILINX_VITIS")
    exe = "xsct.bat" if sys.platform == "win32" else "xsct"
    if env_vitis:
        cand = Path(env_vitis) / "bin" / exe
        try:
            if cand.is_file():
                return cand
        except OSError:
            pass

    found = shutil.which("xsct.bat" if sys.platform == "win32" else "xsct") or shutil.which("xsct")
    if found:
        return Path(found)

    if sys.platform == "win32":
        for drive in ("D:", "C:", "E:"):
            for cand in _safe_glob(Path(f"{drive}\\Xilinx\\Vitis"), f"*\\bin\\{exe}"):
                try:
                    if cand.is_file():
                        return cand
                except OSError:
                    continue
    else:
        for base in (Path("/opt/Xilinx/Vitis"), Path("/tools/Xilinx/Vitis")):
            for cand in _safe_glob(base, f"*/bin/{exe}"):
                try:
                    if cand.is_file():
                        return cand
                except OSError:
                    continue
    return None


def detect_ti_cgt() -> Path | None:
    """Auto-detect TI C2000 CGT root directory containing bin/cl2000."""
    exe = "cl2000.exe" if sys.platform == "win32" else "cl2000"
    env_root = os.environ.get("TI_CGT_ROOT")
    if env_root:
        cand = Path(env_root)
        try:
            if (cand / "bin" / exe).is_file():
                return cand
        except OSError:
            pass

    found = shutil.which(exe) or shutil.which("cl2000")
    if found:
        return Path(found).resolve().parents[1]

    if sys.platform == "win32":
        patterns = [
            ("C:\\ti", "ti-cgt-c2000_*"),
            ("D:\\ti", "ti-cgt-c2000_*"),
            ("E:\\ti", "ti-cgt-c2000_*"),
            ("C:\\ti", "ccs*\\ccs\\tools\\compiler\\ti-cgt-c2000_*"),
            ("D:\\ti", "ccs*\\ccs\\tools\\compiler\\ti-cgt-c2000_*"),
            ("E:\\ti", "ccs*\\ccs\\tools\\compiler\\ti-cgt-c2000_*"),
        ]
        for root_str, pat in patterns:
            for cand in _safe_glob(Path(root_str), pat):
                try:
                    if (cand / "bin" / exe).is_file():
                        return cand
                except OSError:
                    continue
    return None


def detect_arm_gcc() -> Path | None:
    """Auto-detect arm-none-eabi-gcc (PATH, STM32CubeIDE plugins, Arm GNU Toolchain)."""
    exe = "arm-none-eabi-gcc.exe" if sys.platform == "win32" else "arm-none-eabi-gcc"
    env_gcc = os.environ.get("DPC_ARM_GCC")
    if env_gcc:
        cand = Path(env_gcc)
        try:
            if cand.is_file():
                return cand
        except OSError:
            pass

    found = shutil.which(exe) or shutil.which("arm-none-eabi-gcc")
    if found:
        return Path(found)

    if sys.platform == "win32":
        win_patterns = [
            ("C:\\ST", f"STM32CubeIDE*\\STM32CubeIDE\\plugins\\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*\\tools\\bin\\{exe}"),
            ("D:\\ST", f"STM32CubeIDE*\\STM32CubeIDE\\plugins\\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*\\tools\\bin\\{exe}"),
            ("C:\\Program Files (x86)\\Arm GNU Toolchain arm-none-eabi", f"*\\bin\\{exe}"),
            ("C:\\Program Files\\Arm GNU Toolchain arm-none-eabi", f"*\\bin\\{exe}"),
            ("C:\\Program Files (x86)\\GNU Arm Embedded Toolchain", f"*\\bin\\{exe}"),
            ("D:\\embed", f"*arm-none-eabi*\\bin\\{exe}"),
        ]
        for root_str, pat in win_patterns:
            for cand in _safe_glob(Path(root_str), pat):
                try:
                    if cand.is_file():
                        return cand
                except OSError:
                    continue
    else:
        for base in (Path("/opt/arm-gnu-toolchain"), Path("/opt/st")):
            for cand in _safe_glob(base, f"**/bin/{exe}"):
                try:
                    if cand.is_file():
                        return cand
                except OSError:
                    continue
    return None


def detect_cmake() -> Path | None:
    found = shutil.which("cmake")
    return Path(found) if found else None


def detect_environment_report() -> list[tuple[str, str, bool]]:
    """Return human-readable local toolchain detection status rows."""
    cgt = detect_ti_cgt()
    xsct = detect_xsct()
    arm_gcc = detect_arm_gcc()
    cmake = detect_cmake()
    return [
        ("TI C2000 CGT (cl2000)", str(cgt) if cgt else "未检测到（不影响导出 .projectspec）", cgt is not None),
        ("Xilinx Vitis (xsct)", str(xsct) if xsct else "未检测到（可导出便携源码包）", xsct is not None),
        ("ARM GNU GCC (arm-none-eabi-gcc)", str(arm_gcc) if arm_gcc else "未检测到（不影响导出 STM32 工程包）", arm_gcc is not None),
        ("CMake", str(cmake) if cmake else "未检测到", cmake is not None),
    ]


def _write_utf8(path: Path, text: str, *, newline: str = "\n") -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline=newline)


def _copy_file(src: Path, dst: Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def _prepare_output_dir(dest: Path, overwrite: bool) -> None:
    """Validate destination path without deleting existing contents until staged export succeeds."""
    resolved = dest.resolve()
    root_res = ROOT.resolve()
    home_res = Path.home().resolve()
    if (
        resolved == resolved.parent
        or resolved == home_res
        or resolved == root_res
        or resolved in root_res.parents
    ):
        raise ValueError(f"拒绝覆盖受保护的系统或仓库目录：{resolved}")
    if resolved.exists():
        if not resolved.is_dir():
            raise FileExistsError(f"目标路径已存在且不是目录：{resolved}")
        if not overwrite:
            raise FileExistsError(
                f"目标目录已存在：{dest}\n请更换工程名/输出目录，或勾选「目录已存在时自动覆盖」。"
            )
    dest.parent.mkdir(parents=True, exist_ok=True)


def _is_link_or_junction(path: Path) -> bool:
    if path.is_symlink():
        return True
    is_junc = getattr(os.path, "isjunction", None)
    return bool(is_junc is not None and is_junc(path))


def _commit_staged_dir(
    stage: Path,
    dest: Path,
    overwrite: bool,
    *,
    allowed_root: Path | None = None,
) -> None:
    """Atomically swap a fully generated staging directory into dest, restoring backup on failure."""
    if _is_link_or_junction(dest):
        raise ValueError(f"安全拦截：拒绝覆盖符号链接或目录联接：{dest}")
    if allowed_root is not None:
        root_res = allowed_root.resolve()
        dest_res = dest.resolve()
        if dest_res == root_res or not dest_res.is_relative_to(root_res):
            raise ValueError(f"安全拦截：目标路径越界：{dest} 不在 {root_res} 内")
    backup: Path | None = None
    if dest.exists():
        if not overwrite:
            raise FileExistsError(f"目标目录已存在：{dest}")
        backup = dest.parent / f".dpck-bak-{dest.name}-{os.getpid()}"
        if backup.exists():
            shutil.rmtree(backup)
        dest.rename(backup)
    try:
        stage.rename(dest)
    except Exception:
        if backup is not None and backup.exists() and not dest.exists():
            backup.rename(dest)
        raise
    else:
        if backup is not None and backup.exists():
            shutil.rmtree(backup)


def _copy_dpck_subset(
    session: StudioSession,
    summary: ConfigSummary,
    dpck_dir: Path,
) -> list[str]:
    """Copy cropped DPCK headers, dpc_autoconf.h, sources, manifests, and legal files."""
    ignored = ["*.md"]
    if not summary.enable_f64:
        ignored.append("*_f64.h")

    shutil.copytree(
        ROOT / "include",
        dpck_dir / "include",
        ignore=shutil.ignore_patterns(*ignored),
    )

    generated = session.work_dir / "generated"
    autoconf_rel = Path("L0/core/dpc_autoconf.h")
    _copy_file(generated / autoconf_rel, dpck_dir / "include" / autoconf_rel)
    _copy_file(session.dotconfig, dpck_dir / ".config")

    for rel in summary.cpu_sources + summary.cla_sources:
        src_path = (ROOT / rel).resolve()
        if not src_path.is_file():
            raise FileNotFoundError(f"缺少算法源文件：{rel}")
        _copy_file(src_path, dpck_dir / rel)

    for manifest in ("dpc_sources.txt", "dpc_sources_cla.txt"):
        _copy_file(generated / manifest, dpck_dir / manifest)

    for legal in ("LICENSE", "NOTICE"):
        if (ROOT / legal).is_file():
            _copy_file(ROOT / legal, dpck_dir / legal)

    headers: list[str] = []
    inc_root = dpck_dir / "include"
    for hdr in sorted(inc_root.rglob("*.h")):
        rel_posix = hdr.relative_to(inc_root).as_posix()
        if rel_posix == "L0/core/dpc_autoconf.h":
            continue
        headers.append(rel_posix)
    return headers


def _run_streaming(
    cmd: list[str],
    *,
    cwd: Path,
    log: LogFn,
) -> int:
    """Run a subprocess while streaming merged output lines to log callback."""
    creationflags = 0
    if sys.platform == "win32":
        creationflags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    with subprocess.Popen(
        cmd,
        cwd=str(cwd),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
        creationflags=creationflags,
    ) as proc:
        assert proc.stdout is not None
        for line in proc.stdout:
            log(line.rstrip())
        return proc.wait()


def _can_run_exe(exe_name: str) -> bool:
    found = shutil.which(exe_name)
    if not found:
        return False
    try:
        proc = subprocess.run(
            [found, "--version"],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            timeout=5,
        )
        return proc.returncode == 0
    except OSError:
        return False


def _verify_ccs_build(
    cgt_root: Path,
    spec_path: Path,
    *,
    enable_cla: bool,
    include_starter: bool,
    log: LogFn,
) -> str:
    """Simulate CCS import into an isolated folder and compile (+ link if starter) with cl2000."""
    exe = "cl2000.exe" if sys.platform == "win32" else "cl2000"
    cl2000 = cgt_root / "bin" / exe
    if not cl2000.is_file():
        raise FileNotFoundError(f"在 {cgt_root} 下未找到 TI 编译器：{cl2000}")

    log(f"开始使用 TI C2000 编译器验证：{cl2000}")
    spec_dir = spec_path.resolve().parent
    tree = ET.parse(spec_path)
    root_el = tree.getroot()

    with tempfile.TemporaryDirectory(prefix="dpck-ccs-verify-") as tmp:
        tmp_path = Path(tmp)
        proj_dir = tmp_path / "imported"
        obj_dir = tmp_path / "obj"
        obj_dir.mkdir(parents=True, exist_ok=True)

        copied: list[Path] = []
        for elem in root_el.findall(".//file"):
            src = (spec_dir / elem.attrib["path"]).resolve()
            if not src.is_file():
                raise FileNotFoundError(f".projectspec 引用文件缺失：{elem.attrib['path']}")
            tdir = elem.attrib.get("targetDirectory", "")
            dst = proj_dir / tdir / src.name
            _copy_file(src, dst)
            copied.append(dst)

        includes = [cgt_root / "include", proj_dir / "dpck/include"]
        if include_starter:
            includes.insert(1, proj_dir / "src")

        common = [
            str(cl2000),
            "-v28",
            "-ml",
            "-mt",
            "--abi=eabi",
            "--c99",
            "--fp_mode=strict",
            "--float_support=fpu32",
            "--tmu_support=tmu0",
            "--vcu_support=vcu2",
            "--gen_func_subsections=on",
            "--opt_level=3",
            "--opt_for_speed=4",
            "--define=CPU1",
            "--emit_warnings_as_errors",
            "--display_error_number",
            "--compile_only",
            *(f"--include_path={inc}" for inc in includes),
        ]
        if enable_cla:
            common.insert(7, "--cla_support=cla1")

        compilable = sorted(p for p in copied if p.suffix in (".c", ".cla"))
        objs: list[Path] = []
        for idx, src in enumerate(compilable):
            obj = obj_dir / f"{idx:03d}_{src.stem}.obj"
            rc = _run_streaming([*common, f"--output_file={obj}", str(src)], cwd=obj_dir, log=log)
            if rc != 0:
                raise RuntimeError(f"TI cl2000 编译失败：{src.name}（退出码 {rc}）")
            objs.append(obj)

        if include_starter:
            cmd_files = [p for p in copied if p.suffix == ".cmd"]
            out_file = tmp_path / f"{spec_path.stem}.out"
            map_file = tmp_path / f"{spec_path.stem}.map"
            link_cmd = [
                str(cl2000),
                "--abi=eabi",
                "--float_support=fpu32",
                "--run_linker",
                "--rom_model",
                "--entry_point=_c_int00",
                "--stack_size=0x300",
                "--warn_sections",
                "--emit_warnings_as_errors",
                f"--output_file={out_file}",
                f"--map_file={map_file}",
                f"--search_path={cgt_root / 'lib'}",
                *(str(o) for o in objs),
                "--library=rts2800_fpu32_eabi.lib",
                str(cmd_files[0]),
            ]
            rc = _run_streaming(link_cmd, cwd=tmp_path, log=log)
            if rc != 0:
                raise RuntimeError(f"TI cl2000 链接失败（退出码 {rc}）")
            detail = f"cl2000 隔离导入编译并链接通过（{len(compilable)} 个源文件，产物 {out_file.stat().st_size:,} 字节，0 警告）"
        else:
            detail = f"cl2000 隔离编译验证通过（{len(compilable)} 个源文件，0 警告）"
        log(detail)
        return detail


def _verify_stm32_cmake_build(
    project_dir: Path,
    project_name: str,
    arm_gcc: Path,
    *,
    include_starter: bool,
    log: LogFn,
) -> str:
    """Cross-compile exported ARM Cortex-M CMake project with arm-none-eabi-gcc."""
    cmake = detect_cmake()
    if cmake is None:
        raise FileNotFoundError("未在本机 PATH 中找到 cmake，无法执行 Cortex-M 交叉试编译验证")
    if not arm_gcc.is_file():
        raise FileNotFoundError(f"指定的 arm-none-eabi-gcc 不存在：{arm_gcc}")

    with tempfile.TemporaryDirectory(prefix="dpck-stm32-verify-") as tmp:
        bdir = Path(tmp) / "build"
        cfg_cmd = [
            str(cmake),
            "-S",
            str(project_dir),
            "-B",
            str(bdir),
            "-DCMAKE_BUILD_TYPE=Release",
            f"-DCMAKE_TOOLCHAIN_FILE={project_dir / 'cmake' / 'arm-cortex-m.cmake'}",
            f"-DDPC_ARM_GCC={arm_gcc.resolve()}",
        ]
        if _can_run_exe("ninja"):
            cfg_cmd.extend(["-G", "Ninja"])
        elif sys.platform == "win32" and _can_run_exe("mingw32-make"):
            cfg_cmd.extend(["-G", "MinGW Makefiles"])

        log("Cortex-M CMake 配置验证：" + " ".join(cfg_cmd))
        rc = _run_streaming(cfg_cmd, cwd=project_dir, log=log)
        if rc != 0:
            raise RuntimeError(f"Cortex-M CMake 配置失败（退出码 {rc}）")

        bld_cmd = [str(cmake), "--build", str(bdir)]
        log("Cortex-M 交叉编译验证：" + " ".join(bld_cmd))
        rc = _run_streaming(bld_cmd, cwd=project_dir, log=log)
        if rc != 0:
            raise RuntimeError(f"Cortex-M 交叉编译失败（退出码 {rc}）")

        lib_path = bdir / "libdpck.a"
        if not lib_path.is_file():
            candidates = list(bdir.rglob("libdpck.a"))
            if not candidates:
                raise RuntimeError("交叉编译完成但未找到 libdpck.a 产物")
            lib_path = candidates[0]

        size_note = f"libdpck.a ({lib_path.stat().st_size:,} 字节)"
        arm_size = arm_gcc.with_name(arm_gcc.name.replace("gcc", "size"))
        if arm_size.is_file():
            try:
                proc = subprocess.run(
                    [str(arm_size), "-t", str(lib_path)],
                    capture_output=True,
                    text=True,
                    timeout=15,
                    check=False,
                )
                if proc.returncode == 0:
                    totals = [ln.strip() for ln in proc.stdout.splitlines() if "(TOTALS)" in ln]
                    if totals:
                        parts = totals[-1].split()
                        if len(parts) >= 3:
                            size_note = f"text={parts[0]}B, data={parts[1]}B, bss={parts[2]}B"
            except OSError:
                pass
        app_note = f" + {project_name}_app" if include_starter else ""
        return f"arm-none-eabi-gcc 交叉编译验证通过（libdpck.a{app_note}，{size_note}）"


def _verify_host_cmake_build(project_dir: Path, project_name: str, *, include_starter: bool, log: LogFn) -> str:
    """Configure and build an exported Host CMake project inside a temporary directory."""
    cmake = detect_cmake()
    if cmake is None:
        raise FileNotFoundError("未在本机 PATH 中找到 cmake，无法执行试编译验证")

    with tempfile.TemporaryDirectory(prefix="dpck-host-verify-") as tmp:
        bdir = Path(tmp) / "build"
        cfg_cmd = [str(cmake), "-S", str(project_dir), "-B", str(bdir)]
        if sys.platform == "win32" and _can_run_exe("gcc") and _can_run_exe("mingw32-make"):
            cfg_cmd.extend(["-G", "MinGW Makefiles"])
        log("CMake 配置验证：" + " ".join(cfg_cmd))
        rc = _run_streaming(cfg_cmd, cwd=project_dir, log=log)
        if rc != 0:
            raise RuntimeError(f"CMake 配置失败（退出码 {rc}）")

        bld_cmd = [str(cmake), "--build", str(bdir)]
        log("CMake 编译验证：" + " ".join(bld_cmd))
        rc = _run_streaming(bld_cmd, cwd=project_dir, log=log)
        if rc != 0:
            raise RuntimeError(f"CMake 编译失败（退出码 {rc}）")

        if include_starter:
            exe_name = f"{project_name}.exe" if sys.platform == "win32" else project_name
            candidates = list(bdir.rglob(exe_name))
            if candidates:
                rc = _run_streaming([str(candidates[0])], cwd=bdir, log=log)
                if rc != 0:
                    raise RuntimeError(f"编译后的示例程序运行失败（退出码 {rc}）")
                return "CMake 编译并试运行验证通过（0 错误）"
        return "CMake 静态库编译验证通过（0 错误）"


def _resolve_export_example(
    session: StudioSession,
    summary: ConfigSummary,
    request: ExportRequest,
    log: LogFn,
) -> tuple[ConfigSummary, ExampleEntry | None]:
    """Validate selected framework example against platform & Kconfig dependencies."""
    if request.export_kind == "generic" or not request.include_starter or request.example_id == NO_STARTER_ID:
        return summary, None

    try:
        example = get_example(request.example_id)
    except KeyError as exc:
        raise ValueError(str(exc)) from exc

    if not example.supports_platform(summary.platform):
        raise ValueError(
            f"所选示例「{example.name}」仅支持平台 {', '.join(example.platforms)}，"
            f"当前目标平台为「{summary.platform_label}」。"
        )

    missing = missing_symbols(example, summary)
    if missing:
        if request.auto_enable_deps:
            log(f"自动补齐示例「{example.id}」所需 Kconfig 模块：{', '.join(missing)}")
            summary = session.apply_symbol_overrides(compute_dependency_overrides(example, summary.platform))
        else:
            raise ValueError(
                f"当前 Kconfig 配置缺少示例「{example.name}」所需的模块：{', '.join(missing)}。\n"
                "请在界面点击「一键补齐依赖」，或在 CLI 导出时追加 --auto-deps。"
            )
    return summary, example


_LAUNCHER_DIRS = {
    "host": ROOT / "examples" / "launchers" / "host",
    "cortex_m": ROOT / "examples" / "launchers" / "stm32",
    "f2837xs": ROOT / "examples" / "launchers" / "f28377s",
    "zynq7000": ROOT / "examples" / "launchers" / "zynq7000",
}


def _stage_example_sources(
    example: ExampleEntry,
    platform: str,
    src_dir: Path,
    stage_root: Path,
    *,
    rel_prefix: str = "src",
) -> list[str]:
    """Copy real C99 example/board/launcher source files from examples/ into src_dir.

    Returns sorted relative POSIX paths (e.g. ["src/bsp_board.c", "src/dpc_board_bsp.h", "src/main.c"]).
    Zero C source code is embedded in Python strings.
    """
    src_dir.mkdir(parents=True, exist_ok=True)
    copied: list[str] = []

    def _copy_in(src: Path, dst_name: str | None = None) -> None:
        name = dst_name or src.name
        _copy_file(src, src_dir / name)
        rel = f"{rel_prefix}/{name}" if rel_prefix else name
        if rel not in copied:
            copied.append(rel)

    if example.board_source:
        bdir = (ROOT / example.board_source).resolve()
        _copy_in(ROOT / "examples" / "common" / "dpc_board_bsp.h")
        allowed_exts = (".c", ".h", ".cla") if platform == "f2837xs" else (".c", ".h")
        for f in sorted(bdir.iterdir()):
            if f.is_file() and f.suffix in allowed_exts:
                _copy_in(f)
        if platform == "f2837xs" and (bdir / "bsp").is_dir():
            for f in sorted((bdir / "bsp").iterdir()):
                if f.is_file() and f.suffix in (".c", ".h"):
                    _copy_file(f, src_dir / "bsp" / f.name)
                    rel_bsp = f"{rel_prefix}/bsp/{f.name}" if rel_prefix else f"bsp/{f.name}"
                    if rel_bsp not in copied:
                        copied.append(rel_bsp)
            if (bdir / "bsp" / "README.md").is_file():
                _copy_file(bdir / "bsp" / "README.md", stage_root / "BSP_README.md")
        if (bdir / "README.md").is_file():
            _copy_file(bdir / "README.md", stage_root / "EXAMPLE_README.md")
    elif platform == "host" and example.host_source:
        hdir = (ROOT / example.host_source).resolve()
        for f in sorted(hdir.iterdir()):
            if f.is_file() and f.suffix in (".c", ".h"):
                _copy_in(f)
        if example.needs_dbg_proto:
            _copy_in(ROOT / "examples" / "common" / "dpc_dbg_proto.h")
        if (hdir / "README.md").is_file():
            _copy_file(hdir / "README.md", stage_root / "EXAMPLE_README.md")
    elif example.app_source:
        adir = (ROOT / example.app_source).resolve()
        ldir = _LAUNCHER_DIRS.get(platform)
        if ldir is None or not ldir.is_dir():
            raise ValueError(f"未找到平台 {platform!r} 对应的启动壳目录")
        _copy_in(ROOT / "examples" / "common" / "dpc_app_iface.h")
        for f in sorted(adir.iterdir()):
            if f.is_file() and f.suffix in (".c", ".h"):
                _copy_in(f)
        for f in sorted(ldir.iterdir()):
            if f.is_file() and f.suffix in (".c", ".h"):
                _copy_in(f)
    else:
        raise ValueError(f"示例「{example.id}」未声明可用的 C 源码目录")

    return sorted(copied)


def export_project(
    session: StudioSession,
    request: ExportRequest,
    log: LogFn | None = None,
) -> ExportResult:
    """Execute the requested export based on the current verified session config."""
    emit: LogFn = log if log is not None else (lambda _msg: None)
    summary = session.reload_current()
    project_name = sanitize_project_name(request.project_name)
    dest = request.output_dir.resolve()
    kind = request.export_kind

    if kind == "ccs" and summary.platform != "f2837xs":
        raise ValueError(
            f"当前 Kconfig 配置的目标平台是「{summary.platform_label}」，"
            "不能直接导出 TI F28377S CCS 工程。\n请先在步骤 1 切换到 F28377S 或在 guiconfig 中切换目标平台。"
        )
    if kind in ("vitis_ws", "vitis_portable") and summary.platform != "zynq7000":
        raise ValueError(
            f"当前 Kconfig 配置的目标平台是「{summary.platform_label}」，"
            "不能直接导出 Zynq-7000 Vitis 工程。\n请先在步骤 1 切换到 Zynq-7000 或在 guiconfig 中切换目标平台。"
        )
    if kind == "stm32_cmake" and summary.platform != "cortex_m":
        raise ValueError(
            f"当前 Kconfig 配置的目标平台是「{summary.platform_label}」，"
            "不能直接导出 STM32 / ARM Cortex-M 工程。\n请先在步骤 1 切换到 STM32 / Cortex-M 平台。"
        )
    if kind == "host_cmake" and summary.platform != "host":
        raise ValueError(
            f"当前 Kconfig 配置的目标平台是「{summary.platform_label}」，"
            "不能直接导出 PC Host CMake 工程。\n请先在步骤 1 切换到 PC 主机平台。"
        )

    summary, example = _resolve_export_example(session, summary, request, emit)

    if kind == "ccs":
        return _export_ccs(session, summary, project_name, dest, request, example, emit)
    if kind == "vitis_ws":
        return _export_vitis_workspace(session, summary, project_name, dest, request, example, emit)
    if kind == "vitis_portable":
        return _export_vitis_portable(session, summary, project_name, dest, request, example, emit)
    if kind == "stm32_cmake":
        return _export_stm32_cmake(session, summary, project_name, dest, request, example, emit)
    if kind == "host_cmake":
        return _export_host_cmake(session, summary, project_name, dest, request, example, emit)
    if kind == "generic":
        return _export_generic(session, summary, project_name, dest, request, emit)
    raise ValueError(f"不支持的导出格式：{kind}")


def _export_ccs(
    session: StudioSession,
    summary: ConfigSummary,
    project_name: str,
    dest: Path,
    request: ExportRequest,
    example: ExampleEntry | None,
    log: LogFn,
) -> ExportResult:
    _prepare_output_dir(dest, request.overwrite)
    has_starter = example is not None
    log(f"正在导出 TI CCS 12.x 自包含工程「{project_name}」到：{dest}")

    with tempfile.TemporaryDirectory(prefix=".dpck-ccs-", dir=dest.parent) as tmp:
        stage = Path(tmp) / "proj"
        headers = _copy_dpck_subset(session, summary, stage / "dpck")
        _write_utf8(stage / ".settings" / "org.eclipse.core.resources.prefs", ECLIPSE_UTF8_PROJECT_PREFS)
        cmd_src = CCS_CMD_TEMPLATE
        if has_starter and example is not None and example.board_source:
            board_ram_cmd = ROOT / example.board_source / "cmd" / "dpck_f28377s_ram.cmd"
            board_flash_cmd = ROOT / example.board_source / "cmd" / "dpck_f28377s_flash.cmd"
            if board_ram_cmd.is_file():
                cmd_src = board_ram_cmd
            if board_flash_cmd.is_file():
                _copy_file(board_flash_cmd, stage / "cmd_flash_reference" / "dpck_f28377s_flash.cmd")
        _copy_file(cmd_src, stage / "cmd" / "dpck_f28377s_ram.cmd")
        _copy_file(CCS_CCXML_TEMPLATE, stage / "targetConfigs" / "TMS320F28377S.ccxml")

        starter_files: list[str] = []
        if has_starter:
            assert example is not None
            starter_files = _stage_example_sources(example, "f2837xs", stage / "src", stage)
            has_custom_cla = any(p.endswith(".cla") for p in starter_files)
            if summary.enable_cla and not has_custom_cla:
                _write_utf8(stage / "src" / "dpck_cla_shared.h", render_ccs_cla_shared_h(summary))
                _write_utf8(stage / "src" / "dpck_cla_tasks.cla", render_ccs_cla_tasks_cla(summary))

        spec_content = render_ccs_projectspec(
            project_name,
            summary.cpu_sources,
            summary.cla_sources,
            headers,
            include_starter=has_starter,
            enable_cla=summary.enable_cla,
            starter_files=starter_files,
        )
        spec_path = stage / f"{project_name}.projectspec"
        _write_utf8(spec_path, spec_content)

        extra = ""
        verified = False
        verify_detail = ""
        if request.verify_build:
            cgt = request.ti_cgt_root or detect_ti_cgt()
            if cgt is None:
                raise FileNotFoundError(
                    "已勾选「cl2000 试编译验证」，但未检测到 TI C2000 编译器目录，请手动选择 TI_CGT_ROOT 或取消勾选。"
                )
            verify_detail = _verify_ccs_build(
                cgt,
                spec_path,
                enable_cla=summary.enable_cla,
                include_starter=has_starter,
                log=log,
            )
            verified = True
            extra = verify_detail

        guide_text = render_open_guide_zh(
            "ccs",
            project_name,
            summary,
            dest,
            extra,
            example_label=example.display_label if example else "仅裁剪算法库（无示例主程序）",
        )
        _write_utf8(stage / "如何打开本工程.txt", guide_text)
        write_project_metadata(
            stage,
            export_kind="ccs",
            project_name=project_name,
            platform=summary.platform,
            example_id=example.id if example else NO_STARTER_ID,
            config_hash=summary.config_hash,
            dpck_subdir="dpck",
        )
        _commit_staged_dir(stage, dest, request.overwrite)

    log(f"导出成功：{dest}（{len(summary.cpu_sources)} 个 CPU 源文件，{len(summary.cla_sources)} 个 CLA 源文件，{len(headers) + 1} 个头文件）")
    return ExportResult(
        export_kind="ccs",
        project_name=project_name,
        output_dir=dest,
        guide_path=dest / "如何打开本工程.txt",
        guide_text=guide_text,
        cpu_source_count=len(summary.cpu_sources),
        cla_source_count=len(summary.cla_sources),
        header_count=len(headers) + 1,
        verified=verified,
        verify_detail=verify_detail,
    )


def _export_vitis_workspace(
    session: StudioSession,
    summary: ConfigSummary,
    project_name: str,
    dest: Path,
    request: ExportRequest,
    example: ExampleEntry | None,
    log: LogFn,
) -> ExportResult:
    if request.xsa_path is None or not request.xsa_path.is_file():
        raise FileNotFoundError(
            "生成完整 Vitis Workspace 必须选择一个有效的 .xsa 硬件导出文件。\n"
            "如果手头暂时没有 .xsa，可改选「Xilinx Vitis 便携源码包（无 XSA）」。"
        )
    xsct = request.xsct_path or detect_xsct()
    if xsct is None or not xsct.is_file():
        raise FileNotFoundError(
            "未检测到本机 Xilinx Vitis xsct 工具，请手动浏览选择 Vitis\\<版本>\\bin\\xsct.bat，\n"
            "或改选「Xilinx Vitis 便携源码包（无 XSA）」。"
        )

    has_starter = example is not None
    _prepare_output_dir(dest, request.overwrite)
    backup: Path | None = None
    if dest.exists():
        backup = dest.parent / f".dpck-bak-{dest.name}-{os.getpid()}"
        if backup.exists():
            shutil.rmtree(backup)
        dest.rename(backup)
    dest.mkdir(parents=True, exist_ok=True)
    log(f"正在调用 Vitis XSCT 生成工作空间「{project_name}」到：{dest}")

    try:
        with tempfile.TemporaryDirectory(prefix=".dpck-vitis-", dir=dest.parent) as tmp:
            tmp_path = Path(tmp)
            stage_src = tmp_path / "src"
            headers = _copy_dpck_subset(session, summary, stage_src / "dpck")
            if has_starter:
                assert example is not None
                _stage_example_sources(example, "zynq7000", stage_src, dest)

            auto_build = bool(request.vitis_auto_build and has_starter)
            tcl_path = tmp_path / "create_vitis_workspace.tcl"
            _write_utf8(
                tcl_path,
                render_vitis_tcl(project_name, summary.zynq_core, auto_build=auto_build),
            )

            cmd = [str(xsct), str(tcl_path), str(dest), str(request.xsa_path.resolve()), str(stage_src)]
            log("执行命令：" + " ".join(cmd))
            rc = _run_streaming(cmd, cwd=dest, log=log)
            if rc != 0:
                raise RuntimeError(f"Vitis XSCT 执行失败（退出码 {rc}），请展开详细日志排查。")

        elf_path = dest / project_name / "Debug" / f"{project_name}.elf"
        verified = auto_build and elf_path.is_file()
        verify_detail = (
            f"Vitis 自动编译成功，已产出 ELF：{elf_path}（{elf_path.stat().st_size:,} 字节）"
            if verified
            else "Vitis Workspace 已创建（未执行自动编译）"
        )
        vitis_name = "vitis.bat" if sys.platform == "win32" else "vitis"
        vitis_cand = xsct.resolve().parent / vitis_name
        vitis_exe = vitis_cand if vitis_cand.is_file() else None
        _write_utf8(
            dest / ".metadata" / ".plugins" / "org.eclipse.core.runtime" / ".settings" / "org.eclipse.core.resources.prefs",
            ECLIPSE_UTF8_WORKSPACE_PREFS,
        )
        _write_utf8(
            dest / project_name / ".settings" / "org.eclipse.core.resources.prefs",
            ECLIPSE_UTF8_PROJECT_PREFS,
        )
        _write_utf8(dest / "open_in_vitis.bat", render_open_vitis_bat(vitis_exe), newline="\r\n")

        guide_text = render_open_guide_zh(
            "vitis_ws",
            project_name,
            summary,
            dest,
            verify_detail,
            example_label=example.display_label if example else "仅裁剪算法库（无示例主程序）",
        )
        _write_utf8(dest / "如何打开本工程.txt", guide_text)
        write_project_metadata(
            dest,
            export_kind="vitis_ws",
            project_name=project_name,
            platform=summary.platform,
            example_id=example.id if example else NO_STARTER_ID,
            config_hash=summary.config_hash,
            dpck_subdir=f"{project_name}/src/dpck",
        )
        log(verify_detail)
    except Exception:
        if dest.exists():
            shutil.rmtree(dest, ignore_errors=True)
        if backup is not None and backup.exists():
            backup.rename(dest)
        raise
    else:
        if backup is not None and backup.exists():
            shutil.rmtree(backup)

    return ExportResult(
        export_kind="vitis_ws",
        project_name=project_name,
        output_dir=dest,
        guide_path=dest / "如何打开本工程.txt",
        guide_text=guide_text,
        cpu_source_count=len(summary.cpu_sources),
        cla_source_count=0,
        header_count=len(headers) + 1,
        verified=verified,
        verify_detail=verify_detail,
        vitis_exe=vitis_exe,
    )


def _export_vitis_portable(
    session: StudioSession,
    summary: ConfigSummary,
    project_name: str,
    dest: Path,
    request: ExportRequest,
    example: ExampleEntry | None,
    log: LogFn,
) -> ExportResult:
    _prepare_output_dir(dest, request.overwrite)
    has_starter = example is not None
    log(f"正在导出 Zynq-7000 Vitis 便携源码包「{project_name}」到：{dest}")

    with tempfile.TemporaryDirectory(prefix=".dpck-vitis-port-", dir=dest.parent) as tmp:
        stage = Path(tmp) / "pkg"
        headers = _copy_dpck_subset(session, summary, stage / "src" / "dpck")
        if has_starter:
            assert example is not None
            _stage_example_sources(example, "zynq7000", stage / "src", stage)
        _write_utf8(
            stage / "create_vitis_workspace.tcl",
            render_vitis_tcl(project_name, summary.zynq_core, auto_build=has_starter),
        )
        _write_utf8(
            stage / "一键生成Vitis工程.bat",
            render_vitis_portable_bat(project_name),
            newline="\r\n",
        )
        guide_text = render_open_guide_zh(
            "vitis_portable",
            project_name,
            summary,
            dest,
            example_label=example.display_label if example else "仅裁剪算法库（无示例主程序）",
        )
        _write_utf8(stage / "如何打开本工程.txt", guide_text)
        write_project_metadata(
            stage,
            export_kind="vitis_portable",
            project_name=project_name,
            platform=summary.platform,
            example_id=example.id if example else NO_STARTER_ID,
            config_hash=summary.config_hash,
            dpck_subdir="src/dpck",
        )
        _commit_staged_dir(stage, dest, request.overwrite)

    log(f"导出成功：{dest}（{len(summary.cpu_sources)} 个源文件，{len(headers) + 1} 个头文件）")
    return ExportResult(
        export_kind="vitis_portable",
        project_name=project_name,
        output_dir=dest,
        guide_path=dest / "如何打开本工程.txt",
        guide_text=guide_text,
        cpu_source_count=len(summary.cpu_sources),
        cla_source_count=0,
        header_count=len(headers) + 1,
    )


def _export_stm32_cmake(
    session: StudioSession,
    summary: ConfigSummary,
    project_name: str,
    dest: Path,
    request: ExportRequest,
    example: ExampleEntry | None,
    log: LogFn,
) -> ExportResult:
    _prepare_output_dir(dest, request.overwrite)
    has_starter = example is not None
    log(f"正在导出 ARM Cortex-M / STM32 工程「{project_name}」到：{dest}")

    arm_gcc = request.arm_gcc_path or detect_arm_gcc()

    with tempfile.TemporaryDirectory(prefix=".dpck-stm32-", dir=dest.parent) as tmp:
        stage = Path(tmp) / "proj"
        headers = _copy_dpck_subset(session, summary, stage / "dpck")
        _write_utf8(stage / ".settings" / "org.eclipse.core.resources.prefs", ECLIPSE_UTF8_PROJECT_PREFS)
        _write_utf8(
            stage / "cmake" / "arm-cortex-m.cmake",
            render_stm32_toolchain_cmake(summary.cortex_m_core),
        )
        _write_utf8(
            stage / "dpck" / "dpck_sources.cmake",
            render_stm32_sources_cmake(summary.cpu_sources),
        )
        starter_c_files: list[str] = []
        if has_starter:
            assert example is not None
            staged = _stage_example_sources(example, "cortex_m", stage / "src", stage)
            starter_c_files = [p for p in staged if p.endswith(".c")]

        _write_utf8(
            stage / "CMakeLists.txt",
            render_stm32_cmakelists(
                project_name,
                summary.cpu_sources,
                summary.cortex_m_core,
                include_starter=has_starter,
                starter_c_files=starter_c_files,
            ),
        )

        _write_utf8(
            stage / "keil_iar" / "dpck_keil_iar_filelist.txt",
            render_stm32_keil_iar_guide(project_name, summary),
        )
        _write_utf8(
            stage / "build_lib.bat",
            render_stm32_build_bat(project_name, arm_gcc),
            newline="\r\n",
        )

        verified = False
        verify_detail = ""
        if request.verify_build:
            if arm_gcc is None:
                raise FileNotFoundError(
                    "已勾选「arm-none-eabi-gcc 交叉试编译验证」，但未检测到编译器，请手动选择路径或取消勾选。"
                )
            verify_detail = _verify_stm32_cmake_build(
                stage,
                project_name,
                arm_gcc,
                include_starter=has_starter,
                log=log,
            )
            verified = True

        guide_text = render_open_guide_zh(
            "stm32_cmake",
            project_name,
            summary,
            dest,
            verify_detail,
            example_label=example.display_label if example else "仅裁剪算法库（无示例主程序）",
        )
        _write_utf8(stage / "如何打开本工程.txt", guide_text)
        write_project_metadata(
            stage,
            export_kind="stm32_cmake",
            project_name=project_name,
            platform=summary.platform,
            example_id=example.id if example else NO_STARTER_ID,
            config_hash=summary.config_hash,
            dpck_subdir="dpck",
        )
        _commit_staged_dir(stage, dest, request.overwrite)

    log(f"导出成功：{dest}（{len(summary.cpu_sources)} 个源文件，{len(headers) + 1} 个头文件）")
    return ExportResult(
        export_kind="stm32_cmake",
        project_name=project_name,
        output_dir=dest,
        guide_path=dest / "如何打开本工程.txt",
        guide_text=guide_text,
        cpu_source_count=len(summary.cpu_sources),
        cla_source_count=0,
        header_count=len(headers) + 1,
        verified=verified,
        verify_detail=verify_detail,
    )


def _export_host_cmake(
    session: StudioSession,
    summary: ConfigSummary,
    project_name: str,
    dest: Path,
    request: ExportRequest,
    example: ExampleEntry | None,
    log: LogFn,
) -> ExportResult:
    _prepare_output_dir(dest, request.overwrite)
    has_starter = example is not None
    log(f"正在导出 PC Host 独立 CMake 工程「{project_name}」到：{dest}")

    with tempfile.TemporaryDirectory(prefix=".dpck-host-", dir=dest.parent) as tmp:
        stage = Path(tmp) / "proj"
        headers = _copy_dpck_subset(session, summary, stage / "dpck")
        starter_c_files: list[str] = []
        if has_starter:
            assert example is not None
            staged = _stage_example_sources(example, "host", stage / "src", stage)
            starter_c_files = [p for p in staged if p.endswith(".c")]

        _write_utf8(
            stage / "CMakeLists.txt",
            render_host_cmakelists(
                project_name,
                summary.cpu_sources,
                include_starter=has_starter,
                starter_c_files=starter_c_files,
            ),
        )

        verified = False
        verify_detail = ""
        if request.verify_build:
            verify_detail = _verify_host_cmake_build(
                stage, project_name, include_starter=has_starter, log=log
            )
            verified = True

        guide_text = render_open_guide_zh(
            "host_cmake",
            project_name,
            summary,
            dest,
            verify_detail,
            example_label=example.display_label if example else "仅裁剪算法库（无示例主程序）",
        )
        _write_utf8(stage / "如何打开本工程.txt", guide_text)
        write_project_metadata(
            stage,
            export_kind="host_cmake",
            project_name=project_name,
            platform=summary.platform,
            example_id=example.id if example else NO_STARTER_ID,
            config_hash=summary.config_hash,
            dpck_subdir="dpck",
        )
        _commit_staged_dir(stage, dest, request.overwrite)

    log(f"导出成功：{dest}（{len(summary.cpu_sources)} 个源文件，{len(headers) + 1} 个头文件）")
    return ExportResult(
        export_kind="host_cmake",
        project_name=project_name,
        output_dir=dest,
        guide_path=dest / "如何打开本工程.txt",
        guide_text=guide_text,
        cpu_source_count=len(summary.cpu_sources),
        cla_source_count=0,
        header_count=len(headers) + 1,
        verified=verified,
        verify_detail=verify_detail,
    )


def _export_generic(
    session: StudioSession,
    summary: ConfigSummary,
    project_name: str,
    dest: Path,
    request: ExportRequest,
    log: LogFn,
) -> ExportResult:
    _prepare_output_dir(dest, request.overwrite)
    log(f"正在导出通用裁剪源码包「{project_name}」到：{dest}")

    with tempfile.TemporaryDirectory(prefix=".dpck-generic-", dir=dest.parent) as tmp:
        stage = Path(tmp) / "pkg"
        headers = _copy_dpck_subset(session, summary, stage)
        guide_text = render_open_guide_zh("generic", project_name, summary, dest)
        _write_utf8(stage / "如何打开本工程.txt", guide_text)
        write_project_metadata(
            stage,
            export_kind="generic",
            project_name=project_name,
            platform=summary.platform,
            example_id=NO_STARTER_ID,
            config_hash=summary.config_hash,
            dpck_subdir=".",
        )
        _commit_staged_dir(stage, dest, request.overwrite)

    log(f"导出成功：{dest}（{len(summary.cpu_sources)} 个 CPU 源文件，{len(summary.cla_sources)} 个 CLA 源文件，{len(headers) + 1} 个头文件）")
    return ExportResult(
        export_kind="generic",
        project_name=project_name,
        output_dir=dest,
        guide_path=dest / "如何打开本工程.txt",
        guide_text=guide_text,
        cpu_source_count=len(summary.cpu_sources),
        cla_source_count=len(summary.cla_sources),
        header_count=len(headers) + 1,
    )
