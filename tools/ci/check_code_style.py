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
# Golden vectors and L1/L2 f64 mirrors are generated independently.
GENERATED_DIRS = {("test", "golden")}
MEMBER = re.compile(r"^(?P<declaration> +\S.*?;)[ \t]+(?P<comment>/\*\*<.*\*/)$")
L3_FUNC_SIG = re.compile(
    r"^(?P<static>static\s+)?(?:const\s+)?[A-Za-z_]\w*(?:\s*\*+\s*|\s+)(?P<name>dpc_[A-Za-z0-9_]+)\s*\("
)


def _find_comment_block(lines, end_idx):
    """Return (start_idx, block_text) for a /* ... */ comment ending at end_idx, or None."""
    if end_idx < 0 or not lines[end_idx].rstrip().endswith("*/"):
        return None
    idx = end_idx
    while idx >= 0:
        if "/*" in lines[idx]:
            return idx, "\n".join(lines[idx : end_idx + 1])
        idx -= 1
    return None


def l3_comment_errors(file, lines):
    """Enforce tight Doxygen comments on L3 public functions and no comment-to-signature blank lines."""
    rel = file.relative_to(ROOT).parts
    if len(rel) < 2 or rel[1] != "L3" or rel[0] not in ("src", "include"):
        return []
    is_src = rel[0] == "src" and file.suffix == ".c"
    errors = []
    for idx, line in enumerate(lines):
        match = L3_FUNC_SIG.match(line)
        if not match:
            continue
        is_static = bool(match.group("static"))
        func_name = match.group("name")

        # Locate the closest non-blank line before the signature.
        prev = idx - 1
        while prev >= 0 and lines[prev].strip() == "":
            prev -= 1

        if prev >= 0 and prev < idx - 1:
            block = _find_comment_block(lines, prev)
            if block is not None:
                _, text = block
                is_banner = "====" in text or "@file" in text or "SPDX-License-Identifier" in text
                if not is_banner:
                    errors.append(
                        f"line {idx + 1}: blank line between comment and function '{func_name}'"
                    )

        if is_src and not is_static:
            block = _find_comment_block(lines, idx - 1)
            if block is None:
                errors.append(
                    f"line {idx + 1}: public L3 function '{func_name}' must have a tight /** ... */ Doxygen block"
                )
            else:
                start_idx, text = block
                is_doxygen = lines[start_idx].lstrip().startswith("/**")
                is_banner = "====" in text or "@file" in text
                if not is_doxygen or is_banner:
                    errors.append(
                        f"line {idx + 1}: public L3 function '{func_name}' must have a tight /** ... */ Doxygen block"
                    )
    return errors


def source_files():
    for directory in SOURCE_DIRS:
        for file in sorted((ROOT / directory).rglob("*")):
            if not file.is_file() or file.suffix not in SOURCE_SUFFIXES:
                continue
            if file.relative_to(ROOT).parts[:2] in GENERATED_DIRS:
                continue
            yield file


def is_generated(file):
    relative = file.relative_to(ROOT).parts
    return (len(relative) > 2 and relative[0] in ("include", "src")
            and relative[1] in ("L1", "L2") and file.name.endswith(("_f64.h", "_f64.c")))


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
    lines = content.splitlines()
    for number, line in enumerate(lines, 1):
        if "\t" in line:
            errors.append(f"line {number}: tab character")
        if line.rstrip(" ") != line:
            errors.append(f"line {number}: trailing spaces")
        if display_width(line) > LINE_LIMIT:
            errors.append(f"line {number}: exceeds {LINE_LIMIT} display columns")

    errors.extend(l3_comment_errors(file, lines))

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
