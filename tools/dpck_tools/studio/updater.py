# SPDX-License-Identifier: Apache-2.0
"""Lossless in-place project updater for DPCK Studio (preserves all user source code)."""

from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime
import json
import os
from pathlib import Path
import re
import shutil
import tempfile
from typing import Callable

from dpck_tools.studio import STUDIO_VERSION
from dpck_tools.studio.session import ConfigSummary, ROOT, StudioSession
from dpck_tools.studio.templates import (
    DPCK_MANAGED_SOURCES_BEGIN,
    DPCK_MANAGED_SOURCES_END,
    render_ccs_projectspec,
    render_cmake_managed_sources_block,
    render_stm32_keil_iar_guide,
    render_stm32_sources_cmake,
    render_stm32_toolchain_cmake,
    sanitize_project_name,
)

LogFn = Callable[[str], None]

PROJECT_META_FILENAME = ".dpck_project.json"
ALLOWED_EXPORT_KINDS = frozenset({"ccs", "vitis_ws", "vitis_portable", "stm32_cmake", "host_cmake", "generic"})


def _is_link_or_junction(path: Path) -> bool:
    if path.is_symlink():
        return True
    is_junc = getattr(os.path, "isjunction", None)
    return bool(is_junc is not None and is_junc(path))


def _ensure_no_symlink_escape(root: Path, target: Path) -> None:
    """Reject any symlink or Windows junction along the path from root to target."""
    root_res = root.resolve()
    rel = target.relative_to(root_res)
    cur = root_res
    for part in rel.parts:
        cur = cur / part
        if cur.exists() and _is_link_or_junction(cur):
            raise ValueError(f"安全拦截：检测到越界符号链接或目录联接：{cur}")


def _resolve_safe_dpck_dir(proj: Path, export_kind: str, dpck_sub: str, project_name: str) -> Path:
    """Strictly validate .dpck_project.json dpck_subdir against path traversal & symlink escape."""
    if export_kind not in ALLOWED_EXPORT_KINDS:
        raise ValueError(f"安全拦截：不支持的工程类型 {export_kind!r}")
    safe_name = sanitize_project_name(project_name)
    raw = dpck_sub.strip()
    if export_kind == "generic":
        if raw not in (".", ""):
            raise ValueError(f"安全拦截：generic 工程只允许 dpck_subdir='.'，收到 {raw!r}")
        return proj

    if not raw or raw in (".", "/") or raw.startswith(("/", "\\")) or re.match(r"^[A-Za-z]:", raw):
        raise ValueError(f"安全拦截：非法的 dpck_subdir 绝对路径或空路径：{raw!r}")
    sub_path = Path(raw)
    if sub_path.is_absolute() or any(part in ("..", "") for part in sub_path.parts):
        raise ValueError(f"安全拦截：dpck_subdir 含非法穿越路径段：{raw!r}")

    expected_by_kind = {
        "ccs": ("dpck",),
        "stm32_cmake": ("dpck",),
        "host_cmake": ("dpck",),
        "vitis_portable": ("src", "dpck"),
        "vitis_ws": (safe_name, "src", "dpck"),
    }
    if sub_path.parts != expected_by_kind[export_kind]:
        raise ValueError(
            f"安全拦截：{export_kind} 工程的 dpck_subdir 必须为 "
            f"{'/'.join(expected_by_kind[export_kind])!r}，收到 {raw!r}"
        )

    candidate = proj / sub_path
    _ensure_no_symlink_escape(proj, candidate)
    resolved = candidate.resolve()
    if resolved == proj or not resolved.is_relative_to(proj):
        raise ValueError(f"安全拦截：dpck_subdir 解析后越出工程边界：{resolved}")
    return candidate


@dataclass(frozen=True)
class ExistingProjectInfo:
    """Metadata discovered from an existing DPCK-exported project directory."""

    project_dir: Path
    export_kind: str  # "ccs" | "vitis_ws" | "vitis_portable" | "stm32_cmake" | "host_cmake" | "generic"
    project_name: str
    platform: str  # "f2837xs" | "zynq7000" | "cortex_m" | "host"
    example_id: str
    config_hash: str
    dpck_dir: Path
    dotconfig_path: Path
    has_metadata: bool
    preserved_user_files: tuple[str, ...]


@dataclass
class UpdateResult:
    """Summary returned after a lossless project update."""

    export_kind: str
    project_name: str
    project_dir: Path
    old_config_hash: str
    new_config_hash: str
    added_sources: list[str]
    removed_sources: list[str]
    updated_files: list[str]
    preserved_user_files: list[str]
    cpu_source_count: int
    cla_source_count: int
    header_count: int
    verified: bool = False
    verify_detail: str = ""


def write_project_metadata(
    project_dir: Path,
    *,
    export_kind: str,
    project_name: str,
    platform: str,
    example_id: str,
    config_hash: str,
    dpck_subdir: str,
) -> Path:
    """Write .dpck_project.json into an exported or updated project root."""
    meta = {
        "schema_version": 1,
        "studio_version": STUDIO_VERSION,
        "export_kind": export_kind,
        "project_name": project_name,
        "platform": platform,
        "example_id": example_id,
        "config_hash": config_hash,
        "dpck_subdir": dpck_subdir,
        "updated_at": datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
    }
    meta_path = project_dir / PROJECT_META_FILENAME
    meta_path.write_text(json.dumps(meta, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    return meta_path


def _infer_platform_from_dotconfig(dotconfig: Path) -> str:
    text = dotconfig.read_text(encoding="utf-8", errors="replace")
    if "DPC_CFG_PLATFORM_F2837XS=y" in text:
        return "f2837xs"
    if "DPC_CFG_PLATFORM_ZYNQ7000=y" in text:
        return "zynq7000"
    if "DPC_CFG_PLATFORM_CORTEX_M=y" in text:
        return "cortex_m"
    return "host"


def _list_preserved_user_files(project_dir: Path, dpck_dir: Path, export_kind: str) -> tuple[str, ...]:
    """List user-owned source files under src/ (excluding dpck/) that update will never overwrite."""
    preserved: list[str] = []
    dpck_res = dpck_dir.resolve()
    search_roots: list[Path] = []
    if export_kind == "vitis_ws":
        app_src = dpck_res.parent
        if app_src.is_dir():
            search_roots.append(app_src)
    elif export_kind != "generic":
        src_dir = project_dir / "src"
        if src_dir.is_dir():
            search_roots.append(src_dir)

    for root in search_roots:
        for p in sorted(root.rglob("*")):
            if not p.is_file():
                continue
            try:
                p.resolve().relative_to(dpck_res)
                continue
            except ValueError:
                pass
            preserved.append(p.relative_to(project_dir).as_posix())
    return tuple(preserved)


def inspect_existing_project(project_dir: Path) -> ExistingProjectInfo:
    """Inspect a previously exported DPCK project (supports both .dpck_project.json and legacy exports)."""
    proj = Path(project_dir).resolve()
    if not proj.is_dir():
        raise FileNotFoundError(f"工程目录不存在：{proj}")

    meta_path = proj / PROJECT_META_FILENAME
    if meta_path.is_file():
        if _is_link_or_junction(meta_path):
            raise ValueError(f"安全拦截：拒绝读取符号链接元数据文件：{meta_path}")
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
        kind = str(meta["export_kind"])
        name = sanitize_project_name(str(meta["project_name"]))
        dpck_sub = str(meta.get("dpck_subdir", "dpck"))
        dpck_dir = _resolve_safe_dpck_dir(proj, kind, dpck_sub, name)
        dotcfg = dpck_dir / ".config"
        if _is_link_or_junction(dotcfg) or not dotcfg.is_file():
            raise FileNotFoundError(f"工程缺少合法配置文件：{dotcfg}")
        plat = str(meta.get("platform") or _infer_platform_from_dotconfig(dotcfg))
        return ExistingProjectInfo(
            project_dir=proj,
            export_kind=kind,
            project_name=name,
            platform=plat,
            example_id=str(meta.get("example_id", "minimal")),
            config_hash=str(meta.get("config_hash", "")),
            dpck_dir=dpck_dir,
            dotconfig_path=dotcfg,
            has_metadata=True,
            preserved_user_files=_list_preserved_user_files(proj, dpck_dir, kind),
        )

    # Legacy auto-detection for projects exported before .dpck_project.json existed.
    projectspecs = sorted(proj.glob("*.projectspec"))
    if projectspecs and (proj / "dpck" / ".config").is_file():
        dpck_dir = proj / "dpck"
        dotcfg = dpck_dir / ".config"
        return ExistingProjectInfo(
            project_dir=proj,
            export_kind="ccs",
            project_name=projectspecs[0].stem,
            platform=_infer_platform_from_dotconfig(dotcfg),
            example_id="minimal",
            config_hash="",
            dpck_dir=dpck_dir,
            dotconfig_path=dotcfg,
            has_metadata=False,
            preserved_user_files=_list_preserved_user_files(proj, dpck_dir, "ccs"),
        )

    if (proj / "cmake" / "arm-cortex-m.cmake").is_file() and (proj / "dpck" / ".config").is_file():
        dpck_dir = proj / "dpck"
        dotcfg = dpck_dir / ".config"
        return ExistingProjectInfo(
            project_dir=proj,
            export_kind="stm32_cmake",
            project_name=proj.name,
            platform=_infer_platform_from_dotconfig(dotcfg),
            example_id="minimal",
            config_hash="",
            dpck_dir=dpck_dir,
            dotconfig_path=dotcfg,
            has_metadata=False,
            preserved_user_files=_list_preserved_user_files(proj, dpck_dir, "stm32_cmake"),
        )

    if (proj / "create_vitis_workspace.tcl").is_file() and (proj / "src" / "dpck" / ".config").is_file():
        dpck_dir = proj / "src" / "dpck"
        dotcfg = dpck_dir / ".config"
        return ExistingProjectInfo(
            project_dir=proj,
            export_kind="vitis_portable",
            project_name=proj.name,
            platform=_infer_platform_from_dotconfig(dotcfg),
            example_id="minimal",
            config_hash="",
            dpck_dir=dpck_dir,
            dotconfig_path=dotcfg,
            has_metadata=False,
            preserved_user_files=_list_preserved_user_files(proj, dpck_dir, "vitis_portable"),
        )

    # Check Vitis workspace: <ws>/<app>/src/dpck/.config
    for child in sorted(proj.iterdir()):
        cand_dpck = child / "src" / "dpck"
        if child.is_dir() and (cand_dpck / ".config").is_file():
            dotcfg = cand_dpck / ".config"
            return ExistingProjectInfo(
                project_dir=proj,
                export_kind="vitis_ws",
                project_name=child.name,
                platform=_infer_platform_from_dotconfig(dotcfg),
                example_id="minimal",
                config_hash="",
                dpck_dir=cand_dpck,
                dotconfig_path=dotcfg,
                has_metadata=False,
                preserved_user_files=_list_preserved_user_files(proj, cand_dpck, "vitis_ws"),
            )

    if (proj / "CMakeLists.txt").is_file() and (proj / "dpck" / ".config").is_file():
        dpck_dir = proj / "dpck"
        dotcfg = dpck_dir / ".config"
        return ExistingProjectInfo(
            project_dir=proj,
            export_kind="host_cmake",
            project_name=proj.name,
            platform=_infer_platform_from_dotconfig(dotcfg),
            example_id="minimal",
            config_hash="",
            dpck_dir=dpck_dir,
            dotconfig_path=dotcfg,
            has_metadata=False,
            preserved_user_files=_list_preserved_user_files(proj, dpck_dir, "host_cmake"),
        )

    if (proj / ".config").is_file() and (proj / "include" / "dpck.h").is_file():
        dotcfg = proj / ".config"
        return ExistingProjectInfo(
            project_dir=proj,
            export_kind="generic",
            project_name=proj.name,
            platform=_infer_platform_from_dotconfig(dotcfg),
            example_id="none",
            config_hash="",
            dpck_dir=proj,
            dotconfig_path=dotcfg,
            has_metadata=False,
            preserved_user_files=(),
        )

    raise ValueError(
        f"目录「{proj}」不是有效的 DPCK 导出工程（未找到 .dpck_project.json 或 dpck/.config）。\n"
        "请选择由 DPCK Studio 导出的工程根目录。"
    )


def _read_manifest_set(dpck_dir: Path) -> set[str]:
    result: set[str] = set()
    for name in ("dpc_sources.txt", "dpc_sources_cla.txt"):
        p = dpck_dir / name
        if p.is_file():
            for line in p.read_text(encoding="utf-8").splitlines():
                s = line.strip()
                if s:
                    result.add(s)
    return result


def _patch_cmakelists_sources(cmake_path: Path, cpu_sources: list[str]) -> bool:
    """Update ONLY the DPCK_SOURCES block in CMakeLists.txt, preserving all user edits."""
    if not cmake_path.is_file():
        return False
    original = cmake_path.read_text(encoding="utf-8")
    new_block = render_cmake_managed_sources_block(cpu_sources)

    marker_re = re.compile(
        re.escape(DPCK_MANAGED_SOURCES_BEGIN) + r".*?" + re.escape(DPCK_MANAGED_SOURCES_END),
        re.S,
    )
    if marker_re.search(original):
        patched = marker_re.sub(lambda _m: new_block, original, count=1)
    else:
        legacy_re = re.compile(r"set\s*\(\s*DPCK_SOURCES\b.*?\)", re.S)
        if not legacy_re.search(original):
            return False
        patched = legacy_re.sub(lambda _m: new_block, original, count=1)

    cmake_path.write_text(patched, encoding="utf-8", newline="\n")
    return True


def _validate_safe_project_dir(proj: Path) -> None:
    resolved = proj.resolve()
    root_res = ROOT.resolve()
    home_res = Path.home().resolve()
    if (
        resolved == resolved.parent
        or resolved == home_res
        or resolved == root_res
        or resolved in root_res.parents
    ):
        raise ValueError(f"拒绝修改受保护的系统或仓库目录：{resolved}")


def update_existing_project(
    session: StudioSession,
    project_dir: Path,
    *,
    verify_build: bool = False,
    ti_cgt_root: Path | None = None,
    arm_gcc_path: Path | None = None,
    log: LogFn | None = None,
) -> UpdateResult:
    """Atomically refresh dpck/ library & build manifests in an existing project without touching user code."""
    from dpck_tools.studio.exporters import (
        _commit_staged_dir,
        _copy_dpck_subset,
        _verify_ccs_build,
        _verify_host_cmake_build,
        _verify_stm32_cmake_build,
        _write_utf8,
        detect_arm_gcc,
        detect_ti_cgt,
    )

    emit: LogFn = log if log is not None else (lambda _msg: None)
    proj = Path(project_dir).resolve()
    _validate_safe_project_dir(proj)

    info = inspect_existing_project(proj)
    summary: ConfigSummary = session.reload_current()
    if summary.platform != info.platform:
        raise ValueError(
            f"平台不匹配：已有工程「{info.project_name}」的目标平台为 {info.platform}，"
            f"当前会话配置为「{summary.platform_label}」。\n请保持目标芯片平台一致后再执行无损更新。"
        )

    old_sources = _read_manifest_set(info.dpck_dir)
    new_sources = set(summary.cpu_sources) | set(summary.cla_sources)
    added = sorted(new_sources - old_sources)
    removed = sorted(old_sources - new_sources)

    emit(f"开始无损更新已有工程「{info.project_name}」（类型：{info.export_kind}）：{proj}")
    emit(f"受保护用户文件（共 {len(info.preserved_user_files)} 个，绝不覆盖）："
         + (", ".join(info.preserved_user_files[:5]) if info.preserved_user_files else "无"))

    updated_files: list[str] = []
    headers: list[str] = []

    if info.export_kind == "generic":
        # Replace only managed subdirs/files inside generic bundle; preserve any user-added files.
        with tempfile.TemporaryDirectory(prefix=".dpck-upd-", dir=proj.parent) as tmp:
            stage = Path(tmp) / "dpck"
            headers = _copy_dpck_subset(session, summary, stage)
            backups: list[tuple[Path, Path]] = []
            try:
                for sub in ("include", "src", "port"):
                    target_sub = proj / sub
                    stage_sub = stage / sub
                    if target_sub.exists():
                        bak = Path(tmp) / f"bak_{sub}"
                        target_sub.rename(bak)
                        backups.append((target_sub, bak))
                    if stage_sub.exists():
                        stage_sub.rename(target_sub)
                for fname in (".config", "dpc_sources.txt", "dpc_sources_cla.txt", "LICENSE", "NOTICE"):
                    src_f = stage / fname
                    if src_f.is_file():
                        shutil.copy2(src_f, proj / fname)
            except Exception:
                for target_sub, bak in backups:
                    if target_sub.exists():
                        shutil.rmtree(target_sub, ignore_errors=True)
                    if bak.exists():
                        bak.rename(target_sub)
                raise
        updated_files.extend(["include/", "src/", "port/", "dpc_sources.txt", ".config"])
        dpck_subdir = "."
    else:
        dpck_target = info.dpck_dir
        _ensure_no_symlink_escape(proj, dpck_target)
        dpck_res = dpck_target.resolve()
        if dpck_res == proj or not dpck_res.is_relative_to(proj):
            raise ValueError(f"安全拦截：dpck 更新目录越出工程边界：{dpck_res}")
        dpck_subdir = dpck_res.relative_to(proj).as_posix()
        with tempfile.TemporaryDirectory(prefix=".dpck-upd-", dir=dpck_target.parent) as tmp:
            stage = Path(tmp) / "dpck"
            headers = _copy_dpck_subset(session, summary, stage)
            if info.export_kind == "stm32_cmake":
                _write_utf8(stage / "dpck_sources.cmake", render_stm32_sources_cmake(summary.cpu_sources))
            _commit_staged_dir(stage, dpck_target, overwrite=True, allowed_root=proj)
        updated_files.append(f"{dpck_subdir}/")

    # Refresh target-specific build manifests without touching user source files.
    if info.export_kind == "host_cmake":
        if _patch_cmakelists_sources(proj / "CMakeLists.txt", summary.cpu_sources):
            updated_files.append("CMakeLists.txt (仅 DPCK_SOURCES 区块)")
    elif info.export_kind == "stm32_cmake":
        if _patch_cmakelists_sources(proj / "CMakeLists.txt", summary.cpu_sources):
            updated_files.append("CMakeLists.txt (仅 DPCK_SOURCES 区块)")
        _write_utf8(proj / "cmake" / "arm-cortex-m.cmake", render_stm32_toolchain_cmake(summary.cortex_m_core))
        _write_utf8(proj / "keil_iar" / "dpck_keil_iar_filelist.txt", render_stm32_keil_iar_guide(info.project_name, summary))
        updated_files.extend(["cmake/arm-cortex-m.cmake", "keil_iar/dpck_keil_iar_filelist.txt"])
    elif info.export_kind == "ccs":
        has_starter = (proj / "src" / "main.c").is_file()
        has_cla_files = summary.enable_cla and (proj / "src" / "dpck_cla_tasks.cla").is_file()
        spec_content = render_ccs_projectspec(
            info.project_name,
            summary.cpu_sources,
            summary.cla_sources,
            headers,
            include_starter=has_starter,
            enable_cla=has_cla_files,
        )
        spec_path = proj / f"{info.project_name}.projectspec"
        _write_utf8(spec_path, spec_content)
        updated_files.append(spec_path.name)

    write_project_metadata(
        proj,
        export_kind=info.export_kind,
        project_name=info.project_name,
        platform=summary.platform,
        example_id=info.example_id,
        config_hash=summary.config_hash,
        dpck_subdir=dpck_subdir,
    )
    updated_files.append(PROJECT_META_FILENAME)

    verified = False
    verify_detail = ""
    if verify_build:
        if info.export_kind == "host_cmake":
            has_starter = (proj / "src" / "main.c").is_file()
            verify_detail = _verify_host_cmake_build(proj, info.project_name, include_starter=has_starter, log=emit)
            verified = True
        elif info.export_kind == "stm32_cmake":
            arm_gcc = arm_gcc_path or detect_arm_gcc()
            if arm_gcc is None:
                raise FileNotFoundError("已勾选交叉试编译验证，但未检测到 arm-none-eabi-gcc。")
            has_starter = (proj / "src" / "dpck_stm32_app.c").is_file()
            verify_detail = _verify_stm32_cmake_build(proj, info.project_name, arm_gcc, include_starter=has_starter, log=emit)
            verified = True
        elif info.export_kind == "ccs":
            cgt = ti_cgt_root or detect_ti_cgt()
            if cgt is None:
                raise FileNotFoundError("已勾选 cl2000 试编译验证，但未检测到 TI CGT。")
            spec_path = proj / f"{info.project_name}.projectspec"
            has_starter = (proj / "src" / "main.c").is_file()
            has_cla_files = summary.enable_cla and (proj / "src" / "dpck_cla_tasks.cla").is_file()
            verify_detail = _verify_ccs_build(
                cgt, spec_path, enable_cla=has_cla_files, include_starter=has_starter, log=emit
            )
            verified = True

    emit(
        f"无损更新完成：+{len(added)} 新增源文件，-{len(removed)} 移除源文件，"
        f"{len(info.preserved_user_files)} 个用户文件 100% 保留。"
    )
    return UpdateResult(
        export_kind=info.export_kind,
        project_name=info.project_name,
        project_dir=proj,
        old_config_hash=info.config_hash,
        new_config_hash=summary.config_hash,
        added_sources=added,
        removed_sources=removed,
        updated_files=updated_files,
        preserved_user_files=list(info.preserved_user_files),
        cpu_source_count=len(summary.cpu_sources),
        cla_source_count=len(summary.cla_sources),
        header_count=len(headers) + 1,
        verified=verified,
        verify_detail=verify_detail,
    )
