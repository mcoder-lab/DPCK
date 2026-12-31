# SPDX-License-Identifier: Apache-2.0
"""CLI & GUI entry point for `python -m dpck_tools.studio`."""

from __future__ import annotations

import argparse
from pathlib import Path
import sys


def _build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="python -m dpck_tools.studio",
        description="DPCK Studio — 图形化配置与工程一键导出工具（支持 CLI 无头导出与框架示例选择）",
    )
    parser.add_argument("--check", action="store_true", help="仅检查 DPCK Studio 依赖与导入状态")
    parser.add_argument("--list-examples", action="store_true", help="列出 examples/catalog.json 中的全部可选框架示例")
    parser.add_argument(
        "--platform",
        choices=("host", "cortex_m", "f2837xs", "zynq7000"),
        default=None,
        help="配合 --list-examples 按目标平台过滤",
    )
    parser.add_argument("--export", action="store_true", help="命令行无头模式导出全新工程")
    parser.add_argument("--update", type=Path, help="命令行无损更新已导出的 DPCK 工程目录（保留用户源码）")
    parser.add_argument("-c", "--config", type=Path, help="Kconfig defconfig 或 .config 文件路径")
    parser.add_argument(
        "-k",
        "--kind",
        choices=("host_cmake", "stm32_cmake", "ccs", "vitis_portable", "vitis_ws", "generic"),
        default="host_cmake",
        help="导出工程类型（默认 host_cmake）",
    )
    parser.add_argument("-n", "--name", default="dpck_app", help="导出工程名称（默认 dpck_app）")
    parser.add_argument("-o", "--output", type=Path, help="导出工程目标目录")
    parser.add_argument(
        "-e",
        "--example",
        default="minimal",
        help="选择框架示例 ID（见 --list-examples；传 none 仅导出裁剪库，默认 minimal）",
    )
    parser.add_argument("--auto-deps", action="store_true", help="自动勾选所选示例缺失的 Kconfig 依赖模块")
    parser.add_argument("--overwrite", action="store_true", help="若输出目录已存在则直接覆盖")
    parser.add_argument("--verify", action="store_true", help="导出后调用本机工具链执行试编译验证")
    return parser


def _print_catalog_line(line: str) -> None:
    """Keep redirected output readable on Windows code pages such as GBK."""
    try:
        print(line)
    except UnicodeEncodeError as exc:
        # GBK supports the Chinese titles but not the bidirectional arrow.
        fallback = line.replace("↔", "<->")
        print(fallback.encode(exc.encoding, "backslashreplace").decode(exc.encoding))


def main(argv: list[str] | None = None) -> int:
    if getattr(sys, "frozen", False):
        for stream in (sys.stdout, sys.stderr):
            if stream is not None and hasattr(stream, "reconfigure"):
                try:
                    stream.reconfigure(encoding="utf-8", errors="replace")
                except Exception:
                    pass

    raw_args = sys.argv[1:] if argv is None else argv
    if raw_args and raw_args[0] == "--run-kconfig":
        from dpck_tools.studio.session import load_dpc_kconfig_module

        try:
            load_dpc_kconfig_module().main(raw_args[1:])
        except (OSError, ValueError) as exc:
            print(f"DPCK config: {exc}", file=sys.stderr)
            return 1
        return 0

    parser = _build_parser()
    args = parser.parse_args(raw_args)

    if args.list_examples:
        from dpck_tools.studio.catalog import list_examples_for_platform

        entries = list_examples_for_platform(args.platform)
        _print_catalog_line(f"DPCK 框架可选示例（共 {len(entries)} 项）：")
        for entry in entries:
            deps = ", ".join(entry.required_symbols) if entry.required_symbols else "无额外依赖"
            plats = "/".join(entry.platforms)
            _print_catalog_line(f"  - {entry.id:18s} [{entry.category}] {entry.name}")
            _print_catalog_line(f"      平台: {plats} | 依赖: {deps}")
        return 0

    try:
        import kconfiglib  # noqa: F401
    except ImportError:
        msg = (
            "缺少依赖包 kconfiglib，请先运行：\n"
            "  python -m pip install -r tools/requirements.txt"
        )
        if not raw_args:
            try:
                import tkinter as tk
                from tkinter import messagebox

                root = tk.Tk()
                root.withdraw()
                messagebox.showerror("DPCK Studio 缺少依赖", msg)
                root.destroy()
            except Exception:
                print(msg, file=sys.stderr)
        else:
            print(msg, file=sys.stderr)
        return 1

    if args.check:
        from dpck_tools.studio.app import DPCKStudioApp  # noqa: F401

        print("DPCK Studio ready.")
        return 0

    if args.update is not None:
        from dpck_tools.studio.session import StudioSession
        from dpck_tools.studio.updater import inspect_existing_project, update_existing_project

        session = StudioSession()
        try:
            info = inspect_existing_project(args.update)
            cfg_to_load = args.config if args.config is not None else info.dotconfig_path
            session.load_config_file(cfg_to_load)
            res = update_existing_project(
                session,
                args.update,
                verify_build=args.verify,
                log=_print_catalog_line,
            )
            _print_catalog_line(
                f"更新完成：{res.project_dir} "
                f"(+{len(res.added_sources)} / -{len(res.removed_sources)} 源文件，"
                f"保留 {len(res.preserved_user_files)} 个用户文件)"
            )
            if res.verify_detail:
                _print_catalog_line(f"验证结果：{res.verify_detail}")
            return 0
        except Exception as exc:
            print(f"DPCK Studio update error: {exc}", file=sys.stderr)
            return 1
        finally:
            session.cleanup()

    if args.export:
        if args.config is None or args.output is None:
            parser.error("--export 模式必须提供 --config 和 --output")
        from dpck_tools.studio.catalog import NO_STARTER_ID
        from dpck_tools.studio.exporters import ExportRequest, export_project
        from dpck_tools.studio.session import StudioSession

        session = StudioSession()
        try:
            session.load_config_file(args.config)
            req = ExportRequest(
                export_kind=args.kind,
                project_name=args.name,
                output_dir=args.output,
                include_starter=(args.example != NO_STARTER_ID),
                example_id=args.example,
                auto_enable_deps=args.auto_deps,
                overwrite=args.overwrite,
                verify_build=args.verify,
            )
            res = export_project(session, req, log=_print_catalog_line)
            _print_catalog_line(f"导出完成：{res.output_dir}")
            if res.verify_detail:
                _print_catalog_line(f"验证结果：{res.verify_detail}")
            return 0
        except Exception as exc:
            print(f"DPCK Studio export error: {exc}", file=sys.stderr)
            return 1
        finally:
            session.cleanup()

    from dpck_tools.studio.app import run_studio

    return run_studio()


if __name__ == "__main__":
    raise SystemExit(main())
