# SPDX-License-Identifier: Apache-2.0
"""Check or normalize DPCK C/CLA formatting, including cross-struct member comments.

clang-format aligns comments only within a contiguous declaration group.  The
second pass aligns all /**< field comments in one file to the same column.
Use --fix instead of running clang-format -i alone.
"""

import argparse
import re
import shutil
import subprocess
import sys
import unicodedata
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE_DIRS = ("include", "src", "port", "test", "sim", "benchmark")
SOURCE_SUFFIXES = {".c", ".h", ".cpp", ".cla"}
LINE_LIMIT = 120
# Golden vectors are generated separately. Only these existing f64 files mirror f32.
GENERATED_DIRS = {("test", "golden")}
GENERATED_MIRRORS = {
    "include/L1/math/dpc_basic_f64.h",
    "include/L2/ctrl/controller/dpc_pi_f64.h",
    "src/L2/ctrl/controller/dpc_pi_f64.c",
}
MEMBER = re.compile(r"^(?P<declaration> +\S.*?;)[ \t]+(?P<comment>/\*\*<.*\*/)$")


def source_files():
    for directory in SOURCE_DIRS:
        for file in sorted((ROOT / directory).rglob("*")):
            if not file.is_file() or file.suffix not in SOURCE_SUFFIXES:
                continue
            if file.relative_to(ROOT).parts[:2] in GENERATED_DIRS:
                continue
            yield file


def is_generated(file):
    return file.relative_to(ROOT).as_posix() in GENERATED_MIRRORS


def member_columns(content):
    """Find complete, inline Doxygen comments following member declarations."""
    rows = []
    for index, line in enumerate(content.splitlines()):
        match = MEMBER.fullmatch(line)
        if match:
            rows.append((index, match["declaration"], match["comment"]))
    return rows


def align_member_comments(content):
    """Use a file-wide column while retaining the required single separating space."""
    lines = content.splitlines()
    members = member_columns(content)
    if not members:
        return content
    column = max(len(declaration) for _, declaration, _ in members) + 1
    for index, declaration, comment in members:
        lines[index] = declaration + " " * (column - len(declaration)) + comment
    return "\n".join(lines) + ("\n" if content.endswith("\n") else "")


def display_width(line):
    """Treat East Asian full-width characters as two display columns."""
    return sum(2 if unicodedata.east_asian_width(ch) in "FW" else 1 for ch in line)


def style_errors(file, content):
    errors = []
    if not content.endswith("\n"):
        errors.append("missing final newline")
    if "\r" in content:
        errors.append("CR line endings")
    for number, line in enumerate(content.splitlines(), 1):
        if "\t" in line:
            errors.append(f"line {number}: tab character")
        if line.rstrip(" ") != line:
            errors.append(f"line {number}: trailing spaces")
        if display_width(line) > LINE_LIMIT:
            errors.append(f"line {number}: exceeds {LINE_LIMIT} display columns")

    if align_member_comments(content) != content:
        errors.append("member /**< comments use different columns; run --fix")
    return [f"{file.relative_to(ROOT).as_posix()}: {reason}" for reason in errors]


def format_source(formatter, file):
    result = subprocess.run(
        [formatter, "-style=file", str(file)],
        cwd=ROOT,
        capture_output=True,
        check=True,
    )
    return result.stdout.decode("utf-8")


def pick_formatter(explicit):
    if explicit:
        return explicit
    for executable in (
        "clang-format", "clang-format-18", "clang-format-17", "clang-format-16",
        "clang-format-15", "clang-format-14", "clang-format-12",
    ):
        found = shutil.which(executable)
        if found:
            return found
    raise SystemExit("clang-format not found; pass --clang-format PATH")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--fix", action="store_true", help="format code, then align all member comments")
    mode.add_argument("--check", action="store_true", help="verify source layout (default)")
    parser.add_argument("--clang-format", help="path to clang-format for --fix / --verify-formatter")
    parser.add_argument("--verify-formatter", action="store_true",
                        help="also check canonical clang-format + member alignment output")
    args = parser.parse_args()
    formatter = pick_formatter(args.clang_format) if args.fix or args.verify_formatter else None

    files = list(source_files())
    changed = 0
    errors = []
    # For check mode, no formatter is needed: CI checks the final layout on every OS.
    for file in files:
        content = file.read_text(encoding="utf-8")
        if args.fix and not is_generated(file):
            content = format_source(formatter, file)
            content = align_member_comments(content)
            if content != file.read_text(encoding="utf-8"):
                file.write_text(content, encoding="utf-8", newline="\n")
                changed += 1

    if args.fix:
        # Mirrors are always produced from the normalized f32 sources, never edited by hand.
        subprocess.run([sys.executable, str(ROOT / "tools/codegen/gen_precision.py")],
                       cwd=ROOT, check=True)

    for file in files:
        content = file.read_text(encoding="utf-8")
        errors.extend(style_errors(file, content))
        if args.verify_formatter and not is_generated(file):
            canonical = align_member_comments(format_source(formatter, file))
            if canonical != content:
                errors.append(f"{file.relative_to(ROOT).as_posix()}: clang-format differs; run --fix")
    if errors:
        raise SystemExit("\n".join(errors[:60]) + (f"\n... {len(errors) - 60} more" if len(errors) > 60 else ""))
    message = f"DPCK code style passed: {len(files)} files"
    if args.fix:
        message += f"; normalized {changed} hand-written files"
    print(message)


if __name__ == "__main__":
    main()
