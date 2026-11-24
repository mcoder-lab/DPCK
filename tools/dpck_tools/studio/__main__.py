# SPDX-License-Identifier: Apache-2.0
"""CLI entry point for `python -m dpck_tools.studio`."""

from __future__ import annotations

import sys


def main(argv: list[str] | None = None) -> int:
    args = sys.argv[1:] if argv is None else argv
    try:
        import kconfiglib  # noqa: F401
    except ImportError:
        msg = (
            "缺少依赖包 kconfiglib，请先运行：\n"
            "  python -m pip install -r tools/requirements.txt"
        )
        try:
            import tkinter as tk
            from tkinter import messagebox

            root = tk.Tk()
            root.withdraw()
            messagebox.showerror("DPCK Studio 缺少依赖", msg)
            root.destroy()
        except Exception:
            print(msg, file=sys.stderr)
        return 1

    if "--check" in args:
        from dpck_tools.studio.app import DPCKStudioApp  # noqa: F401

        print("DPCK Studio ready.")
        return 0

    from dpck_tools.studio.app import run_studio

    return run_studio()


if __name__ == "__main__":
    raise SystemExit(main())
