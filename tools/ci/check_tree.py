# SPDX-License-Identifier: Apache-2.0
"""Check local source encoding, public-header mirrors, and runtime layer dependencies."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
LAYER = re.compile(r"L([0-3])")
INCLUDE = re.compile(r'^\s*#\s*include\s+["<](L[0-3])/', re.MULTILINE)
LEGACY_INCLUDE = re.compile(r'^\s*#\s*include\s+["<](?:dpck/|l[0-3]/)', re.MULTILINE)
PLATFORM_IF = re.compile(
    r"^\s*#\s*(?:if|elif|ifdef|ifndef)\b.*(?:__TMS320|__TI_|__ARM|__linux__|_MSC_VER|_WIN32)",
    re.MULTILINE,
)
COMMENT = re.compile(r'(?:"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\')|/\*.*?\*/|//[^\n]*',
                     re.DOTALL)
CHINESE = re.compile(r"[\u4e00-\u9fff]")
EXACT_8BIT = re.compile(r"\bu?int8_t\b")
SUFFIXES = {".c", ".h", ".cpp", ".cla", ".S"}


def layer(parts):
    return next((int(m[1]) for part in parts if (m := LAYER.fullmatch(part))), 0)


def violations(path):
    rel = path.relative_to(ROOT)
    raw = path.read_bytes()
    content = raw.decode("utf-8-sig")
    if raw.startswith(b"\xef\xbb\xbf") or b"\r" in raw or not raw.endswith(b"\n"):
        yield f"{rel}: source must use UTF-8 without BOM, LF and final newline"
    outside_comments = COMMENT.sub(lambda match: match[0] if match[0][0] in "\"'" else "", content)
    if CHINESE.search(outside_comments):
        yield f"{rel}: Chinese source text must be inside comments"
    if any(re.fullmatch(r"l[0-3]", part) for part in rel.parts):
        yield f"{rel}: layer directory names must use uppercase L"
    if LEGACY_INCLUDE.search(outside_comments):
        yield f"{rel}: use dpck.h or an uppercase layer include path"
    if rel.parts[0] not in ("src", "include", "port"):
        return
    # 总入口只汇总公共 API，本身不是低层代码。
    current = 3 if rel.as_posix() == "include/dpck.h" else layer(rel.parts)
    for header in INCLUDE.finditer(outside_comments):
        if int(header[1][1]) > current:
            yield f"{rel}: upward dependency on {header[1]}"
    if current > 0 and PLATFORM_IF.search(outside_comments):
        yield f"{rel}: compiler/platform-specific condition belongs in L0"
    if current > 0 and rel.parts[0] in ("src", "include"):
        # Mask literals and comments without changing source line numbers.
        code = COMMENT.sub(lambda m: " " + "\n" * m[0].count("\n"), content)
        for match in EXACT_8BIT.finditer(code):
            line = code.count("\n", 0, match.start()) + 1
            yield (f"{rel}:{line}: {match[0]} unavailable on C28x (CHAR_BIT=16); "
                   f"consider {match[0].replace('8_t', '_least8_t')} for values")
    if rel.parts[0] == "src":
        header = ROOT / "include" / Path(*rel.parts[1:]).with_suffix(".h")
        if not header.is_file():
            yield f"{rel}: missing mirrored public header {header.relative_to(ROOT)}"


def main():
    roots = ("src", "include", "port", "examples", "test", "benchmark", "sim")
    errors = [
        error
        for directory in roots
        for path in sorted((ROOT / directory).rglob("*"))
        if path.is_file() and path.suffix in SUFFIXES
        for error in violations(path)
    ]
    if errors:
        sys.exit("\n".join(errors))
    print("DPCK source tree checks passed")


if __name__ == "__main__":
    main()
